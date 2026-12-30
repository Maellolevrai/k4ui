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

En plus des images de Revive et des packs existants, 12 fonds d'écran viennent de la
galerie communautaire **ReaderBackdrop** — <https://www.readerbackdrop.com> (téléchargés
en décembre 2026, convertis en 600×800 gris pour la Kindle 4 ; les images à fond
transparent sont enregistrées en gris + transparence) :

- « Knight, Death and the Devil, by Albrecht Durer » (Albrecht Dürer) — `/backgrounds/wratjygi2pytklo`
- « Melencolia I » (Albrecht Dürer) — `/backgrounds/81o6vtlsielf18b`
- « Architectural engraving of a grand classical interior with a dome » — `/backgrounds/t6hgb3hfqhi332e`
- « Skeleton with military uniform and rose » — `/backgrounds/cnock752fqadv6e`
- « Raven » — `/backgrounds/namnr0y4nfo9h37`
- « The Crow » — `/backgrounds/a8f2da7b6822cfb`
- « Skeleton » — `/backgrounds/a8392d67c9d46a4`
- « The Reader Tarot Card (transparent card) » — `/backgrounds/c9likw91i4vgvhf`
- « Death Tarot card (transparent version) » — `/backgrounds/l9qf9wnquvd85nf`
- « Dark Castle » — `/backgrounds/ac50cea34ec1df5`
- « Castle Tower » — `/backgrounds/ad738218823836e`
- « Knight 2 » — `/backgrounds/abca00374a69315`

Fichiers `rb-*.png` dans `kindle/usb/revive/wallpapers/`. Les droits restent à leurs
auteurs et à ReaderBackdrop ; usage personnel sur la Kindle.

Les noms et marques cités appartiennent à leurs propriétaires respectifs. Ce projet n'est
pas affilié à Amazon.
