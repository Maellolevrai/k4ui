Dossier k4ui (interface Kindle 4, version 1.3.0)
================================================

- bin/k4ui        : programme de l'interface (ne pas modifier)
- k4ui.save       : réglages, lectures en cours, favoris, dossiers (créé au 1er lancement)
- library/        : livres téléchargés depuis k4ui (créé au besoin)
- files/          : dépose ici des images PNG ou JPG 600x800 pour les ajouter
                    aux écrans de veille depuis Réglages > Écran de veille
- k4ui.log        : journal de démarrage (dépannage)

Les livres déjà présents sur la Kindle restent dans /mnt/us/documents :
k4ui les lit directement (EPUB, TXT, MD, et MOBI/AZW/AZW3, y compris les BD
affichées page par page). k4ui ne supprime jamais un fichier de documents/ ;
un livre de documents/ supprimé de la liste reste masqué dans k4ui (seuls
les livres téléchargés dans k4ui/library/ sont effacés).

Bibliothèque en ligne : dans l'onglet Bibliothèque, Menu permet de choisir
Livres populaires, Recommandations, Ma bibliothèque (livres enregistrés du
compte Z-Library), Téléchargements ou Rechercher un livre. Les listes
personnelles demandent la connexion au compte Z-Library.

Transfert USB vers le PC : Réglages > Connectivité > « Transfert USB (PC) »,
brancher le câble, copier les fichiers, éjecter sur le PC puis appuyer sur
Retour. La Kindle apparaît sur le PC sous le nom « Kindle ».

Installation : KUAL > k4ui > Installer / mettre à jour k4ui, puis redémarrer
la Kindle. Désinstallation : KUAL > k4ui > Désinstaller k4ui (remet Revive).
