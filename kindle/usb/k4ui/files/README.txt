Dossier k4ui (interface Kindle 4, version 1.3.1)
================================================

- bin/k4ui        : programme de l'interface (ne pas modifier)
- k4ui.save       : réglages, lectures en cours, favoris, dossiers, widgets (créé au 1er lancement)
- library/        : livres téléchargés depuis k4ui (créé au besoin)
- files/          : dépose ici des images PNG ou JPG 600x800 pour les ajouter
                    aux écrans de veille depuis Applications > Fonds d'écran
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

Fonds d'écran : 72 images 600x800, dont 12 nouvelles (gravures, tarots,
châteaux, corbeaux) dans revive/wallpapers/. Les images à fond transparent
(rb-crow-books, rb-skeleton-flowers, rb-reader-tarot, rb-death-tarot,
rb-dark-castle, rb-castle-tower, rb-knight-helmet) laissent voir la page du
livre lu derrière le dessin quand la Kindle se met en veille dans un livre.
L'image, le mode de rotation, l'historique, les widgets (taille, position,
options) et les autres préférences sont enregistrés dans k4ui.save et
restent après un redémarrage.

Transfert USB vers le PC : Réglages > Connectivité > « Transfert USB (PC) »,
brancher le câble, copier les fichiers, éjecter sur le PC puis appuyer sur
Retour. La Kindle apparaît sur le PC sous le nom « Kindle ».

Installation : KUAL > k4ui > Installer / mettre à jour k4ui, puis redémarrer
la Kindle. Désinstallation : KUAL > k4ui > Désinstaller k4ui (remet Revive).
