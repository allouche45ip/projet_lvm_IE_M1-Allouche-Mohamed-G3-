📌 Projet : Automatisation de gestion LVM (IE – M1)

Ce projet consiste à automatiser la gestion des volumes logiques (LVM) sous Linux à travers trois processus en C :

process1 : simule une charge qui remplit un volume logique.

process2 : surveille l’utilisation des LV et envoie une alerte.

process3 : système d’automatisation intelligent avec 3 niveaux :

Niveau 1 : extension si le VG a encore de la place.

Niveau 2 : si plus de place dans le VG, réduction automatique d’un autre LV du même VG.

Niveau 3 : si aucun LV ne peut céder : ajout automatique d’un PV au VG si disponible.

📁 Contenu du projet
Fichier	Description
process1.c	Génère des fichiers pour remplir un LV
process2.c	Surveille l'utilisation des LV et déclenche des alertes
process3.c	Automatisation complète LVM (niveaux 1, 2 et 3)
process1	binaire compilé
process2	binaire compilé
process3	binaire compilé
🔧 Compilation des programmes

Dans le dossier du projet :

gcc process1.c -o process1
gcc process2.c -o process2
gcc process3.c -o process3

🚀 Exécution des processus
▶️ 1. Lancer le processus d’écriture (process1)
sudo ./process1 /mnt/lv1 50 5 60
sudo ./process1 /mnt/lv2 50 5 60
sudo ./process1 /mnt/lv3 50 5 60

▶️ 2. Lancer la surveillance (process2)
sudo ./process2

▶️ 3. Lancer l'automatisation complète (process3)
sudo ./process3

🧪 Procédure de test complète
🔹 Test Niveau 1 : VG a de l’espace libre

Réduire les LV pour libérer du free space.

Lancer process3 → il doit étendre automatiquement le LV.

🔹 Test Niveau 2 : VG plein + réduction d’un LV

Mettre le VG à 0 MiB free.

Remplir lv1 avec process1.

Lancer process3.

Il doit :

réduire lv2 (ou autre LV)

puis étendre lv1 automatiquement.

🔹 Test Niveau 3 : Aucun LV ne peut céder → Ajouter un PV

Mettre tous les LV à taille minimale.

Mettre le VG à 0 free.

Remplir lv1 avec process1.

Lancer process3.

process3 doit :

détecter qu’aucun LV ne peut donner

vérifier les PV libres

ajouter automatiquement un disque PV au VG

étendre lv1.

👤 Auteur

Nom : Allouche Mohamed

Master M1 IE

Projet LVM – Automatisation
