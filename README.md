# AbiWord 3.1 for Windows, Linux, and macOS

This repository is an **unofficial port** of AbiWord 3.1 for 64-bit Windows
(including Windows 11), Linux, and macOS. It is not a release of AbiSource,
GNOME, or the historical AbiWord project. The program remains licensed under
GPL-2.0-or-later. The AbiWord name belongs to the original project at
[abisource.com](https://www.abisource.com/).

Windows installer: [AbiWord 3.1 for Windows](https://github.com/owavreille/AbiWord/releases/tag/v3.1-windows)

Linux package (`.deb` amd64): [AbiWord 3.1 for Linux](https://github.com/owavreille/AbiWord/releases/tag/v3.1-linux)

macOS disk image (`.dmg` arm64): [AbiWord 3.1 for macOS](https://github.com/owavreille/AbiWord/releases/tag/v3.1-macos)

## Executable Signing

Authenticode signing for the Windows executable and installer is applied by
the `package-windows` job when two repository Actions secrets are configured.
Without them, the build still succeeds and the `Signature` row in the current
release table remains "unsigned".

To sign the binaries on the next push to `main`:

1. Export the code-signing certificate in PKCS#12 (`.pfx`) format, protected
   by a password. Keep both the file and the password outside the repository.
2. Encode the PKCS#12 file in base64 (line breaks are accepted):

   ```sh
   base64 < certificate.pfx
   ```

3. Open the repository on GitHub, then go to **Settings**, **Secrets and variables**,
   **Actions**, **New repository secret**. Create these two repository secrets:

   | Name | Value |
   | --- | --- |
   | `WINDOWS_CERT_BASE64` | the base64-encoded PKCS#12 certificate |
   | `WINDOWS_CERT_PASSWORD` | the PKCS#12 password |

4. Push to `main`, or re-run the
   [CI / Builds multiplateformes](.github/workflows/ci.yml) workflow. The job
   signs on pushes and releases. On pull requests, it leaves binaries unsigned.

`packaging/windows/sign-windows.sh` decodes the certificate into a temporary
file, signs `abiword.exe` and the DLLs in the distribution folder, and then
signs the NSIS installer. The signature uses timestamped Authenticode SHA-256
and is verified afterwards. When accepted, the publish script updates the
`Signature` row to "Authenticode SHA-256, timestamped".

## Current Release

This series is **3.1**. `meson.build` sets the version to 3.1.0. The package
and shared library carry the series name, `abiword-3.1` and `libabiword-3.1`.
The Windows manifest declares `3.1.0.0`, 64-bit, with execution level `asInvoker`.

The last upstream AbiWord release recorded in this tree is **3.0.8**.
This unofficial port continues the **3.1** series (`meson.build` version
3.1.0) and builds the Windows x64 installer, the Debian package, and the
Cocoa application for macOS arm64.

The currently published Windows installer is built on GitHub Actions from `main`
(the latest size, SHA-256 digest, signature status, and source commit are
published automatically in the GitHub Release notes and `.sha256` asset; this
table records a snapshot). Authenticode signing runs automatically in CI when
the `WINDOWS_CERT_BASE64` repository secret is configured; otherwise the
published installer is unsigned.

| | |
| --- | --- |
| File | `AbiWord-3.1-windows-x64-setup.exe` |
| Size | 32 131 610 bytes |
| SHA-256 | `fde5f8e0318c1015a3c7fcb14e41977924a6e2e329056787ae20b9ac6382cfbd` |
| Signature | unsigned |
| Source commit | `cc2304dc858460d694a50c86c05108e77b0d87bc` |

The same digest is attached to the release in `AbiWord-3.1-windows-x64-setup.exe.sha256`.

To verify it after downloading:

```text
certutil -hashfile AbiWord-3.1-windows-x64-setup.exe SHA256
```

The output must match the SHA-256 hash above.

This binary bundles the application, Cairo PDF export, the OpenDocument,
OpenXML, StarOffice (`.sdw`), EPUB, TCP collaboration, and LLM assistant
(`libcurl`) plugins, clipart images, Enchant/Hunspell spell checking, and
embedded dictionaries. Saving as `.doc` writes a Word 97 document (OLE streams
`WordDocument` and `1Table`). Importing `.doc` reads Word 97–2003 files through
the in-tree wv 1.2.9 library, including Word 2000+ SPRMs, comments, and
compound files whose version 3 directory sizes still carry an uninitialized
high DWORD. The API floor remains Windows 2000: the program does not require
Windows 11-only APIs. The installer requests administrator privileges because
it copies files into `Program Files`.

The Windows installer is built from this repository by the public
[CI / Builds multiplateformes](.github/workflows/ci.yml) workflow on
GitHub-hosted runners. Third-party libraries ship inside the installer with
their own project signatures when available. `abiword.exe` carries product
name AbiWord and version 3.1.0.

The LLM assistant and TCP collaboration only open network connections when
explicitly invoked by the user. Collaboration TCP is unencrypted and stays
on the loopback interface (`127.0.0.1` / `::1`).

### Linux Package (`.deb`)

A 64-bit Debian/Ubuntu package (`abiword_3.1.0-1_amd64.deb`) and its digest
`abiword_3.1.0-1_amd64.deb.sha256` are published on the
[v3.1-linux](https://github.com/owavreille/AbiWord/releases/tag/v3.1-linux)
release (and attached to GitHub Releases). A push to `main` automatically
rebuilds and updates this package.

It is compiled on Ubuntu 24.04 LTS (`amd64`) with the same feature set as the
Windows build: GTK 4 interface, PDF export, OpenDocument, OpenXML, StarOffice
(`.sdw`), EPUB, TCP collaboration, LLM assistant (`libcurl`), Redland, and
Enchant/Hunspell spell checking.

Checksum verification and installation:

```sh
sha256sum -c abiword_3.1.0-1_amd64.deb.sha256
sudo apt install ./abiword_3.1.0-1_amd64.deb
```

### macOS Disk Image (`.dmg`)

An Apple Silicon disk image (`AbiWord-3.1.0-macos-arm64.dmg`) and its digest
`AbiWord-3.1.0-macos-arm64.dmg.sha256` are published on the
[v3.1-macos](https://github.com/owavreille/AbiWord/releases/tag/v3.1-macos)
release. A push to `main` rebuilds this image and automatically updates the
GitHub Release notes and `.sha256` digest (the table below records a snapshot).

It is compiled on macOS arm64 with a default macOS 13.0 deployment target
(configurable via `-Dmacos_min_version=...`). The
interface is native Cocoa. PDF export is rendered via Core Graphics at 72 DPI.
Bundled plugins include OpenDocument, OpenXML, StarOffice (`.sdw`), EPUB, TCP
collaboration, and the LLM assistant (`libcurl`), along with Redland for RDF
and SPARQL.

| | |
| --- | --- |
| macOS file | `AbiWord-3.1.0-macos-arm64.dmg` |
| Image size | 16 545 506 bytes |
| Image SHA-256 | `a94cd1921226bf72bacd226df672c355e1ea4973bf90e0a8153be2b17613e8e4` |
| Image source commit | `c74d2965cb6360514af7b66a62dc5812e342052d` |

The same digest is attached to the release in `AbiWord-3.1.0-macos-arm64.dmg.sha256`.

To verify it after downloading:

```sh
shasum -a 256 -c AbiWord-3.1.0-macos-arm64.dmg.sha256
```

The output must match the SHA-256 hash above. To install, open the disk image
and drag `AbiWord.app` into `Applications`.

## Goals

This port has four goals:

1. **Deliver an installable AbiWord 3.1 for 64-bit Windows**, including Windows 11, without relying on the project's legacy 32-bit packages.
2. **Open and save common document formats**: ABW, RTF, DOC, DOCX, and ODT, and export PDF. Reading and writing aim to stay close to Microsoft Word and LibreOffice. Native ABW files use dialect 1.1 (UTF-8, namespaces, `fileformat="1.1"`), and the importer still reads 1.0. `.doc` export writes Word 97 (`WordDocument` and `1Table`, plus `Data` when the document contains images). `.doc` import reads Word 97–2003. DOCX follows ECMA-376 Transitional and accepts Strict names. ODT follows OpenDocument 1.2/1.3 for the structures AbiWord can store: one page size, raster or replacement images instead of a Draw engine, and OLE previews instead of editable objects. Encrypted ODT files can be opened with a password; saving does not write an encrypted package because the application has no ODT password prompt on export.
3. **Keep the application usable in both French and English**, with dictionaries, icons, and direct TCP-only collaboration between two AbiWord instances on the same machine.
4. **Prevent format regressions.** Every CI run compiles the native test suite and the installer. The `core.wp.impexp.formats` suite checks reference ABW, RTF, DOC, and ODT files, plus text round-trips across ABW, RTF, DOC, DOCX, and ODT.

This is an unofficial port, not an official AbiSource or GNOME release.
WordPerfect, Psion, and legacy non-TCP collaboration backends are not included
in the installer.

## Building

The original [README](README) describes the source tree and Flatpak setup.
AbiWord and its bundled wv 1.2.9 library (`third_party/wv`, with bounds and
compiler-warning fixes applied directly) build with Meson. Redland, built
separately for Windows, keeps its `configure` script.

### Windows Installer

This follows [`.github/workflows/ci.yml`](.github/workflows/ci.yml)
(a 3-stage pipeline: `cppcheck` -> Linux, ASan/UBSan, macOS, and Windows tests -> building and publishing `.exe`, `.deb`, and `.dmg` deliverables).
Pull requests and pushes to `main` trigger the pipeline. Only pushes to `main`
replace the `v3.1-windows` release.

Cross-compilation runs in a Fedora 45 container using MinGW-w64. It first
builds Redland for RDF and SPARQL. AbiWord (including the in-tree `third_party/wv`)
is then configured as follows:

```sh
meson setup build \
  --cross-file meson/cross-mingw64.ini \
  --prefix=/usr/x86_64-w64-mingw32/sys-root/mingw \
  --buildtype=debugoptimized \
  -Dredland=enabled -Dspell=enabled -Dtests=true
meson compile -C build
```

`packaging/windows/stage-dist.sh` collects `abiword.exe`, `libabiword-3.1.dll`,
the plugins, clipart images, Hunspell dictionaries, and MinGW runtime
libraries. The installer is built on Ubuntu with NSIS 3.13
(`packaging/windows/abiword.nsi`). Its wizard pages are available in French
and English. The license for the Colibre icons (CC0) and original artwork is
displayed separately from the GPL.

The pipeline first runs `cppcheck` static analysis on the C/C++ diff, then
runs in parallel the native Fedora test suite, the ASan/UBSan suite, the macOS
Cocoa suite, and the Win32 tests on the cross-compiled executable (unit tests
and DOCX, ODT, RTF, and HTML conversions), before building the NSIS installer,
the Debian package, and the macOS disk image.

The Fedora, Ubuntu, and MinGW builds enable `-Wformat-truncation=2`,
`-Wsign-compare`, and `-Wmisleading-indentation`. The Cocoa port, compiled
with Apple Clang, additionally enables `-Wsuggest-override` and
`-Wzero-as-null-pointer-constant`, and reports deprecated AppKit APIs. These
diagnostics are kept clean in the AbiWord build log. The vendored `third_party/wv`
static library is compiled with `-w` so its own legacy warnings do not clutter
the output.

### Linux Package (`.deb`)

This is handled by the `package-linux` job in [`.github/workflows/ci.yml`](.github/workflows/ci.yml).
It compiles AbiWord on Ubuntu 24.04 (`--prefix=/usr` with the `opendocument`,
`openxml`, `sdw`, `collab` TCP, `epub`, and `llm` plugins, clipart images, and
Redland), runs `meson test` under Xvfb, packages the `.deb` via
`packaging/linux/build-deb.sh`, and verifies installation (`apt-get install`)
as well as CLI conversion to DOCX/ODT. A push to `main` publishes the `.deb`
and its `.sha256` to the `v3.1-linux` release.

### Native Suite

The same workflow builds AbiWord natively in Fedora 45 and runs `meson test`
under Xvfb. GTK 4 (`gtk4 >= 4.14`),
`librsvg-2.0 >= 2.52`, and `pango >= 1.44` are required, together with GLib,
libgsf, libxml2, Cairo, Enchant, and the standard image libraries (wv 1.2.9 is
built directly from `third_party/wv`).

```sh
meson setup build --prefix=/usr --buildtype=debugoptimized \
  -Dredland=enabled -Dspell=enabled -Dtests=true
meson compile -C build
xvfb-run -a meson test -C build --print-errorlogs
```

`meson test` runs `AbiWord-test`. The DOCX and ODT plugins are not installed
yet at this stage: the format test suite loads them directly from
`build/plugins`. Failure logs are printed via `--print-errorlogs`.

### macOS Application (`.dmg`)

This is handled by the macOS branch (`test-macos`, then `package-macos`) of
[`.github/workflows/ci.yml`](.github/workflows/ci.yml). On macOS 26 arm64,
Darwin selects the Cocoa port. The workflow installs dependencies via
Homebrew; wv 1.2.9 is built directly in-tree from `third_party/wv` by Meson.

AbiWord is then configured with Meson (prefix `/`) with the `opendocument`,
`openxml`, `sdw`, `collab`, `epub`, and `llm` plugins, plus Redland for RDF
and SPARQL. Collaboration uses the TCP backend, clipart images are installed,
and EPUB export opens its options dialog. PDF export is written via Core
Graphics in a 72 DPI context rather than Cairo. Before building the disk
image, `meson test` runs the same cross-platform test suite as Linux and
Windows via `AP_CocoaApp`, including PDF tests. `meson install` produces
`AbiWord.app`. `packaging/macos/build-dmg.sh` packages `AbiWord.app` into
`AbiWord-3.1.0-macos-arm64.dmg`. A push to `main` publishes this image to the
`v3.1-macos` release once the build and test suite succeed.

### Local GTK Build

On a machine where those dependencies are already installed, the same commands
produce a Unix `abiword` binary. To match the installer feature set:

```sh
meson setup build --prefix=/usr --buildtype=debugoptimized \
  -Dredland=auto -Dspell=auto -Dtests=true -Dclipart=true
meson compile -C build
```

The `flatpak/com.abisource.AbiWord.json` manifest follows current guidelines:
GNOME 51 runtime, `id` property, Wayland and GVFS permissions for a GTK
application, and sources from this tree. Add Flathub once, then build and
install for the current user:

```sh
flatpak remote-add --if-not-exists --user flathub https://dl.flathub.org/repo/flathub.flatpakrepo
flatpak-builder --force-clean --user --install-deps-from=flathub --repo=repo --install /tmp/abiword-flatpak flatpak/com.abisource.AbiWord.json
flatpak run com.abisource.AbiWord
```
