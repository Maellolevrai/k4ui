Dossier k4ui (interface Kindle, version 1.1.0)
=============================================

- bin/k4ui        : programme de l'interface (ne pas modifier)
- k4ui.save       : réglages, nom, ville, dossiers, livres masqués, lectures en
                    cours, favoris (créé au 1er lancement)
- library/        : livres téléchargés depuis k4ui (créé au besoin)
- files/          : dépose ici des images PNG ou JPG 600x800 pour les ajouter
                    aux écrans de veille depuis Réglages > Écran de veille
- k4ui.log        : journal de démarrage (dépannage)

Les livres déjà présents sur la Kindle restent dans /mnt/us/documents :
k4ui les lit directement (EPUB, TXT, MD, et MOBI/AZW/AZW3, y compris les BD
affichées page par page). k4ui ne supprime jamais un fichier de documents/ ;
les suppressions ne touchent que k4ui/library/ et un livre de documents/
supprimé de la liste reste masqué.

Installation : KUAL > k4ui > Installer / mettre à jour k4ui, puis redémarrer
la Kindle. Désinstallation : KUAL > k4ui > Désinstaller k4ui (remet Revive).
