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

Les 21 fonds d'écran fournis dans `kindle/usb/revive/wallpapers/` (600×800 gris) sont : les 20 premiers fonds affichés sur la page d'accueil de la galerie communautaire **ReaderBackdrop** — <https://www.readerbackdrop.com> (relevés le 30 décembre 2026, convertis pour la Kindle 4 ; 13 d'entre eux sont à fond transparent), plus un fond personnel fourni par l'utilisateur (`perso-grimoire.png`, main de squelette tenant un grimoire à tête de mort, avec transparence). Toutes les images à fond transparent laissent voir la page du livre lu pendant la veille. Ce pack remplace les anciennes images du pack Revive, le grand pack de la 1.3.2 et la sélection de la 1.3.3, supprimés automatiquement au premier démarrage de k4ui 1.3.4.

| Fichier | Titre sur ReaderBackdrop | Auteur | Page |
|---|---|---|---|
| `rb-cat-lick.png` | cat | AquaRyel | `/backgrounds/wqozb1v6kcb1g47` |
| `rb-totoro.png` | Totoro and Chu Totoro sketch | Admin | `/backgrounds/8qs81lcr2diy4vx` |
| `rb-argonath.png` | The Argonath from Lord of the Rings | Krishna | `/backgrounds/r24gohc9x7y018y` |
| `rb-five-cats.png` | Five cats sitting on a stone wall | Admin | `/backgrounds/3fn07qdu6phhwgp` |
| `rb-gothic-arches.png` | other | AquaRyel | `/backgrounds/l0516u0o7tdt5qc` |
| `rb-crescent-clouds.png` | Crescent moon behind stylized clouds | Admin | `/backgrounds/seony8v03i84auv` |
| `rb-wave-kitty.png` | The Great Wave vs Kitty | Deci | `/backgrounds/5l1ql6dovsqjyjd` |
| `rb-soot-sprites.png` | Three soot sprites holding stars | Admin | `/backgrounds/wzug2gyuwndt17f` |
| `rb-great-wave.png` | The Great Wave | chaosmere | `/backgrounds/nnasyv94fenh1m3` |
| `rb-cat-coffee.png` | cat | AquaRyel | `/backgrounds/zgwgbtg13v7t5y3` |
| `rb-raccoon.png` | racoon | AquaRyel | `/backgrounds/054mx2zegvic1ou` |
| `rb-ocean-shore.png` | Ocean Shore | chaosmere | `/backgrounds/yugsi065rfoco2x` |
| `rb-pearl-earring.png` | Girl with a Pearl Earring | Admin | `/backgrounds/24o9il9r8xcqr26` |
| `rb-book-stack.png` | Pretty book stack | Tasha | `/backgrounds/5kedq5htssjehde` |
| `rb-moon-books.png` | moon | AquaRyel | `/backgrounds/b5olccx7esgohqb` |
| `rb-moon-flowers.png` | moon | AquaRyel | `/backgrounds/sqco5f87c9k1uf1` |
| `rb-lemons-peonies.png` | Lemons and Peonies | chaosmere | `/backgrounds/dpktfbeg3az4ev6` |
| `rb-dragon.png` | Dragon | chaosmere | `/backgrounds/signr8wq1b3n1td` |
| `rb-cat-collage.png` | Cat Collage | indigo | `/backgrounds/gpewabhrk75fnry` |
| `rb-winnie-snow.png` | Winnie the poo winter scene | Mingi | `/backgrounds/5q2hbf1pe1rnuab` |
| `perso-grimoire.png` | fond personnel de l'utilisateur | — | — |

Les droits des images ReaderBackdrop restent à leurs auteurs et à ReaderBackdrop ; usage personnel sur la Kindle.

Les noms et marques cités appartiennent à leurs propriétaires respectifs. Ce projet n'est
pas affilié à Amazon.
