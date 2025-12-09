
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>

#define ALERT_DIR "/tmp/"
#define EXT_MB 100    // extension souhaitée (Mo)
#define MARGIN_MB 10  // marge de sécurité lors d'une réduction (Mo)

// run a command and capture single-line output (first line)
int run_capture(const char *cmd, char *out, size_t outsz) {
    FILE *fp = popen(cmd, "r");
    if (!fp) return -1;
    if (fgets(out, outsz, fp) == NULL) out[0] = '\0';
    pclose(fp);
    // trim newline
    out[strcspn(out, "\n")] = 0;
    return 0;
}

// ask confirmation
int confirm(const char *msg) {
    char ans[8];
    printf("%s [y/N] ", msg);
    if (fgets(ans, sizeof(ans), stdin) == NULL) return 0;
    return (ans[0] == 'y' || ans[0] == 'Y');
}

// find VG name for given lv_name (uses lvs)
int find_vg_for_lv(const char *lv_name, char *vg_name, size_t vg_sz) {
    char cmd[512], out[256];
    // search across all vgs
    snprintf(cmd, sizeof(cmd), "lvs --noheadings -o vg_name --units m --nosuffix /dev/*/%s 2>/dev/null | awk '{print $1; exit}'", lv_name);
    if (run_capture(cmd, out, sizeof(out)) != 0) return 0;
    if (strlen(out) == 0) return 0;
    strncpy(vg_name, out, vg_sz);
    return 1;
}

// check if VG has free space (returns free MB as integer)
long vg_free_mb(const char *vg) {
    char cmd[256], out[128];
    // use vgs to get Free space in MB (no suffix)
    snprintf(cmd, sizeof(cmd), "vgs --units m --noheadings -o vg_free --nosuffix %s 2>/dev/null | awk '{print $1}'", vg);
    if (run_capture(cmd, out, sizeof(out)) != 0) return -1;
    if (strlen(out) == 0) return 0;
    double val = atof(out);
    return (long)(val + 0.5);
}

// get list of LVs in VG (fills array of strings), returns count
int get_lvs_in_vg(const char *vg, char lvs[][64], int max) {
    char cmd[256], line[256];
    snprintf(cmd, sizeof(cmd), "lvs --noheadings -o lv_name %s | awk '{print $1}'", vg);
    FILE *fp = popen(cmd, "r");
    if (!fp) return 0;
    int i = 0;
    while (i < max && fgets(line, sizeof(line), fp)) {
        line[strcspn(line, "\n")] = 0;
        if (strlen(line) > 0) strncpy(lvs[i++], line, 64);
    }
    pclose(fp);
    return i;
}

// get LV size (MiB)
long get_lv_size_mb(const char *vg, const char *lv) {
    char cmd[256], out[128];
    snprintf(cmd, sizeof(cmd), "lvs --noheadings -o lv_size --units m --nosuffix -S lv_name=%s %s 2>/dev/null | awk '{print $1}'", lv, vg);
    if (run_capture(cmd, out, sizeof(out)) != 0) return -1;
    if (strlen(out) == 0) return -1;
    double v = atof(out);
    return (long)(v + 0.5);
}

// get filesystem used MB for an LV (if mounted); if unmounted returns 0
long get_fs_used_mb_for_lv(const char *vg, const char *lv) {
    char devpath[128], cmd[256], out[256];
    snprintf(devpath, sizeof(devpath), "/dev/%s/%s", vg, lv);
    // find mountpoint
    snprintf(cmd, sizeof(cmd), "lsblk -no MOUNTPOINT %s 2>/dev/null", devpath);
    if (run_capture(cmd, out, sizeof(out)) != 0) return 0;
    if (strlen(out) == 0) return 0; // not mounted -> assume 0 used in FS-level shrinkting calc (we must be conservative)
    // if mounted, get used bytes via df
    snprintf(cmd, sizeof(cmd), "df --output=used --block-size=1M %s 2>/dev/null | awk 'NR==2{print $1}'", devpath);
    if (run_capture(cmd, out, sizeof(out)) != 0) return 0;
    if (strlen(out) == 0) return 0;
    return atol(out);
}

// perform lvextend + resizefs
int extend_lv(const char *vg, const char *lv, long mb) {
    char dev[128], cmd[512];
    snprintf(dev, sizeof(dev), "/dev/%s/%s", vg, lv);
    snprintf(cmd, sizeof(cmd), "lvextend -L +%ldM %s -r", mb, dev);
    printf("Exécution : %s\n", cmd);
    return system(cmd);
}

// attempt to shrink candidate lv by mb (uses lvresize --resizefs -L -Xm)
int shrink_lv(const char *vg, const char *lv, long mb) {
    char dev[128], cmd[512];
    snprintf(dev, sizeof(dev), "/dev/%s/%s", vg, lv);
    // WARNING: ext4 cannot be shrunk online; lvresize --resizefs will attempt safe shrink (may require unmount)
    snprintf(cmd, sizeof(cmd), "lvresize --resizefs -L -%ldM %s -f", mb, dev);
    printf("Exécution (réduction): %s\n", cmd);
    return system(cmd);
}

// find a free disk not in PVs (returns device path in outdev e.g. /dev/sdx) or empty if none
int find_free_disk(char *outdev, size_t sz) {
    // list all disks and skip ones present in pvs
    FILE *fp = popen("lsblk -dn -o NAME,TYPE | awk '$2==\"disk\"{print $1}'", "r");
    if (!fp) return 0;
    char name[64];
    while (fgets(name, sizeof(name), fp)) {
        name[strcspn(name, "\n")] = 0;
        if (strlen(name) == 0) continue;
        // skip sda (system) by default
        if (strcmp(name, "sda") == 0) continue;
        // check if in pvs
        char cmd[128], out[128];
        snprintf(cmd, sizeof(cmd), "pvs --noheadings -o pv_name 2>/dev/null | grep -w '/dev/%s' >/dev/null && echo USED || echo FREE", name);
        if (run_capture(cmd, out, sizeof(out)) != 0) continue;
        if (strcmp(out, "FREE") == 0) {
            snprintf(outdev, sz, "/dev/%s", name);
            pclose(fp);
            return 1;
        }
    }
    pclose(fp);
    return 0;
}

int main() {
    printf("🚀 process3_full (3 niveaux) démarré\n");
    while (1) {
        DIR *d = opendir(ALERT_DIR);
        if (!d) { perror("opendir"); return 1; }
        struct dirent *e;
        while ((e = readdir(d)) != NULL) {
            if (strncmp(e->d_name, "alert_", 6) != 0) continue;
            // parse lv name from alert_<lvname>.txt
            char lvname[64] = {0};
            sscanf(e->d_name, "alert_%63[^.]", lvname);
            if (strlen(lvname) == 0) continue;
            printf("⚠️  Alerte pour lv '%s'\n", lvname);

            // find VG for this LV
            char vg[64] = {0};
            if (!find_vg_for_lv(lvname, vg, sizeof(vg))) {
                printf("❌ impossible de trouver le VG pour %s — saut\n", lvname);
                // remove alert file to avoid infinite loop
                char apath[256]; snprintf(apath, sizeof(apath), "%s%s", ALERT_DIR, e->d_name);
                remove(apath);
                continue;
            }
            printf("→ LV détecté: /dev/%s/%s\n", vg, lvname);

            // Niveau 1 : si VG a free >= EXT_MB
            long free_mb = vg_free_mb(vg);
            printf("→ Espace libre dans %s: %ld MiB\n", vg, free_mb);
            if (free_mb >= EXT_MB) {
                printf("Niveau 1: espace suffisant, extension de %ld MiB\n", (long)EXT_MB);
                if (extend_lv(vg, lvname, EXT_MB) == 0) {
                    printf("✅ Extension réussie pour /dev/%s/%s\n", vg, lvname);
                } else {
                    printf("❌ Extension a échoué pour /dev/%s/%s\n", vg, lvname);
                }
                // supprimer le fichier d'alerte
                char apath[256]; snprintf(apath, sizeof(apath), "%s%s", ALERT_DIR, e->d_name);
                remove(apath);
                continue;
            }

            // Niveau 2 : chercher un LV dans le même VG qui peut céder EXT_MB
            printf("Niveau 2: recherche d'un LV candidat dans %s pouvant céder %d MiB\n", vg, EXT_MB);
            char lvs[32][64];
            int cnt = get_lvs_in_vg(vg, lvs, 32);
            int done = 0;
            for (int i = 0; i < cnt; ++i) {
                if (strcmp(lvs[i], lvname) == 0) continue; // ne pas se réduire soi-même
                long lv_sz = get_lv_size_mb(vg, lvs[i]);
                long used_mb = get_fs_used_mb_for_lv(vg, lvs[i]);
                long free_lv_mb = lv_sz - used_mb;
                printf("  candidate %s: taille=%ld MiB, used=%ld MiB, free_lv=%ld MiB\n", lvs[i], lv_sz, used_mb, free_lv_mb);
                if (free_lv_mb >= (EXT_MB + MARGIN_MB)) {
                    // candidate peut céder
                    printf("→ Le LV %s peut céder %d MiB. Confirmation requise.\n", lvs[i], EXT_MB);
                    char prompt[256];
                    snprintf(prompt, sizeof(prompt), "Confirmer réduction de %ld MiB sur /dev/%s/%s pour libérer de l'espace ? (nécessite resize du FS)", (long)EXT_MB, vg, lvs[i]);
                    if (!confirm(prompt)) {
                        printf("Réduction refusée par l'utilisateur pour %s\n", lvs[i]);
                        continue;
                    }
                    // essayer de réduire (attention)
                    if (shrink_lv(vg, lvs[i], EXT_MB) == 0) {
                        printf("✅ Réduction réussite pour %s. Maintenant extension du LV cible.\n", lvs[i]);
                        if (extend_lv(vg, lvname, EXT_MB) == 0) {
                            printf("✅ Extension réussite pour /dev/%s/%s\n", vg, lvname);
                        } else {
                            printf("❌ Extension échouée après réduction.\n");
                        }
                        done = 1;
                        break;
                    } else {
                        printf("❌ Échec de la réduction de %s (peut nécessiter démontage ou échec du resize). Continue.\n", lvs[i]);
                    }
                }
            }
            if (done) {
                char apath[256]; snprintf(apath, sizeof(apath), "%s%s", ALERT_DIR, e->d_name);
                remove(apath);
                continue;
            }

            // Niveau 3 : chercher un disque libre (non pvs) pour pvcreate + vgextend
            printf("Niveau 3: recherche d'un disque physique libre pour créer un PV et l'ajouter au VG %s\n", vg);
            char diskdev[128];
            if (find_free_disk(diskdev, sizeof(diskdev))) {
                char prompt2[256];
                snprintf(prompt2, sizeof(prompt2), "Confirmer pvcreate %s puis vgextend %s %s ?", diskdev, vg, diskdev);
                if (!confirm(prompt2)) {
                    printf("Ajout de PV annulé par l'utilisateur.\n");
                } else {
                    char cmd[256];
                    snprintf(cmd, sizeof(cmd), "pvcreate %s -y >/dev/null 2>&1", diskdev);
                    printf("Exécution: %s\n", cmd);
                    if (system(cmd) == 0) {
                        snprintf(cmd, sizeof(cmd), "vgextend %s %s -y", vg, diskdev);
                        printf("Exécution: %s\n", cmd);
                        if (system(cmd) == 0) {
                            printf("✅ Nouveau PV ajouté et VG étendu. Maintenant extension du LV.\n");
                            if (extend_lv(vg, lvname, EXT_MB) == 0) {
                                printf("✅ Extension réussite pour /dev/%s/%s après ajout PV\n", vg, lvname);
                            } else {
                                printf("❌ Échec de l'extension après ajout PV.\n");
                            }
                        } else {
                            printf("❌ Échec de vgextend.\n");
                        }
                    } else {
                        printf("❌ Échec de pvcreate.\n");
                    }
                }
            } else {
                printf("❌ Aucun disque libre détecté pour ajouter comme PV. Action impossible.\n");
                system("echo 'Aucune extension possible: VG et PV pleins' >> /tmp/alerte_finale.txt");
            }

            // supprimer le fichier d'alerte traité (même si tout a échoué, pour éviter retrigger infin)
            char apath[256]; snprintf(apath, sizeof(apath), "%s%s", ALERT_DIR, e->d_name);
            remove(apath);
        }
        closedir(d);
        printf("⏳ Attente 10s avant prochaine vérification...\n");
        sleep(10);
    }
    return 0;
}


