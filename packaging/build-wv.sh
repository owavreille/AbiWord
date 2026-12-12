#!/bin/bash
# Script versionné de construction de wv 1.2.9 (bibliothèque statique) pour
# macOS (natif) et Windows (compilation croisée MinGW-w64).
#
# Variables d'environnement optionnelles :
#   PREFIX    Répertoire d'installation (défaut : /tmp/wv-prefix)
#   HOST      Triplet hôte pour compilation croisée (ex. x86_64-w64-mingw32)
#   BUILD     Triplet de la machine de build (ex. x86_64-pc-linux-gnu)
#   JOBS      Nombre de tâches parallèles make
set -euo pipefail

SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
REPO_ROOT=$(cd "$SCRIPT_DIR/.." && pwd)

WV_VERSION="1.2.9"
WV_URL="https://ftp.debian.org/debian/pool/main/w/wv/wv_${WV_VERSION}.orig.tar.gz"
WV_SHA256="4c730d3b325c0785450dd3a043eeb53e1518598c4f41f155558385dd2635c19d"

PREFIX="${PREFIX:-/tmp/wv-prefix}"
HOST="${HOST:-}"
BUILD="${BUILD:-}"

if [ -n "${JOBS:-}" ]; then
	NPROC="$JOBS"
elif command -v nproc >/dev/null 2>&1; then
	NPROC=$(nproc)
elif command -v sysctl >/dev/null 2>&1; then
	NPROC=$(sysctl -n hw.ncpu)
else
	NPROC=4
fi

verify_sha256() {
	local file=$1
	if command -v sha256sum >/dev/null 2>&1; then
		echo "${WV_SHA256}  ${file}" | sha256sum -c -
	else
		echo "${WV_SHA256}  ${file}" | shasum -a 256 -c -
	fi
}

WORK_DIR=$(mktemp -d)
trap 'rm -rf "$WORK_DIR"' EXIT

TARBALL="$WORK_DIR/wv-${WV_VERSION}.tar.gz"
curl -fsSL -o "$TARBALL" "$WV_URL"
verify_sha256 "$TARBALL"
tar -xzf "$TARBALL" -C "$WORK_DIR"

cd "$WORK_DIR/wv-${WV_VERSION}"
patch -p1 < "$REPO_ROOT/packaging/windows/wv-1.2.9-bounds.patch"
patch -p1 < "$REPO_ROOT/packaging/windows/wv-1.2.9-warnings.patch"

# Évite l'avertissement Autoconf sur datarootdir dans les fichiers .in.
for f in wv*.in; do
	printf '# @datarootdir@\n' > "${f}.tmp"
	cat "$f" >> "${f}.tmp"
	mv "${f}.tmp" "$f"
done

cfg_args=(
	"--prefix=$PREFIX"
	--enable-static
	--disable-shared
)
if [ -n "$BUILD" ]; then
	cfg_args+=("--build=$BUILD")
fi
if [ -n "$HOST" ]; then
	cfg_args+=("--host=$HOST")
fi

./configure "${cfg_args[@]}"
make -j"$NPROC"

mkdir -p \
	"$PREFIX/bin" \
	"$PREFIX/lib/pkgconfig" \
	"$PREFIX/include/wv" \
	"$PREFIX/share/wv/wingdingfont" \
	"$PREFIX/share/wv/patterns" \
	"$PREFIX/share/man/man1"

if [ "$(uname -s)" = "Darwin" ] && [ -z "$HOST" ]; then
	make MKDIR_P="mkdir -p" INSTALL="/usr/bin/install -c" install
else
	make install
fi
