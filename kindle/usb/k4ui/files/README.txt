Dossier k4ui (interface Kindle 4, version 1.3.4)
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

Fonds d'écran : 21 images 600x800 dans revive/wallpapers/ :
- les 20 premiers fonds affichés sur la page d'accueil de ReaderBackdrop
  (https://www.readerbackdrop.com) le 30 décembre 2026 : chat, Totoro,
  Argonath, cinq chats sur un mur, arches gothiques, lune et nuages, vague et
  chat, petits noirs aux étoiles, la Grande Vague, chat au café, raton laveur,
  bord de mer, la Jeune Fille à la perle, pile de livres, lune de livres, lune
  fleurie, citrons et pivoines, dragon, collage de chats, scène d'hiver ;
- ton fond personnel « perso-grimoire.png » (main de squelette tenant un
  grimoire à tête de mort).
14 images ont un fond transparent : quand la Kindle se met en veille dans un
livre, la page reste visible derrière le dessin. Toutes les anciennes images
(pack Revive, pack 1.3.2 et sélection 1.3.3) sont supprimées automatiquement
au premier démarrage de k4ui 1.3.4. L'image, le mode de rotation, l'historique,
les widgets (taille, position, options) et les autres préférences sont
enregistrés dans k4ui.save et restent après un redémarrage.

Transfert USB vers le PC : Réglages > Connectivité > « Transfert USB (PC) »,
brancher le câble, copier les fichiers, éjecter sur le PC puis appuyer sur
Retour. La Kindle apparaît sur le PC sous le nom « Kindle ».

Installation : KUAL > k4ui > Installer / mettre à jour k4ui, puis redémarrer
la Kindle. Désinstallation : KUAL > k4ui > Désinstaller k4ui (remet Revive).
