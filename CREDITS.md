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

Les 81 fonds d'écran fournis dans `kindle/usb/revive/wallpapers/` (600×800 gris) sont :

- les **20 premiers fonds affichés sur la page d'accueil de ReaderBackdrop** — <https://www.readerbackdrop.com> (relevés le 30 décembre 2026) ;
- **60 autres fonds** du classement des téléchargements du mois de ReaderBackdrop (rangs suivants du même classement, titres en double écartés), relevés le 30 décembre 2026 ;
- un **fond personnel** fourni par l'utilisateur : `perso-grimoire.png` (main de squelette tenant un grimoire à tête de mort).

Images converties pour la Kindle 4 ; 59 images sont à fond transparent (gris + transparence) et laissent voir la page du livre lu pendant la veille. Ce pack remplace toutes les anciennes images (pack Revive, packs 1.3.2 et 1.3.3, pack 1.3.4), supprimées automatiquement au premier démarrage de k4ui 1.3.5.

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
| `rb-man-lying-in-grass-looki.png` | Man lying in grass, looking up | Admin | `/backgrounds/rbm9msg7ik72fhk` |
| `rb-blue-flowers.png` | Blue Flowers | chaosmere | `/backgrounds/u9jvqmxyx2zjj11` |
| `rb-reader-girl.png` | Reader Girl | Tasha | `/backgrounds/j17rpyb19f0n8oe` |
| `rb-hands-reaching-up-to-a-s.png` | Hands reaching up to a starry night sky | Admin | `/backgrounds/yw5k80v9yu5km84` |
| `rb-reader-nutritional-facts.png` | Reader Nutritional Facts | William | `/backgrounds/wvnc28dfs76ly1w` |
| `rb-blue-flower.png` | Blue Flower | chaosmere | `/backgrounds/ueptmia0ttxdnmk` |
| `rb-biblioteca-2.png` | biblioteca 2 | mailliw | `/backgrounds/axluwybg75md0dx` |
| `rb-shhh-i-d-like-to-read-un.png` | shhh.. i'd like to read undisturbed | qveeniie | `/backgrounds/2oxrb6xhll5sasn` |
| `rb-where-the-wings-touch-th.png` | Where the Wings Touch the Soul | chaosmere | `/backgrounds/scimm591ukur5wc` |
| `rb-five-cats-on-a-stone-wal.png` | Five cats on a stone wall | Admin | `/backgrounds/mxv02z3xoqxlp2m` |
| `rb-tri-color-kitty-riding-t.png` | Tri color kitty riding the waves | Deci | `/backgrounds/sytjo6dl6j0w2ji` |
| `rb-cute-gray-cat-sleeping-c.png` | Cute gray cat sleeping curled up | Admin | `/backgrounds/uamuvl0unaxqenp` |
| `rb-see-me-feel-me-touch-me.png` | See me, feel me . . . touch me, heal me | 12_inch_pianist | `/backgrounds/wa03r86jlxapn12` |
| `rb-rise-and-shine.png` | Rise and Shine | 12_inch_pianist | `/backgrounds/fcn8iedx6ilmy6o` |
| `rb-miyamoto-musashi-with-no.png` | Miyamoto Musashi with no background | The0thseat | `/backgrounds/wxwxvl7b0gsip3p` |
| `rb-black-and-white-illustra.png` | Black and white illustration of a snarling wolf or dog creature | Admin | `/backgrounds/cbjwfxnc6zbageg` |
| `rb-harry-potter.png` | Harry Potter | AquaRyel | `/backgrounds/kfno9d9xihxuy8g` |
| `rb-stand-by-me.png` | Stand by Me | Royal | `/backgrounds/vgvir9tnbg1n7k5` |
| `rb-crow.png` | Crow | AquaRyel | `/backgrounds/g3hdheg2yjp95je` |
| `rb-sleeping-fox.png` | Sleeping Fox | Jenny | `/backgrounds/41gmud9h72kxjxp` |
| `rb-merry-christmas-charlie.png` | Merry Christmas Charlie Brown | 12_inch_pianist | `/backgrounds/wjbweh6scy70cdk` |
| `rb-come-on-through-to-the-o.png` | Come on through to the other side | 12_inch_pianist | `/backgrounds/fktwwd1rs3ckr1h` |
| `rb-premonition-2.png` | Premonition | CrazyDiamond | `/backgrounds/5mp7j4odh6j1chu` |
| `rb-flower-frame.png` | Flower Frame | chaosmere | `/backgrounds/bqv9qoczxgwueel` |
| `rb-lacy-cat.png` | Lacy cat | qveeniie | `/backgrounds/59iuzftubexdgj4` |
| `rb-persimmon-branch.png` | Persimmon Branch | chaosmere | `/backgrounds/klojoqrfmsfyw5i` |
| `rb-so-many-books-so-little.png` | So many books, so little sleep | 12_inch_pianist | `/backgrounds/fu4ddj4r7al17e2` |
| `rb-whitch-cat.png` | Whitch Cat | AquaRyel | `/backgrounds/yd8bhwtfn49ipvs` |
| `rb-tama.png` | tama | maiidesuu | `/backgrounds/cnwe1qyg9zytgz2` |
| `rb-face-1.png` | face 1 | voterque | `/backgrounds/jczgop6tvxas6c1` |
| `rb-always-adding-to-my-tbr.png` | Always adding to my TBR | Deci | `/backgrounds/khjcj7ezo2m0mj2` |
| `rb-ocean-creatures.png` | Ocean Creatures | chaosmere | `/backgrounds/m0wc4a4vriynmr6` |
| `rb-pixel-cloud.png` | Pixel Cloud | Hierarchy | `/backgrounds/b2f9dbq3whkwqwd` |
| `rb-hands-2.png` | Hands 2 | chaosmere | `/backgrounds/6drb2sknhehm5o4` |
| `rb-the-hermit.png` | The Hermit | annwn | `/backgrounds/th0ovizo64y8xuj` |
| `rb-musashi.png` | Musashi | pintomole | `/backgrounds/8rrx7iqq7moy1m0` |
| `rb-read-more-text-art.png` | Read More text art | Admin | `/backgrounds/1qbj5gh2zef5axj` |
| `rb-ichigo-and-orihime-tybw.png` | Ichigo and Orihime TYBW | StarryEyes | `/backgrounds/rukeehlr9i8ovv4` |
| `rb-lifting-the-veil-to-new.png` | Lifting the veil to new worlds | 12_inch_pianist | `/backgrounds/vidwlmrslad2e9q` |
| `rb-surreal-collage-with-a-g.png` | Surreal collage with a girl, moon, and clock | Admin | `/backgrounds/6z23zosp1tvnrij` |
| `rb-frieren-with-the-pearl-e.png` | Frieren with the Pearl Earring | chaosmere | `/backgrounds/b2sfcsgaq2d19at` |
| `rb-totoro-and-jiji-nightwat.png` | Totoro and Jiji nightwatch | 12_inch_pianist | `/backgrounds/j8zbbf9utog9w4a` |
| `rb-jurassic-park.png` | Jurassic Park | Krishna | `/backgrounds/p9prk231yf403it` |
| `rb-two-black-cats-with-wide.png` | Two black cats with wide eyes | Admin | `/backgrounds/o7rkuh0nztlqlb6` |
| `rb-koi.png` | Koi | chaosmere | `/backgrounds/53skx4l8c4xny3v` |
| `rb-keep-out.png` | keep out | AquaRyel | `/backgrounds/k7hz1nkcgfmv6ye` |
| `rb-pencil-sketch-of-a-fanta.png` | Pencil sketch of a fantastical castle on a rocky cliff | Admin | `/backgrounds/s1btog6srn1ude0` |
| `rb-falling-angel-hyper-real.png` | Falling Angel hyper realism | Deci | `/backgrounds/f4gyxlbtci5eyxx` |
| `rb-don-t-panic-and-never-fo.png` | Don't Panic and never forget your towel | 12_inch_pianist | `/backgrounds/32os6vxqtjx2igl` |
| `rb-road-trip-in-the-dbz-tur.png` | Road-trip in the DBZ Turtle Camper | 12_inch_pianist | `/backgrounds/il6rzxwgazpl45u` |
| `rb-gojo-and-geto.png` | Gojo and Geto | chaosmere | `/backgrounds/xfaghhy9fvbe85x` |
| `rb-book-on-world-off.png` | Book On, World Off | Deci | `/backgrounds/naqu53c66yoyjh3` |
| `rb-gta.png` | GTA | Sandruski | `/backgrounds/jxjlzb2dzcnb56b` |
| `rb-woman.png` | woman | AquaRyel | `/backgrounds/slbmhx7p7zk7n3j` |
| `rb-spiral.png` | Spiral | CrazyDiamond | `/backgrounds/kelrsjdpzjwqgib` |
| `rb-hands.png` | Hands | chaosmere | `/backgrounds/q381hp5x0zdu37j` |
| `rb-angel.png` | angel | AquaRyel | `/backgrounds/yrom6ihoj6m7gjx` |
| `rb-milk-drunk-on-acotar.png` | Milk drunk on ACOTAR | Deci | `/backgrounds/gtkp7wtzk87c6em` |
| `rb-calvin-and-hobbes-lookin.png` | Calvin and Hobbes looking at the stars | Admin | `/backgrounds/1s4xt2excoyqitm` |
| `rb-chobits-chi-and-freya.png` | Chobits chi and freya | StarryEyes | `/backgrounds/6ngfhgndz4ca1yg` |
| `perso-grimoire.png` | fond personnel de l'utilisateur | — | — |

Les droits des images ReaderBackdrop restent à leurs auteurs et à ReaderBackdrop ; usage personnel sur la Kindle.

Les noms et marques cités appartiennent à leurs propriétaires respectifs. Ce projet n'est
pas affilié à Amazon.
