#!/bin/bash
# Assemble dist/windows-x86_64 from a MinGW build tree.
# Usage: stage-dist.sh BUILDDIR DEST
set -euo pipefail

BUILDDIR=${1:?répertoire de compilation}
DEST=${2:?répertoire de destination}
PREFIX=${PREFIX:-/usr/x86_64-w64-mingw32/sys-root/mingw}
OBJDUMP=${OBJDUMP:-x86_64-w64-mingw32-objdump}

rm -rf "$DEST"
mkdir -p \
	"$DEST/bin" \
	"$DEST/lib/abiword-3.1/plugins" \
	"$DEST/lib/enchant-2" \
	"$DEST/share/abiword-3.1/strings" \
	"$DEST/share/abiword-3.1/templates" \
	"$DEST/share/abiword-3.1/clipart" \
	"$DEST/share/hunspell" \
	"$DEST/share/enchant-2"

copy_one() {
	local dest=$1
	shift
	local src
	for src in "$@"; do
		if [[ -f "$src" ]]; then
			cp "$src" "$dest"
			return 0
		fi
	done
	echo "fichier introuvable pour $dest" >&2
	exit 1
}

copy_one "$DEST/bin/abiword.exe" \
	"$BUILDDIR/src/abiword.exe" \
	"$BUILDDIR/src/.libs/abiword.exe"
copy_one "$DEST/bin/libabiword-3.1.dll" \
	"$BUILDDIR/src/libabiword-3.1.dll" \
	"$BUILDDIR/src/.libs/libabiword-3.1.dll"
copy_one "$DEST/lib/abiword-3.1/plugins/opendocument.dll" \
	"$BUILDDIR/plugins/opendocument.dll" \
	"$BUILDDIR/plugins/opendocument/.libs/opendocument.dll"
copy_one "$DEST/lib/abiword-3.1/plugins/openxml.dll" \
	"$BUILDDIR/plugins/openxml.dll" \
	"$BUILDDIR/plugins/openxml/.libs/openxml.dll"
copy_one "$DEST/lib/abiword-3.1/plugins/sdw.dll" \
	"$BUILDDIR/plugins/sdw.dll" \
	"$BUILDDIR/plugins/sdw/.libs/sdw.dll"
copy_one "$DEST/lib/abiword-3.1/plugins/collab.dll" \
	"$BUILDDIR/plugins/collab.dll" \
	"$BUILDDIR/plugins/collab/.libs/collab.dll"
copy_one "$DEST/lib/abiword-3.1/plugins/llm.dll" \
	"$BUILDDIR/plugins/llm.dll" \
	"$BUILDDIR/plugins/llm/.libs/llm.dll"
copy_one "$DEST/lib/abiword-3.1/plugins/epub.dll" \
	"$BUILDDIR/plugins/epub.dll" \
	"$BUILDDIR/plugins/epub/.libs/epub.dll"
if [[ -d "$PREFIX/etc/fonts" ]]; then
	mkdir -p "$DEST/etc/fonts"
	cp -a "$PREFIX/etc/fonts/." "$DEST/etc/fonts/"
fi
if [[ -d "$PREFIX/etc/pango" ]]; then
	mkdir -p "$DEST/etc/pango"
	cp -a "$PREFIX/etc/pango/." "$DEST/etc/pango/"
fi
cp "$BUILDDIR"/po/*.strings "$DEST/share/abiword-3.1/strings/"
ROOT=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
cp "$ROOT/src/wp/ap/win/ToolbarIcons/LICENSE.icons.txt" "$DEST/share/abiword-3.1/"
cp "$ROOT/TRADEMARK.TXT" "$DEST/TRADEMARK.TXT"
cp "$ROOT"/user/wp/system.profile* "$DEST/share/abiword-3.1/"
cp "$ROOT"/user/wp/templates/normal.awt* "$DEST/share/abiword-3.1/templates/"
cp "$ROOT"/user/wp/clipart/*.png "$DEST/share/abiword-3.1/clipart/"

cp "$PREFIX/lib/enchant-2/enchant_hunspell.dll" "$DEST/lib/enchant-2/"
ordering=$(find "$PREFIX/share" -name enchant.ordering -print -quit)
if [[ -z "$ordering" ]]; then
	echo "enchant.ordering introuvable sous $PREFIX/share" >&2
	exit 1
fi
cp "$ordering" "$DEST/share/enchant-2/enchant.ordering"

shopt -s nullglob
dicts=(/usr/share/hunspell/*.dic)
if ((${#dicts[@]} == 0)); then
	echo "Aucun dictionnaire hunspell dans /usr/share/hunspell" >&2
	exit 1
fi
for f in /usr/share/hunspell/*.dic /usr/share/hunspell/*.aff; do
	if [[ -L "$f" ]]; then
		continue
	fi
	cp "$f" "$DEST/share/hunspell/"
done
mkdir -p "$DEST/share/hunspell/licenses"
for licdir in /usr/share/licenses/hunspell-* /usr/share/doc/hunspell-*; do
	if [[ -d "$licdir" ]]; then
		base=$(basename "$licdir")
		mkdir -p "$DEST/share/hunspell/licenses/$base"
		cp -a "$licdir"/. "$DEST/share/hunspell/licenses/$base/"
	fi
done

mapfile -t search_dirs < <(
	printf '%s\n' "$PREFIX/bin" "$PREFIX/lib"
	find /usr/lib/gcc/x86_64-w64-mingw32 /usr/x86_64-w64-mingw32 -type d -name bin -o -type d -name 'lib*' 2>/dev/null \
		| sort -u
)

is_system() {
	local name=${1,,}
	case "$name" in
	kernel32.dll|user32.dll|gdi32.dll|gdiplus.dll|advapi32.dll|shell32.dll| \
	ole32.dll|oleaut32.dll|comctl32.dll|comdlg32.dll|ws2_32.dll|wsock32.dll| \
	shlwapi.dll|msvcrt.dll|ntdll.dll|imm32.dll|usp10.dll|winmm.dll| \
	winspool.drv|msimg32.dll|uxtheme.dll|dwmapi.dll|setupapi.dll|version.dll| \
	iphlpapi.dll|crypt32.dll|bcrypt.dll|secur32.dll|rpcrt4.dll|oleacc.dll| \
	psapi.dll|dbghelp.dll|mpr.dll|netapi32.dll|userenv.dll|wldap32.dll| \
	normaliz.dll|dnsapi.dll|mswsock.dll|nsi.dll|powrprof.dll|cfgmgr32.dll| \
	wintrust.dll|imagehlp.dll|opengl32.dll|glu32.dll|combase.dll|shcore.dll| \
	propsys.dll|dwrite.dll|d2d1.dll|windowscodecs.dll|dxgi.dll|d3d11.dll| \
	d3d9.dll|wininet.dll|winhttp.dll|ncrypt.dll|cryptbase.dll| \
	api-ms-*.dll|ext-ms-*.dll)
		return 0
		;;
	esac
	return 1
}

find_dll() {
	local name=$1 dir
	for dir in "${search_dirs[@]}"; do
		if [[ -f "$dir/$name" ]]; then
			printf '%s\n' "$dir/$name"
			return 0
		fi
	done
	return 1
}

declare -A seen
copy_tree() {
	local bin=$1 dep found key
	[[ -f "$bin" ]] || return 0
	while read -r dep; do
		[[ -n "$dep" ]] || continue
		key=${dep,,}
		if [[ -n ${seen[$key]+x} ]]; then
			continue
		fi
		seen[$key]=1
		if is_system "$key"; then
			continue
		fi
		if [[ -f "$DEST/bin/$dep" ]]; then
			copy_tree "$DEST/bin/$dep"
			continue
		fi
		if ! found=$(find_dll "$dep"); then
			echo "Bibliothèque introuvable : $dep (demandée par $bin)" >&2
			exit 1
		fi
		cp "$found" "$DEST/bin/$dep"
		copy_tree "$DEST/bin/$dep"
	done < <("$OBJDUMP" -p "$bin" | awk '/DLL Name:/{print $3}')
}

copy_tree "$DEST/bin/abiword.exe"
copy_tree "$DEST/bin/libabiword-3.1.dll"
copy_tree "$DEST/lib/abiword-3.1/plugins/opendocument.dll"
copy_tree "$DEST/lib/abiword-3.1/plugins/openxml.dll"
copy_tree "$DEST/lib/abiword-3.1/plugins/sdw.dll"
copy_tree "$DEST/lib/abiword-3.1/plugins/collab.dll"
copy_tree "$DEST/lib/abiword-3.1/plugins/llm.dll"
copy_tree "$DEST/lib/abiword-3.1/plugins/epub.dll"
copy_tree "$DEST/lib/enchant-2/enchant_hunspell.dll"

STRIP=${STRIP:-x86_64-w64-mingw32-strip}
if command -v "$STRIP" >/dev/null 2>&1; then
	find "$DEST" -type f \( -name '*.dll' -o -name '*.exe' \) -print0 \
		| xargs -0 -r "$STRIP" --strip-unneeded
else
	echo "strip introuvable ($STRIP) : les symboles de debug restent" >&2
fi

echo "Arbre prêt : $DEST"
find "$DEST/bin" -maxdepth 1 -type f | sort
