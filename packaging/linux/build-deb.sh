#!/bin/bash
# Construit un paquet Debian/Ubuntu (.deb) amd64 à partir d'un répertoire de build AbiWord.
# Usage : packaging/linux/build-deb.sh <builddir> <version> <outfile.deb>
set -euo pipefail

if [[ $# -ne 3 ]]; then
	echo "Usage : $0 <builddir> <version> <outfile.deb>" >&2
	exit 1
fi

BUILDDIR=$(realpath "$1")
VERSION="$2"
OUTFILE="$3"
ARCH=$(dpkg --print-architecture)

STAGE=$(mktemp -d)
SHLIB_WORK=$(mktemp -d)
cleanup() {
	rm -rf "$STAGE" "$SHLIB_WORK"
}
trap cleanup EXIT

# Installer AbiWord (binaire, libabiword, plugins, traductions, icônes, .desktop)
if [[ ! -f "$BUILDDIR/build.ninja" ]]; then
	echo "répertoire Meson attendu : $BUILDDIR" >&2
	exit 1
fi
meson install -C "$BUILDDIR" --destdir "$STAGE"
ROOT=$(realpath "$(dirname "$0")/../..")
mkdir -p "$STAGE/usr/share/doc/abiword-3.1"
if [[ ! -f "$STAGE/usr/share/doc/abiword-3.1/COPYING" ]]; then
	cp "$ROOT/COPYING" "$STAGE/usr/share/doc/abiword-3.1/COPYING"
fi
if [[ -f "$ROOT/TRADEMARK.TXT" && ! -f "$STAGE/usr/share/doc/abiword-3.1/TRADEMARK.TXT" ]]; then
	cp "$ROOT/TRADEMARK.TXT" "$STAGE/usr/share/doc/abiword-3.1/TRADEMARK.TXT"
fi

# Retirer les archives libtool .la et les bibliothèques de test internes
find "$STAGE" -name '*.la' -delete
find "$STAGE" -name 'libabiword-*-test*' -delete

# Alléger les binaires et bibliothèques partagées
find "$STAGE/usr" -type f \( -perm -0111 -o -name '*.so*' \) | while read -r bin; do
	if file -b "$bin" | grep -q 'ELF '; then
		strip --strip-unneeded "$bin" || true
	fi
done

# Calculer automatiquement les dépendances partagées via dpkg-shlibdeps
mkdir -p "$SHLIB_WORK/debian"
cat > "$SHLIB_WORK/debian/control" <<EOF
Source: abiword
Section: editors
Priority: optional
Maintainer: AbiWord Contributors <abiword@users.noreply.github.com>

Package: abiword
Architecture: ${ARCH}
Description: Traitement de texte AbiWord
EOF

mapfile -t elf_files < <(
	find "$STAGE/usr" -type f \( -perm -0111 -o -name '*.so*' \) \
		-exec sh -c 'file -b "$1" | grep -q "ELF "' _ {} \; -print
)

# Exclure libabiword elle-même de la recherche externe et pointer vers STAGE/usr/lib
LIB_DIR="$STAGE/usr/lib"
if [[ -d "$STAGE/usr/lib/x86_64-linux-gnu" ]]; then
	LIB_DIR="$STAGE/usr/lib/x86_64-linux-gnu"
fi

DEPENDS=""
if [[ ${#elf_files[@]} -gt 0 ]]; then
	(
		cd "$SHLIB_WORK"
		dpkg-shlibdeps -O \
			-l"$LIB_DIR" \
			--ignore-missing-info \
			"${elf_files[@]}" > substvars
	)
	DEPENDS=$(sed -n 's/^shlibs:Depends=//p' "$SHLIB_WORK/substvars")
fi

INSTALLED_SIZE=$(du -sk "$STAGE/usr" | awk '{print $1}')

mkdir -p "$STAGE/DEBIAN"
cat > "$STAGE/DEBIAN/control" <<EOF
Package: abiword
Version: ${VERSION}-1
Architecture: ${ARCH}
Section: editors
Priority: optional
Maintainer: AbiWord Contributors <abiword@users.noreply.github.com>
Homepage: https://github.com/owavreille/AbiWord
Installed-Size: ${INSTALLED_SIZE}
Depends: ${DEPENDS}
Recommends: hunspell-fr | hunspell-en-us | hunspell-dictionary
Description: Traitement de texte léger AbiWord 3.1 (GTK4, port non officiel)
 AbiWord est un traitement de texte complet prenant en charge les formats
 ABW, DOC, DOCX, ODT, RTF, HTML et SDW, avec correction orthographique
 Enchant/Hunspell, collaboration TCP et assistant LLM intégré.
 Ce paquet est un port non officiel d'AbiWord 3.1.
EOF

cat > "$STAGE/DEBIAN/postinst" <<'EOF'
#!/bin/sh
set -e
if [ "$1" = "configure" ]; then
	if command -v ldconfig >/dev/null 2>&1; then
		ldconfig || true
	fi
	if command -v update-desktop-database >/dev/null 2>&1; then
		update-desktop-database -q /usr/share/applications || true
	fi
	if command -v gtk-update-icon-cache >/dev/null 2>&1; then
		gtk-update-icon-cache -q -t -f /usr/share/icons/hicolor || true
	fi
fi
EOF

cat > "$STAGE/DEBIAN/postrm" <<'EOF'
#!/bin/sh
set -e
if command -v ldconfig >/dev/null 2>&1; then
	ldconfig || true
fi
if command -v update-desktop-database >/dev/null 2>&1; then
	update-desktop-database -q /usr/share/applications || true
fi
if command -v gtk-update-icon-cache >/dev/null 2>&1; then
	gtk-update-icon-cache -q -t -f /usr/share/icons/hicolor || true
fi
EOF

chmod 0755 "$STAGE/DEBIAN/postinst" "$STAGE/DEBIAN/postrm"

mkdir -p "$(dirname "$OUTFILE")"
dpkg-deb --root-owner-group --build "$STAGE" "$OUTFILE"
dpkg-deb --info "$OUTFILE"
