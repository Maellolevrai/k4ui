# Crédits et licences

k4ui s'appuie sur des projets et des services tiers. Merci à leurs auteurs.

## Logiciels

- **Revive** — © 2026 Almiqdad H. G. A. Yahya — licence MIT
  <https://github.com/miqdadgithub/K4>
  Fournit le démarrage alternatif de la Kindle 4, l'écran d'accueil d'origine
  (`revive/bin/home`, remplacé par k4ui), les scripts de session, les écrans de veille et
  le menu KUAL « Revive ». Le texte de sa licence est dans son archive (`revive/LICENSE.txt`).
- **KOReader** — licence GPLv3 — <https://github.com/koreader/koreader>
  Fournit les polices Noto (`/mnt/us/koreader/fonts/noto`) et le certificat HTTPS
  (`/mnt/us/koreader/data/ca-bundle.crt`) que k4ui utilise. KOReader est aussi le lecteur
  utilisé par Revive.
- **K4-Jailbreak** — <https://github.com/KindleModding/K4-Jailbreak>
- **KUAL** et **MRInstaller (MRPI)** — lanceur de menus pour Kindle et installeur de
  paquets.

## Bibliothèques liées ou incluses

- **FreeType 2.13.3** — licence FreeType (FTL) ou GPLv2 — <https://freetype.org>
  Rendu des polices (liée en statique dans le binaire Kindle).
- **mbedTLS 2.28.8** — Apache-2.0 — <https://github.com/Mbed-TLS/mbedtls>
  Connexions HTTPS (liée en statique dans le binaire Kindle).
- **zlib 1.3.1** — licence zlib — <https://zlib.net>
  Décompression des EPUB et des réponses HTTP (liée en statique dans le binaire Kindle).
- **stb_image.h** — domaine public ou MIT — © 2017 Sean Barrett —
  <https://github.com/nothings/stb>
  Décodage des images PNG / JPEG (inclus dans `kindle/ui/src/stb_image.h`, licence en fin
  de fichier).

## Services en ligne (utilisés par k4ui, sans affiliation)

- **Open-Meteo** — météo et recherche de villes — <https://open-meteo.com>
- **Wikipédia** — articles — <https://fr.wikipedia.org>
- **freedictionaryapi.com** — définitions — <https://freedictionaryapi.com>
- **Google Translate** et **MyMemory** — traduction —
  <https://translate.googleapis.com> et <https://api.mymemory.translated.net>
- **DuckDuckGo Lite**, **Bing**, **Mojeek** — recherche web
- **Z-Library** — bibliothèque en ligne : service tiers, compte obligatoire ; k4ui
  n'héberge aucun livre et n'est pas affilié à ce service.

## Fonds d'écran

Les 61 fonds d'écran fournis dans `kindle/usb/revive/wallpapers/` (fichiers `rb-*.png`, 600×800 gris) viennent de la galerie communautaire **ReaderBackdrop** — <https://www.readerbackdrop.com> (téléchargés en décembre 2026, convertis pour la Kindle 4 ; 16 images à fond transparent sont enregistrées en gris + transparence). Ils remplacent les anciennes images du pack Revive, supprimées automatiquement au premier démarrage de k4ui 1.3.2.

| Fichier | Titre sur ReaderBackdrop | Auteur | Page |
|---|---|---|---|
| `rb-alchemical-scales.png` | Alchemical symbol with scales and landscape | Admin | `/backgrounds/2gus8ikhzf0sfyt` |
| `rb-anglie-provincia.png` | Anglie Provincia woodcut illustration | Admin | `/backgrounds/pxh0dbwzyzbuzen` |
| `rb-berserker-armor.png` | Berserker Armor | Jelly | `/backgrounds/a24e0c2331329fc` |
| `rb-castle-lake.png` | Fantasy castle city landscape reflected in water | Admin | `/backgrounds/7lz0ll5qk7nilzj` |
| `rb-castle-tower.png` | Castle Tower | Admin | `/backgrounds/ad738218823836e` |
| `rb-castle-town.png` | Medieval Townscape with Castle and River | Admin | `/backgrounds/67dt02w7tidvmfc` |
| `rb-cat-books.png` | Black cat sitting on stack of books with flowers | Admin | `/backgrounds/z5pfpwejw00fbfq` |
| `rb-crow-books.png` | The Crow | Alephvzla | `/backgrounds/a8f2da7b6822cfb` |
| `rb-dark-castle.png` | Dark Castle | Alephvzla | `/backgrounds/ac50cea34ec1df5` |
| `rb-dark-flowers.png` | Floral still life with insects and wheat | Admin | `/backgrounds/d6lvpn1py0n3325` |
| `rb-death-tarot.png` | Death Tarot card (transparent version) | Backtoreading | `/backgrounds/l9qf9wnquvd85nf` |
| `rb-death-woodcut.png` | Saint George slaying the dragon, woodcut illustration | Admin | `/backgrounds/0s8gmjkswme2hxg` |
| `rb-demon.png` | Demon with horns and glowing eyes looms over a figure | Admin | `/backgrounds/le3slimqio7q7dc` |
| `rb-dragon-engraving.png` | Dragon | Jelly | `/backgrounds/ac77d2a078de772` |
| `rb-durer-knight.png` | Knight, Death and the Devil, by Albrecht Durer | JayGatsby | `/backgrounds/wratjygi2pytklo` |
| `rb-durer-melencolia.png` | Melencolia I | Admin | `/backgrounds/81o6vtlsielf18b` |
| `rb-durer-witch.png` | Witch Riding Backwards on a Goat, by Albrecht Durer | JayGatsby | `/backgrounds/8obcp62fxpuiysv` |
| `rb-engraving-dome.png` | Architectural engraving of a grand classical interior with a dome | Admin | `/backgrounds/t6hgb3hfqhi332e` |
| `rb-fish-skull-woman.png` | Woman with fish skull helmet holding a staff | Admin | `/backgrounds/mpntnwh14d761y3` |
| `rb-forest-figure.png` | Figure with staff in a dark, gnarled forest | Admin | `/backgrounds/3kmrn8m526bld2b` |
| `rb-fortified-city.png` | Woodcut of a fortified medieval city with rivers and hills | Admin | `/backgrounds/y5nz3vmwwbiiocl` |
| `rb-gothic-vampire.png` | Gothic Angelic Vampire | Admin | `/backgrounds/1mmnze5mnt0gdac` |
| `rb-hand-anatomy.png` | Anatomy of the human hand skeleton and muscles | Admin | `/backgrounds/4vd7pjqc769wpda` |
| `rb-hermit.png` | The Hermit (inspired by the Tarot card) | Backtoreading | `/backgrounds/fjabvoucrc43eb8` |
| `rb-hunter.png` | Hunter with Saw Cleaver and Evelyn | Admin | `/backgrounds/adsb6tjimiygjqw` |
| `rb-knight-dragon.png` | Man on horse flees a massive dragon in a desert landscape | Admin | `/backgrounds/pkcgkw6i5ad2d2d` |
| `rb-knight-engraving.png` | knight | Milan | `/backgrounds/ad5b7c438a58862` |
| `rb-knight-helmet.png` | Knight 2 | jdut22 | `/backgrounds/abca00374a69315` |
| `rb-lantern-woman.png` | Woman with lantern looking into darkness | Admin | `/backgrounds/cgw2nydppptob10` |
| `rb-medieval-city.png` | Engraving of a sprawling medieval city with mountains | Admin | `/backgrounds/9ts13zpmb4l9nsd` |
| `rb-mermaid.png` | Vintage mermaid | Backtoreading | `/backgrounds/31b8o3y3hmniijx` |
| `rb-moon-tarot.png` | The Moon Tarot Card | Backtoreading | `/backgrounds/39b7ggqcj9c5e8f` |
| `rb-octopus-book.png` | Octopus reading a glowing book | Admin | `/backgrounds/yg4ikv8oksu6q4h` |
| `rb-old-books.png` | Rows of old books on shelves | Admin | `/backgrounds/d7ki1gwa653i5c8` |
| `rb-owl.png` | Ornate Owl Illustration | Admin | `/backgrounds/d6dzx17c6no286x` |
| `rb-premonition.png` | Premonition | CrazyDiamond | `/backgrounds/5mp7j4odh6j1chu` |
| `rb-prison-arches.png` | Pen and ink drawing of a vast, dark prison interior | Admin | `/backgrounds/4a0sgu6rvqp1m0l` |
| `rb-raven.png` | Raven | Fff | `/backgrounds/namnr0y4nfo9h37` |
| `rb-raven-snow.png` | Woman in snow with a raven | Admin | `/backgrounds/09ashclwkhjya3o` |
| `rb-reader-card.png` | The Reader | Alephvzla | `/backgrounds/ae34781dde136b0` |
| `rb-reader-tarot.png` | The Reader Tarot Card (transparent card) | Backtoreading | `/backgrounds/c9likw91i4vgvhf` |
| `rb-reaper-tarot.png` | The Reaper | Alephvzla | `/backgrounds/a095fe6b52b0647` |
| `rb-roman-ruins.png` | Ruins of Roman architecture with figures | Admin | `/backgrounds/8nqh7jwnohcxchx` |
| `rb-ship-waterfall.png` | Ship sailing past a giant waterfall | Admin | `/backgrounds/j7ltteldaew61jz` |
| `rb-skeleton-flowers.png` | Skeleton | Admin | `/backgrounds/a8392d67c9d46a4` |
| `rb-skeleton-rose.png` | Skeleton with military uniform and rose | Admin | `/backgrounds/cnock752fqadv6e` |
| `rb-skull-anatomy.png` | Anatomical illustration of the human skull from the front | Admin | `/backgrounds/2fndj4nsnms30i6` |
| `rb-skull-border.png` | skull border soko wallpaper | sam | `/backgrounds/a5e0c3615edd287` |
| `rb-socrates.png` | The Death of Socrates | Admin | `/backgrounds/7xo27yc85r1cwwm` |
| `rb-spine-anatomy.png` | Vintage Human Spine Illustration | Admin | `/backgrounds/xznb9ucdj6nmxi8` |
| `rb-stag.png` | Black and white sketch of a stag's head | Admin | `/backgrounds/u095vq3zkzif243` |
| `rb-tentacle-train.png` | Train with tentacles emerging from smoke | Admin | `/backgrounds/7fc5oihuyexi1e0` |
| `rb-torso-anatomy.png` | Human Torso Skeleton and Pelvis | Admin | `/backgrounds/x872y8gqfdqzu7i` |
| `rb-tower-tarot.png` | The Tower Tarot Card | Backtoreading | `/backgrounds/fxmvcxe4s71f3wr` |
| `rb-tree-city.png` | Dark fantasy tree city map | Admin | `/backgrounds/dl5led9kw1ex70j` |
| `rb-void-sovereign.png` | Void Sovereign | x_R | `/backgrounds/w6u3sb8yh4cugyr` |
| `rb-warrior-army.png` | Single warrior faces an army | Admin | `/backgrounds/31kicfsld5o838d` |
| `rb-warrior-demon.png` | Warrior fights suspended demon | Admin | `/backgrounds/h43ndf80rudt59s` |
| `rb-witch-spires.png` | Witch on broomstick flying over gothic spires | Admin | `/backgrounds/361edp2t7t08rqj` |
| `rb-wolves-moon.png` | Three wolves howling at the full moon | Admin | `/backgrounds/59rcf1bhacmuwob` |
| `rb-woman-sun.png` | The Woman Clothed with the Sun and the Dragon | Admin | `/backgrounds/w541dc02bwtzcyn` |

Les droits restent à leurs auteurs et à ReaderBackdrop ; usage personnel sur la Kindle.

Les noms et marques cités appartiennent à leurs propriétaires respectifs. Ce projet n'est
pas affilié à Amazon.
