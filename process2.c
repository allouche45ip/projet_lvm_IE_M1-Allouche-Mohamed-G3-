#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define NB_LV 6
#define SEUIL 90   // seuil d’alerte en pourcentage
#define INTERVALLE 30 // secondes entre chaque vérification

int main() {
    const char *lv_paths[NB_LV] = {
        "/mnt/lv1",
        "/mnt/lv2",
        "/mnt/lv3",
        "/mnt/lv4",
        "/mnt/lv5",
        "/mnt/lv6"
    };

    while (1) {
        printf("\n🔍 Vérification de l'utilisation des LV...\n");

        for (int i = 0; i < NB_LV; i++) {
            char cmd[256];
            char buffer[128];
            int utilisation = 0;

            // commande df pour obtenir le pourcentage d'utilisation
            sprintf(cmd, "df -h %s | awk 'NR==2 {print $5}'", lv_paths[i]);

            FILE *fp = popen(cmd, "r");
            if (fp == NULL) {
                perror("Erreur lors de l'exécution de df");
                continue;
            }

            if (fgets(buffer, sizeof(buffer), fp) != NULL) {
                utilisation = atoi(buffer); // extrait la valeur avant le %
            }
            pclose(fp);

            printf("➡️  %s : %d%% utilisé\n", lv_paths[i], utilisation);

            if (utilisation >= SEUIL) {
                printf("⚠️  Alerte : %s a dépassé %d%% !\n", lv_paths[i], SEUIL);

                // créer un fichier signal
                char alert_file[256];
                sprintf(alert_file, "/tmp/alert_%s.txt", strrchr(lv_paths[i], '/') + 1);

                FILE *alert = fopen(alert_file, "w");
                if (alert) {
                    fprintf(alert, "ALERTE: %s atteint %d%%\n", lv_paths[i], utilisation);
                    fclose(alert);
                    printf("📨 Signal envoyé : %s\n", alert_file);
                }
            }
        }

        printf("⏳ Prochaine vérification dans %d secondes...\n", INTERVALLE);
        sleep(INTERVALLE);
    }

    return 0;
}

