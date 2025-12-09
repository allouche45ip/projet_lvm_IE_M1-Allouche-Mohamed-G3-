#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// Usage : ./process1 /mnt/lv1 5 10 60
//           ↑         ↑  ↑  ↑  ↑
//       chemin LV   taille(MB)  intervalle(s)  durée totale(s)

int main(int argc, char *argv[]) {
    if (argc != 5) {
        printf("Usage: %s <chemin_LV> <taille_Mo> <intervalle_s> <duree_totale_s>\n", argv[0]);
        return 1;
    }

    char *chemin = argv[1];
    int taille_Mo = atoi(argv[2]);
    int intervalle = atoi(argv[3]);
    int duree_totale = atoi(argv[4]);

    int cycles = duree_totale / intervalle;
    char commande[256];

    printf("Processus d'écriture lancé sur %s\n", chemin);
    printf("Taille fichier: %d Mo | Intervalle: %d s | Durée totale: %d s\n",
           taille_Mo, intervalle, duree_totale);

    for (int i = 0; i < cycles; i++) {
        char nom_fichier[128];
        sprintf(nom_fichier, "%s/test_%d.txt", chemin, i + 1);

        sprintf(commande, "dd if=/dev/zero of=%s bs=1M count=%d status=none", nom_fichier, taille_Mo);
        system(commande);

        printf("[Cycle %d/%d] Fichier %s créé (%d Mo)\n", i + 1, cycles, nom_fichier, taille_Mo);
        sleep(intervalle);
    }

    printf("✅ Processus terminé sur %s.\n", chemin);
    return 0;
}

