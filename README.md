# k4ui — interface complète pour Kindle 4 (non tactile)

k4ui remplace l'écran d'accueil de la Kindle 4 par une interface maison : bibliothèque,
lecteur, réglages, applications, météo, statistiques de lecture et bibliothèque en ligne.
Il s'installe par-dessus **Revive**, l'interface de démarrage alternative pour Kindle 4.
k4ui utilise aussi les polices et le certificat HTTPS fournis par **KOReader**.

> Projet personnel, non officiel et sans lien avec Amazon.
> Prérequis : **Kindle 4 non tactile** (B00E de 2011 ou B023 de 2012), **firmware 4.1.4**,
> déjà jailbreakée, avec KUAL, KOReader et Revive installés. Utilisez-le à vos risques.

## Fonctions

**Accueil**
- « Continuer à lire » : rouvre le dernier livre lu, même après un redémarrage.
- Widgets : Agenda, Tâches, Notes, Météo, Trophées, Stockage, Batterie.
- Statistiques de lecture (jours de suite, pages, minutes) et personnalisation de
  l'accueil (couverture, widgets, statistiques).
- La disposition des widgets (taille, position, options), la personnalisation de
  l'accueil, les onglets visibles et les réglages de la page Applications restent
  enregistrés après un redémarrage.

**Mes livres**
- Affiche les livres de `/mnt/us/documents` (sous-dossiers compris) et ceux téléchargés
  par k4ui.
- Recherche par titre ou auteur : la barre en haut de la liste ouvre le clavier
  (Retour efface la recherche).
- Clavier : Haut/Bas entre les lettres et les grandes touches (Maj, 123, Espace,
  Effacer, OK) suit leur largeur réelle : OK remonte sur la dernière lettre, Maj
  sur la première, 123 sur la 3e, Espace sur la 5e et Effacer sur la 8e.
- Dossiers : créer, renommer, supprimer et choisir, livre par livre, les dossiers où
  il figure (Menu → Ajouter au dossier). Les dossiers et leur contenu sont enregistrés
  et restent après un redémarrage.
- Favoris, notes, tri, filtres, couvertures, renommage du titre et de l'auteur
  (Menu → Renommer / Modifier l’auteur), « marquer comme lu / non lu ».
- k4ui ne supprime jamais un fichier de `documents/`. Le menu Supprimer n'efface que
  les livres téléchargés dans `/mnt/us/k4ui/library/` ; un livre de `documents/`
  supprimé de la liste reste masqué après un redémarrage.

**Lecture**
- Lecteur intégré : EPUB, TXT, MD, et MOBI/AZW/AZW3 (texte ou BD affichée page par page).
- La position, la progression et le temps de lecture sont enregistrés pour chaque livre.
- Navigation par chapitres, signets, surlignage, notes, réglages de lecture (police,
  taille, marges, interligne) et statistiques.
- Outils de lecture : traduction, dictionnaire, Word Wise, X-Ray, Wikipédia.

**Bibliothèque en ligne (Z-Library)**
- Recherche et téléchargement de livres EPUB/TXT avec son propre compte Z-Library.
- Menu : choisir **Livres populaires**, **Recommandations** (sélection personnalisée
  Z-Recommend), **Ma bibliothèque** (livres enregistrés du compte), **Téléchargements**
  (historique du compte) ou **Rechercher un livre**. Les listes personnelles demandent
  la connexion au compte Z-Library (le menu Se connecter s'ouvre automatiquement).
- La barre « Rechercher un livre » en haut de la liste s'atteint avec la flèche Haut
  depuis le premier livre (ou Menu → Rechercher) ; Select ouvre le clavier.
- Les fichiers arrivent dans `/mnt/us/k4ui/library/`.
- Service tiers : il faut un compte, et l'accès dépend du pays et de la légalité locale.
  k4ui n'héberge aucun livre.

**Applications (16)**
Agenda, Tâches, Bloc-notes, Calculatrice, Horloge (et minuteur), Météo (Open-Meteo,
sans clé), Trophées (32 badges), Navigateur, Dictionnaire, Traducteur, Wikipédia,
Fonds d'écran, Échecs, Sudoku, Démineur, Snake.

**Réglages**
- 15 catégories : Général, Apparence, Barre d'onglets, Texte, Écran E-Ink, Écran de
  veille, Lecture, Bibliothèque, Dictionnaires, Connectivité, Batterie, Stockage,
  Cloud, Système, À propos.
- Wi-Fi (mot de passe affiché en clair et enregistré) et mode avion.
- Heure : horloge interne + synchronisation HTTP ; météo par ville ; interface en
  6 langues (français, anglais, espagnol, allemand, italien, portugais).
- Écran E-Ink : rafraîchissement complet, contraste.
- Écran de veille : 21 fonds d'écran 600×800 : les 20 premiers fonds affichés sur la
  page d'accueil de ReaderBackdrop (chat, Totoro, Argonath, cinq chats, arches gothiques,
  lune et nuages, vague et chat, petits noirs aux étoiles, Grande Vague, chat au café,
  raton laveur, bord de mer, Jeune Fille à la perle, pile de livres, lune de livres, lune
  fleurie, citrons et pivoines, dragon, collage de chats, scène d'hiver) et ton fond
  personnel « grimoire » (`perso-grimoire.png`, main de squelette tenant un grimoire à
  tête de mort). Ils remplacent toutes les anciennes images (pack Revive, packs 1.3.2 et
  1.3.3), supprimées automatiquement au premier démarrage de k4ui 1.3.4. 14 images sont
  à fond transparent : la mise en veille dans un livre laisse alors le texte de la page
  visible derrière le dessin. Import d'images PNG/JPG 600×800 depuis
  `/mnt/us/k4ui/files/` (Applications → Fonds d'écran). Le mode de rotation (chaque
  veille, jour, semaine, fixe) et l'historique des images sont conservés après un
  redémarrage.

**Système**
- KUAL installe k4ui comme écran d'accueil de Revive : `revive/bin/home` est sauvegardé
  dans `revive/bin/home.revive`, et la liste md5 de Revive est mise à jour pour que
  « Revive → Install or update » continue de fonctionner.
- Redémarrer, « Lancer l'interface Amazon », « Désactiver Revive ».
- Journal : `/mnt/us/k4ui/k4ui.log` (rotation à 128 Ko). Réglages, nom, ville tapée,
  dossiers, livres masqués, positions, favoris, notes, agenda, tâches, widgets (taille,
  position, options), onglets visibles, page Applications, image et historique des fonds
  d'écran, options des applications (dictionnaire, traducteur, jeux) :
  `/mnt/us/k4ui/k4ui.save`.

## Prérequis

Sur la Kindle :
- Kindle 4 non tactile (B00E / B023), firmware **4.1.4** (obligatoire pour KUAL récent
  et Revive).
- Jailbreak, KUAL, KOReader et Revive.
- Un PC avec un câble USB de données ; un réseau Wi-Fi **2,4 GHz** pour les fonctions en
  ligne (la Kindle 4 ne voit pas le 5 GHz).

Projets à installer avant k4ui :

| Élément | Source |
|---|---|
| Firmware 4.1.4 | mise à jour officielle Amazon (Menu → Settings → Menu → Update Your Kindle) |
| K4-Jailbreak v1.0.0 | <https://github.com/KindleModding/K4-Jailbreak> |
| KUAL v2.7.37 (`KUAL-KDK-1.0.azw2`) | <https://storage.gra.cloud.ovh.net/v1/AUTH_2ac4bfee353948ec8ea7fd1710574097/mr-public/KUAL/KUAL-v2.7.37-gfcb45b5-20250419.tar.xz> |
| MRInstaller / MRPI 1.7.N | <https://storage.gra.cloud.ovh.net/v1/AUTH_2ac4bfee353948ec8ea7fd1710574097/mr-public/KUAL/kual-mrinstaller-1.7.N-r19303.tar.xz> |
| KOReader v2026.07.1 | <https://github.com/koreader/koreader/releases> |
| Revive (`revive-k4.zip`) | <https://github.com/miqdadgithub/K4/releases> |

Ordre conseillé (les détails sont dans la documentation de chaque projet) :

1. Mettre le firmware à jour jusqu'en 4.1.4 : un seul fichier `.bin` à la fois à la
   racine de la Kindle, puis Menu → Settings → Menu → Update Your Kindle.
2. Installer le jailbreak K4 (passage par les diagnostics D → R → flèche gauche).
   Suivre les instructions du projet K4-Jailbreak.
3. Copier à la racine de la Kindle :
   - `KUAL-KDK-1.0.azw2` dans `documents/` ;
   - `MRInstaller` dans `extensions/` et un dossier `mrpackages/` vide ;
   - KOReader : `koreader/` et `extensions/koreader/` ;
   - Revive : `revive/` et `extensions/revive/`.
4. Éjecter le disque, débrancher, puis dans KUAL (bibliothèque Amazon) lancer
   **Revive → Install or update**, et redémarrer (**Menu → Settings → Menu → Restart**).
   La Kindle affiche Revive.

## Installer k4ui

La Kindle doit être sur l'interface Amazon pour que le PC voie son disque USB. Si elle
démarre sur Revive/k4ui : redémarrer en **maintenant Back** pendant le démarrage donne
l'interface Amazon pour cette session (Revive passe alors la main à l'interface Amazon).

1. Brancher la Kindle en USB et attendre que le lecteur apparaisse sur le PC.
2. Copier à la racine de la Kindle (là où se trouvent `documents/` et `extensions/`) les
   deux dossiers du dépôt :
   - `kindle/usb/k4ui/` → `/mnt/us/k4ui/`
   - `kindle/usb/extensions/k4ui/` → `/mnt/us/extensions/k4ui/`

   On doit obtenir `/mnt/us/k4ui/bin/k4ui` et `/mnt/us/extensions/k4ui/k4ui.sh`.
   Éjecter le disque proprement, puis débrancher.
3. Sur la Kindle, ouvrir **KUAL** (dans la bibliothèque Amazon) → **k4ui** →
   **« Installer / mettre à jour k4ui »**. Attendre le message de fin.
4. Redémarrer : **Menu → Settings → Menu → Restart**. La Kindle démarre sur k4ui.
5. Au premier lancement, l'assistant demande la langue, le pays, la ville, le nom,
   l'heure, le thème, la taille du texte, le contraste et l'écran de veille.
   Pour la météo et la bibliothèque en ligne : **Réglages → Connectivité → Wi-Fi**.

**Mise à jour de k4ui** : le plus simple est de prendre le fichier `k4ui-<version>.zip`
de la page Releases, de l'extraire, puis de copier les dossiers `k4ui`, `extensions` et
`revive` à la racine de la Kindle (accepter de remplacer). Le dossier `revive` du zip
contient les 21 fonds d'écran (`rb-*.png` et `perso-grimoire.png`) : il fusionne avec le
dossier Revive déjà présent, puis k4ui 1.3.4 supprime tout seul les anciennes images
(pack Revive, packs 1.3.2 et 1.3.3) au premier démarrage. Sinon, recopier les dossiers du
dépôt (étape 2). Puis KUAL → k4ui → « Installer / mettre à jour k4ui », et redémarrer.

**Vérifier la version installée** : Réglages → À propos → « Numéro de build » (1.3.4
pour cette version) et première ligne de `/mnt/us/k4ui/k4ui.log` (`k4ui start 1.3.4`).

**Après une mise à jour de Revive** (« Revive → Install or update » ou copie USB) :
relancer KUAL → k4ui → « Installer / mettre à jour k4ui », puis redémarrer. Revive
réécrit `revive/bin/home` à chaque installation.

## Revenir à Revive ou désinstaller

- **KUAL → k4ui → « Désinstaller k4ui (remettre Revive) »**, puis redémarrer : le
  lanceur d'origine et la liste md5 de Revive sont restaurés. `k4ui.save`, `library/`
  et les livres de `documents/` sont conservés.
- Pour ouvrir KUAL quand la Kindle démarre sur k4ui/Revive : redémarrer en **maintenant
  Back** pendant le démarrage, puis ouvrir KUAL dans la bibliothèque Amazon.
- Dans k4ui : **Réglages → Général → « Lancer l'interface Amazon »** (sans désinstaller)
  ou **« Désactiver Revive »** (coupe Revive au prochain démarrage).

## Dépannage

- **La Kindle ne démarre pas sur k4ui** : consulter `/mnt/us/k4ui/k4ui.log` (journal,
  lisible par USB sous l'interface Amazon ou par SSH). Redémarrer en maintenant **Back**
  pour revenir à l'interface Amazon, puis KUAL → k4ui → « Désinstaller k4ui ».
- **KUAL → k4ui affiche « Revive is not installed »** : installer Revive d'abord
  (KUAL → Revive → Install or update), puis redémarrer.
- **Pas de Wi-Fi, de météo ni de bibliothèque en ligne** : la Kindle 4 ne voit que les
  réseaux 2,4 GHz. Vérifier le réseau et le mot de passe dans Réglages → Connectivité →
  Wi-Fi. L'heure se met à jour toute seule au premier accès Internet.
- **Un livre ne s'ouvre pas** : le lecteur intégré lit EPUB, TXT, MD et MOBI/AZW/AZW3.
- **Écrans de veille** : déposer des images PNG ou JPG 600×800 dans
  `/mnt/us/k4ui/files/`, puis Applications → Fonds d'écran → Menu → « Ajouter depuis les
  fichiers ». Un PNG à fond transparent affiche le dessin par-dessus la page du livre
  quand la Kindle se met en veille dans un livre.
- Ne pas réinitialiser la Kindle : ce n'est pas nécessaire pour k4ui et cela efface
  tous les réglages et les livres.

## Limites connues

- **Transfert USB vers le PC** : Réglages → Connectivité → « Transfert USB (PC) »,
  puis brancher le câble : la Kindle apparaît sur le PC comme lecteur USB (« Kindle »).
  Copier les fichiers, éjecter le lecteur sur le PC, puis appuyer sur Retour (ou
  débrancher) : k4ui redémarre et voit les nouveaux livres. Si l'export échoue, un
  écran de diagnostic s'affiche et le journal `/mnt/us/k4ui/k4ui.log` (lignes `usb:`)
  donne la cause ; l'interface Amazon reste un dépannage possible.
- Entrées de menu sans effet pour l'instant : Cloud, Éteindre, réinitialisation d'usine,
  mise à jour système, sauvegarde, restauration, nettoyage du stockage, journaux.
- Formats non pris en charge dans k4ui : PDF, FB2, DJVU et CBZ (ces fichiers sont
  listés s'ils sont dans `documents/` mais ne s'ouvrent pas).
- La bibliothèque en ligne dépend d'un service tiers (Z-Library) : compte obligatoire,
  disponibilité et légalité variables selon les pays.

## Compiler

### Binaire Kindle (ARM)

Le binaire précompilé est fourni dans `kindle/usb/k4ui/bin/k4ui` (ARM statique, 1,7 Mo).
Pour le reconstruire :

- Prérequis : toolchain `arm-none-linux-gnueabihf` (GCC 13.2), FreeType 2.13.3,
  mbedTLS 2.28.8 et zlib 1.3.1 compilés en statique pour ARM. Ils vont dans `.tools/`
  (voir `.tools/setup.sh`, prévu pour un PC Windows avec Git Bash : il télécharge la
  toolchain ARM, compile les bibliothèques et lance la compilation ; sur Linux, adapter
  le script à un compilateur ARM natif).
- Lancer `bash kindle/ui/build-kindle.sh`. Le résultat va dans
  `kindle/ui/build-kindle/k4ui` et il est copié dans `kindle/usb/k4ui/bin/k4ui`.

### Simulateur PC (Windows)

`bash kindle/ui/build-sim.sh` construit `kindle/ui/build/k4ui-sim.exe` (interface dans
une fenêtre, avec souris et clavier). Il faut MinGW-w64, FreeType et libpng (non
détaillés ici). Le simulateur sert au développement de l'interface ; il n'ouvre pas les
livres externes et n'a pas les fonctions propres à la Kindle (veille, Wi-Fi, etc.).

## Structure du dépôt

```
kindle/ui/src/               code source C
  app.c, app.h               interface (écrans, menus, lecteur, applications)
  main_kindle.c              code Kindle (écran, touches, Wi-Fi, HTTP, KOReader, USB)
  main_sim.c                 simulateur PC
  epub.c, epub.h             lecture EPUB / TXT / MOBI (texte et images)
  gfx.c, gfx.h, lang.c, lang.h  dessin et traductions
kindle/ui/build-kindle.sh    compilation du binaire Kindle
kindle/ui/build-sim.sh       compilation du simulateur PC
kindle/usb/k4ui/             à copier dans /mnt/us/k4ui/ (binaire + README)
kindle/usb/extensions/k4ui/  à copier dans /mnt/us/extensions/k4ui/ (menu KUAL + installeur)
kindle/usb/revive/wallpapers/  21 fonds d'écran 600×800 (20 de ReaderBackdrop + perso-grimoire ; dossier revive à fusionner sur la Kindle)
.tools/setup.sh              installe la chaîne de compilation (Windows + Git Bash)
```

## Crédits et services

- **Revive** (© 2026 Almiqdad H. G. A. Yahya, licence MIT) : démarrage alternatif,
  premier écran d'accueil et écrans de veille — <https://github.com/miqdadgithub/K4>
- **KOReader** (GPLv3) : polices Noto et certificat HTTPS utilisés par k4ui —
  <https://github.com/koreader/koreader>
- **K4-Jailbreak**, **KUAL**, **MRInstaller** : voir leurs projets respectifs.
- Bibliothèques liées : FreeType (licence FreeType / GPLv2), mbedTLS 2.28.8
  (Apache-2.0), zlib 1.3.1 (licence zlib). `stb_image.h` : domaine public / MIT
  (© 2017 Sean Barrett).
- **ReaderBackdrop** — <https://www.readerbackdrop.com> : les 20 premiers fonds d'écran
  affichés sur sa page d'accueil (chat, Totoro, Argonath, Grande Vague, lecture, lune,
  dragon…), adaptés en 600×800 pour la Kindle 4 ; ils remplacent les anciennes images
  de Revive.
- **Fond personnel** — `perso-grimoire.png` : image fournie par l'utilisateur (main de
  squelette tenant un grimoire à tête de mort).
- Services en ligne utilisés : Open-Meteo (météo et géocodage), Wikipédia,
  freedictionaryapi.com (dictionnaire), Google Translate et MyMemory (traduction),
  DuckDuckGo Lite / Bing / Mojeek (recherche), Z-Library (bibliothèque en ligne).

Détails : voir [`CREDITS.md`](CREDITS.md).

## Licence

MIT — voir [`LICENSE`](LICENSE).
