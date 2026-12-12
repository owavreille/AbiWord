# AbiWord 3.1 pour Windows, Linux et Macos

Portage non officiel d'AbiWord pour Windows 64 bits, y compris Windows 11, linux et MacOS.
Le programme reste sous licence GPL-2.0-or-later. Le nom AbiWord appartient
au projet d'origine, dont le site est [abisource.com](https://www.abisource.com/).

Installateur Windows : [AbiWord 3.1 pour Windows](https://github.com/owavreille/AbiWord/releases/tag/v3.1-windows)

Paquet Linux (`.deb` amd64) : [AbiWord 3.1 pour Linux](https://github.com/owavreille/AbiWord/releases/tag/v3.1-linux)

Fichier Macos (`.dmg` arm64) : [AbiWord 3.1 pour Macos](https://github.com/owavreille/AbiWord/releases/tag/v3.1-macos)

## Signature de l'exécutable

La signature Authenticode de l'exécutable et de l'installateur Windows est
appliquée par le job `package-windows` lorsque deux secrets d'Actions du
dépôt sont définis. Sans eux, la construction continue et la ligne Signature
du tableau de la version actuelle reste « non signée ».

Pour certifier les exécutables au prochain push sur `main` :

1. Exporter le certificat de signature de code au format PKCS#12 (`.pfx`),
   protégé par un mot de passe. Ce fichier et ce mot de passe restent hors
   du dépôt.
2. Encoder le PKCS#12 en base64. Les retours à la ligne sont acceptés :

   ```sh
   base64 < certificat.pfx
   ```

3. Ouvrir le dépôt sur GitHub, puis **Settings**, **Secrets and variables**,
   **Actions**, **New repository secret**. Créer ces deux secrets au niveau
   du dépôt :

   | Nom | Valeur |
   | --- | --- |
   | `WINDOWS_CERT_BASE64` | le PKCS#12 encodé en base64 |
   | `WINDOWS_CERT_PASSWORD` | le mot de passe du PKCS#12 |

4. Pousser sur `main`, ou relancer le workflow
   [CI / Builds multiplateformes](.github/workflows/ci.yml). Le job signe
   lors d'un push ou d'une publication. Pendant une pull request, il laisse
   les binaires tels quels.

`packaging/windows/sign-windows.sh` décode le certificat dans un fichier
temporaire, signe `abiword.exe` et les DLL du dossier de distribution, puis
l'installateur NSIS. La signature est Authenticode SHA-256, horodatée, puis
vérifiée. Quand elle est acceptée, la publication réécrit la ligne Signature
en « Authenticode SHA-256, horodatée ».

## Version actuelle

Le code de cette série est la **3.1**. `configure.ac` fixe le majeur à 3,
le mineur à 1 et le micro à 0. Le paquet et la bibliothèque portent le nom
de la série, `abiword-3.1` et `libabiword-3.1`. Le manifeste Windows annonce
`3.1.0.0`, en 64 bits, avec le niveau d'exécution `asInvoker`.

La dernière publication du projet AbiWord est la **3.0.5**. Ses sources et
ses paquets visent surtout Linux. Ce dépôt continue la série 3.1. Il en
produit l'installateur Windows x64, le paquet Debian et l'application
Cocoa pour macOS arm64.

L'installateur publié aujourd'hui est construit à partir du commit indiqué
ci-dessous. Un push sur `main` le remplace : le fichier, la taille, le
condensat, la signature et le commit sont alors réécrits dans ce tableau.

| | |
| --- | --- |
| Fichier | `AbiWord-3.1-windows-x64-setup.exe` |
| Taille | 31 925 028 octets |
| SHA-256 | `273e6aecd701653a25775c9541244b6d63eb4ce601ff35badcccf31684cedbf0` |
| Signature | non signée |
| Code source de ce binaire | `7d842224f707268437f669d98c59705e175619ba` |

Le même condensat est joint à la release dans `AbiWord-3.1-windows-x64-setup.exe.sha256`.

Pour le vérifier après le téléchargement :

```text
certutil -hashfile AbiWord-3.1-windows-x64-setup.exe SHA256
```

Le résultat doit être exactement le SHA-256 ci-dessus.

Ce binaire contient le programme, l'export PDF par Cairo, les greffons
OpenDocument, OpenXML, StarOffice (`.sdw`), EPUB, collaboration TCP et assistant
LLM (`libcurl`), les images clipart, la correction Enchant/Hunspell et les dictionnaires
embarqués. L'enregistrement
`.doc` écrit un document Word 97 (flux OLE `WordDocument` et `1Table`).
L'import `.doc` lit ces documents par wv 1.2.9. Le plancher d'API reste celui de Windows
2000 : le programme n'exige pas une API réservée à Windows 11. L'installateur
demande les droits d'administrateur parce qu'il copie les fichiers dans
`Program Files`.

L'installateur Windows est construit depuis ce dépôt par le workflow
public [CI / Builds multiplateformes](.github/workflows/ci.yml),
sur des machines hébergées par GitHub. Les bibliothèques tierces voyagent dans
l'installateur avec la signature de leur propre projet, lorsqu'elles en
ont une. `abiword.exe` porte le nom de produit AbiWord et la version 3.1.0.

L'assistant de langage et la collaboration TCP n'ouvrent une connexion que lorsque l'utilisateur les lance.

### Paquet Linux (`.deb`)

Un paquet Debian/Ubuntu 64 bits (`abiword_3.1.0-1_amd64.deb`) et son condensat
`abiword_3.1.0-1_amd64.deb.sha256` sont publiés sur la release
[v3.1-linux](https://github.com/owavreille/AbiWord/releases/tag/v3.1-linux)
(et joints aux publications GitHub Releases). Un push sur `main` reconstruit
et met à jour automatiquement ce paquet.

Il est compilé sur Ubuntu 24.04 LTS (`amd64`) avec les mêmes fonctionnalités
que la version Windows : interface GTK 3, export PDF, greffons OpenDocument,
OpenXML, StarOffice (`.sdw`), collaboration TCP, assistant LLM (`libcurl`),
Redland et correction Enchant/Hunspell.

Vérification du condensat et installation :

```sh
sha256sum -c abiword_3.1.0-1_amd64.deb.sha256
sudo apt install ./abiword_3.1.0-1_amd64.deb
```

### Image disque macOS (`.dmg`)

Une image disque Apple Silicon (`AbiWord-3.1.0-macos-arm64.dmg`) et son condensat
`AbiWord-3.1.0-macos-arm64.dmg.sha256` sont publiés sur la release
[v3.1-macos](https://github.com/owavreille/AbiWord/releases/tag/v3.1-macos).
Un push sur `main` reconstruit cette image et réécrit sa taille, son
condensat et son commit dans le tableau.

Elle est compilée sur macOS 15 arm64. Le plancher est macOS 14.0.
L'interface est Cocoa. L'export PDF est écrit par Core Graphics, à
72 points par pouce. Les greffons embarqués sont OpenDocument, OpenXML,
StarOffice (`.sdw`), EPUB, collaboration TCP et l'assistant LLM (`libcurl`),
avec Redland pour le RDF et SPARQL.

| | |
| --- | --- |
| Fichier macOS | `AbiWord-3.1.0-macos-arm64.dmg` |
| Taille de l'image | 19 328 234 octets |
| SHA-256 de l'image | `e646795390d3ae5db66b11bab53e75cadc91eaadb9a5c420fcdf6302df535ebb` |
| Code source de l'image | `54c05b5dfe1bb911a717d23542887842bfa8e244` |

Le même condensat est joint à la release dans `AbiWord-3.1.0-macos-arm64.dmg.sha256`.

Pour le vérifier après le téléchargement :

```sh
shasum -a 256 -c AbiWord-3.1.0-macos-arm64.dmg.sha256
```

Le résultat doit être exactement le SHA-256 ci-dessus. L'installation
consiste à ouvrir l'image disque et à glisser `AbiWord.app` dans `Applications`.

## Objectifs

Ce portage a quatre buts.

1. **Livrer un AbiWord 3.1 installable sur Windows 64 bits**, y compris Windows 11, sans dépendre des anciens paquets 32 bits du projet.
2. **Ouvrir et enregistrer les documents courants** : ABW, RTF, DOC, DOCX et ODT, et produire un PDF. La lecture et l'écriture se rapprochent des documents Word et LibreOffice. L'export `.doc` produit un fichier Word 97, le format binaire lu par l'import.
3. **Garder le programme utilisable en français et en anglais**, avec les dictionnaires, les icônes et une collaboration directe entre deux AbiWord, en TCP seulement.
4. **Empêcher les régressions de format.** Chaque changement lancé sur l'intégration compile la suite native et l'installateur. La suite `core.wp.impexp.formats` vérifie les fichiers de référence ABW, RTF et DOC, puis un aller-retour de texte en ABW, RTF, DOC, DOCX et ODT.

Ce n'est pas une publication AbiSource. WordPerfect, Psion et les anciens
backends de collaboration autres que TCP ne font pas partie de
l'installateur.

## Compilation

Le fichier [README](README) d'origine décrit l'arbre des sources et le
flatpak. Les binaires de ce dépôt se construisent de cinq façons.

### Installateur Windows

C'est le chemin de [`.github/workflows/ci.yml`](.github/workflows/ci.yml)
(pipeline en 3 étapes : `cppcheck` → tests Linux, ASan/UBSan, macOS et Windows → construction et publication des livrables `.exe`, `.deb` et `.dmg`).
Une pull request et un push sur `main` le lancent. Seul un push sur `main`
remplace la release `v3.1-windows`.

La compilation croisée tourne dans un conteneur Fedora 45, avec
MinGW-w64. Elle construit d'abord wv 1.2.9, corrigé par
`packaging/windows/wv-1.2.9-bounds.patch`, puis Redland pour le RDF et
SPARQL. AbiWord est ensuite configuré ainsi :

```sh
../configure \
  --host=x86_64-w64-mingw32 \
  --prefix=/usr/x86_64-w64-mingw32/sys-root/mingw \
  --with-boost=/usr/x86_64-w64-mingw32/sys-root/mingw \
  --enable-plugins="opendocument openxml sdw collab epub llm" \
  --enable-collab-backend-tcp \
  --disable-collab-backend-service \
  --disable-collab-backend-telepathy \
  --disable-collab-backend-xmpp \
  --disable-collab-backend-sugar \
  --disable-collab-backend-sip \
  --enable-clipart \
  --with-redland
```

`packaging/windows/stage-dist.sh` rassemble `abiword.exe`,
`libabiword-3.1.dll`, les greffons, les images clipart, les dictionnaires Hunspell et
les bibliothèques MinGW. L'installateur est produit sur Ubuntu par NSIS
3.13 (`packaging/windows/abiword.nsi`). Ses pages sont en français et en
anglais. La licence des icônes Colibre (CC0) et des dessins originaux est
affichée à part de la GPL.

Le pipeline exécute d'abord l'analyse statique `cppcheck` sur le diff C/C++,
puis en parallèle la suite native Fedora, la suite sous ASan et UBSan, la
suite Cocoa macOS et les tests Win32 de l'exécutable croisé (unitaires et
conversions docx, odt, rtf, html), avant de construire l'installateur NSIS,
le paquet Debian et l'image disque macOS.

Les compilations Fedora, Ubuntu et MinGW activent notamment
`-Wformat-truncation=2`, `-Wsign-compare` et `-Wmisleading-indentation`.
Le port Cocoa, compilé par Apple Clang, active en plus
`-Wsuggest-override` et `-Wzero-as-null-pointer-constant`, et signale
les API AppKit dépréciées. Ces diagnostics doivent rester absents du
journal de compilation d'AbiWord. wv 1.2.9 est compilé à part sur macOS,
avec `-w`, pour que ses propres avertissements n'apparaissent pas.

### Paquet Linux (`.deb`)

C'est le job `package-linux` de [`.github/workflows/ci.yml`](.github/workflows/ci.yml).
Il compile AbiWord sur Ubuntu 24.04 (`--prefix=/usr` avec les greffons
`opendocument`, `openxml`, `sdw`, `collab` TCP, `epub` et `llm`, les
images clipart, plus Redland), lance
la suite `make check` sous Xvfb, assemble le paquet via
`packaging/linux/build-deb.sh` puis vérifie son installation (`apt-get install`)
et la conversion CLI en DOCX/ODT. Un push sur `main` publie le `.deb` et son
`.sha256` sur la release `v3.1-linux`.

### Suite native

Le même workflow compile AbiWord en natif, dans Fedora 45, puis lance
`make check` sous Xvfb. GTK 3.24 est requis (`gtk+-3.0 >= 3.24`,
`librsvg-2.0 >= 2.52`, `pango >= 1.44`), avec GLib, libgsf, wv, libxml2,
Cairo, Enchant et les bibliothèques d'image habituelles.

```sh
NOCONFIGURE=1 ./autogen.sh
mkdir build-tests && cd build-tests
../configure \
  --enable-plugins="opendocument openxml sdw collab epub llm" \
  --enable-collab-backend-tcp \
  --disable-collab-backend-service \
  --disable-collab-backend-telepathy \
  --disable-collab-backend-xmpp \
  --disable-collab-backend-sugar \
  --disable-collab-backend-sip \
  --enable-clipart
make -j"$(nproc)"
xvfb-run -a make check
```

`make check` exécute `src/wp/test/unix/testwrap.sh`, qui lance
`AbiWord-test`. Les greffons DOCX et ODT ne sont pas installés à ce
moment-là : la suite des formats les charge depuis `plugins/*/.libs`.
Le journal d'un échec est `src/wp/test/test-suite.log`.

### Application macOS (`.dmg`)

C'est la branche macOS (`test-macos` puis `package-macos`) de [`.github/workflows/ci.yml`](.github/workflows/ci.yml).
Sur macOS 15 arm64, Darwin sélectionne le port Cocoa. Le workflow installe
les dépendances avec Homebrew, puis compile wv 1.2.9. Deux correctifs
s'appliquent, `packaging/windows/wv-1.2.9-bounds.patch` et
`packaging/windows/wv-1.2.9-warnings.patch`. L'installation de wv passe par
`mkdir -p` et `/usr/bin/install`, parce que le `install-sh` de wv transmet
une option que le `cp` de macOS refuse.

AbiWord est ensuite configuré dans l'arbre des sources, avec les greffons
`opendocument`, `openxml`, `sdw`, `collab`, `epub` et `llm`, ainsi que
Redland (`--with-redland`) pour le RDF et SPARQL. La
collaboration est le backend TCP, les images clipart sont installées, et
l'export EPUB ouvre son dialogue d'options. L'export PDF est écrit par Core Graphics, dans un
contexte à 72 points par pouce, et non par Cairo. Avant l'image disque,
`make check` lance la même suite XP que Linux et Windows, via
`src/wp/test/cocoa/testwrap.sh` et `AP_CocoaApp`, y compris les tests
PDF. `packaging/macos/build-dmg.sh`
assemble `AbiWord.app` et `AbiWord-3.1.0-macos-arm64.dmg`. Un push sur
`main` publie cette image sur la release `v3.1-macos` dès que la
compilation et la suite ont réussi.

### Compilation GTK locale

Sur une machine où ces dépendances sont déjà installées, les mêmes
commandes produisent un `abiword` Unix. `./configure` sans liste de
greffons détecte ceux qui peuvent être construits. Pour retrouver le
périmètre de l'installateur :

```sh
../configure --enable-plugins="opendocument openxml sdw collab epub llm" \
  --enable-collab-backend-tcp \
  --disable-collab-backend-service \
  --disable-collab-backend-telepathy \
  --disable-collab-backend-xmpp \
  --disable-collab-backend-sugar \
  --disable-collab-backend-sip \
  --enable-clipart
make -j"$(nproc)"
```

Le manifeste `flatpak/com.abisource.AbiWord.json` suit le guide actuel :
runtime GNOME 51, propriété `id`, permissions Wayland et GVFS d'une
application GTK, et les sources de cet arbre. Le dépôt Flathub s'ajoute
une fois. La construction s'installe pour l'utilisateur :

```sh
flatpak remote-add --if-not-exists --user flathub https://dl.flathub.org/repo/flathub.flatpakrepo
flatpak-builder --force-clean --user --install-deps-from=flathub --repo=repo --install /tmp/abiword-flatpak flatpak/com.abisource.AbiWord.json
flatpak run com.abisource.AbiWord
```
