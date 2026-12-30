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

Les 22 fonds d'écran fournis dans `kindle/usb/revive/wallpapers/` (fichiers `rb-*.png`, 600×800 gris) sont une sélection resserrée de dessins simples et nets de la galerie communautaire **ReaderBackdrop** — <https://www.readerbackdrop.com> (téléchargés en décembre 2026, convertis pour la Kindle 4 ; 13 images à fond transparent sont enregistrées en gris + transparence). Ils remplacent les anciennes images du pack Revive et le grand pack de la 1.3.2, supprimés automatiquement au premier démarrage de k4ui 1.3.3.

| Fichier | Titre sur ReaderBackdrop | Auteur | Page |
|---|---|---|---|
| `rb-castle-tower.png` | Castle Tower | Admin | `/backgrounds/ad738218823836e` |
| `rb-cat-books.png` | Black cat sitting on stack of books with flowers | Admin | `/backgrounds/z5pfpwejw00fbfq` |
| `rb-crow-books.png` | The Crow | Alephvzla | `/backgrounds/a8f2da7b6822cfb` |
| `rb-dark-castle.png` | Dark Castle | Alephvzla | `/backgrounds/ac50cea34ec1df5` |
| `rb-death-tarot.png` | Death Tarot card (transparent version) | Backtoreading | `/backgrounds/l9qf9wnquvd85nf` |
| `rb-durer-knight.png` | Knight, Death and the Devil, by Albrecht Durer | JayGatsby | `/backgrounds/wratjygi2pytklo` |
| `rb-hermit.png` | The Hermit (inspired by the Tarot card) | Backtoreading | `/backgrounds/fjabvoucrc43eb8` |
| `rb-knight-helmet.png` | Knight 2 | jdut22 | `/backgrounds/abca00374a69315` |
| `rb-moon-tarot.png` | The Moon Tarot Card | Backtoreading | `/backgrounds/39b7ggqcj9c5e8f` |
| `rb-raven.png` | Raven | Fff | `/backgrounds/namnr0y4nfo9h37` |
| `rb-reader-tarot.png` | The Reader Tarot Card (transparent card) | Backtoreading | `/backgrounds/c9likw91i4vgvhf` |
| `rb-skeleton-flowers.png` | Skeleton | Admin | `/backgrounds/a8392d67c9d46a4` |
| `rb-skeleton-rose.png` | Skeleton with military uniform and rose | Admin | `/backgrounds/cnock752fqadv6e` |
| `rb-skull-border.png` | skull border soko wallpaper | sam | `/backgrounds/a5e0c3615edd287` |
| `rb-skull-emblem.png` | Skull Axe Flail | RightHandZer0 | `/backgrounds/01k8badj7o8y0mw` |
| `rb-skull-paint.png` | Skull | Sim | `/backgrounds/a463703b4f28ef4` |
| `rb-tower-tarot.png` | The Tower Tarot Card | Backtoreading | `/backgrounds/fxmvcxe4s71f3wr` |
| `rb-tree-landscape.png` | minimal landscape | nari | `/backgrounds/ab0a7893d4b97e7` |
| `rb-void-sovereign.png` | Void Sovereign | x_R | `/backgrounds/w6u3sb8yh4cugyr` |
| `rb-warrior-army.png` | Single warrior faces an army | Admin | `/backgrounds/31kicfsld5o838d` |
| `rb-warrior-demon.png` | Warrior fights suspended demon | Admin | `/backgrounds/h43ndf80rudt59s` |
| `rb-witch-moon.png` | Silhouette of witch flying on a broomstick against the moon | Admin | `/backgrounds/21h0upvw5e280g6` |

Les droits restent à leurs auteurs et à ReaderBackdrop ; usage personnel sur la Kindle.

Les noms et marques cités appartiennent à leurs propriétaires respectifs. Ce projet n'est
pas affilié à Amazon.
