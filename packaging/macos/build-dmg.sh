#!/bin/bash
# Construit le bundle AbiWord.app autonome et l'image disque .dmg pour macOS (arm64).
# Usage : packaging/macos/build-dmg.sh <builddir> <version> <outfile.dmg>
set -euo pipefail

if [[ $# -ne 3 ]]; then
	echo "Usage : $0 <builddir> <version> <outfile.dmg>" >&2
	exit 1
fi

BUILDDIR=$(cd "$1" && pwd)
VERSION="$2"
OUTFILE="$3"

STAGE=$(mktemp -d)
DMGROOT=$(mktemp -d)
cleanup() {
	rm -rf "$STAGE" "$DMGROOT"
}
trap cleanup EXIT

# L'artefact CI est déjà le résultat de meson install. Un répertoire de
# build, lui, n'a pas encore AbiWord.app.
if [[ -n "$(find "$BUILDDIR" -maxdepth 4 -type d -name "AbiWord.app" -print -quit)" ]]; then
	cp -a "$BUILDDIR"/. "$STAGE"/
elif [[ -f "$BUILDDIR/build.ninja" ]]; then
	meson install -C "$BUILDDIR" --destdir "$STAGE"
else
	echo "AbiWord.app ou build.ninja introuvable dans $BUILDDIR" >&2
	exit 1
fi

APP=$(find "$STAGE" -maxdepth 4 -type d -name "AbiWord.app" | head -n 1)
if [[ -z "$APP" || ! -d "$APP" ]]; then
	echo "AbiWord.app introuvable dans $STAGE" >&2
	exit 1
fi

CONTENTS="$APP/Contents"
RES="$CONTENTS/Resources"
FW="$CONTENTS/Frameworks"
PLUGINS="$CONTENTS/PlugIns"
mkdir -p "$RES" "$FW" "$PLUGINS"
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
if [[ ! -f "$RES/COPYING" && -f "$ROOT/COPYING" ]]; then
	cp "$ROOT/COPYING" "$RES/COPYING"
fi
if [[ ! -f "$RES/TRADEMARK.TXT" && -f "$ROOT/TRADEMARK.TXT" ]]; then
	cp "$ROOT/TRADEMARK.TXT" "$RES/TRADEMARK.TXT"
fi

# Aplatir les .nib installés via nobase_resources_DATA afin que NSBundle les trouve dans Contents/Resources/
if [[ -d "$RES/wp/main/cocoa/MainMenu.nib" ]]; then
	rm -rf "$RES/MainMenu.nib"
	mv "$RES/wp/main/cocoa/MainMenu.nib" "$RES/MainMenu.nib"
	rm -rf "$RES/wp"
fi
if [[ -d "$RES/cocoa" ]]; then
	for nib in "$RES/cocoa"/*.nib; do
		if [[ -d "$nib" ]]; then
			base=$(basename "$nib")
			rm -rf "$RES/$base"
			mv "$nib" "$RES/$base"
		fi
	done
	rmdir "$RES/cocoa" 2>/dev/null || true
fi

# Supprimer les archives libtool .la inutiles
find "$APP" -name '*.la' -delete

# Enchant charge ses greffons par dlopen. otool ne les voit pas, donc la
# recopie des dylibs liées les laisse dehors du bundle. Un répertoire
# enchant-2 vide redirige Enchant vers le bundle et coupe AppleSpell.
if command -v brew >/dev/null 2>&1 && [[ -d "$(brew --prefix)/lib/enchant-2" ]]; then
	# Homebrew installe lib/enchant-2 comme lien vers Cellar. find ne suit
	# pas ce lien : sans pwd -P le bundle reçoit un répertoire vide.
	ENCHANT_MODULES="$(cd "$(brew --prefix)/lib/enchant-2" && pwd -P)"
	mkdir -p "$RES/enchant-root/lib/enchant-2"
	while IFS= read -r -d '' item; do
		cp -L "$item" "$RES/enchant-root/lib/enchant-2/$(basename "$item")"
	done < <(find "$ENCHANT_MODULES" -mindepth 1 -maxdepth 1 \( -name '*.so' -o -name '*.dylib' \) -print0)
	HUNSPELL="$(brew --prefix)/share/hunspell"
	if [[ -d "$HUNSPELL" ]]; then
		mkdir -p "$RES/enchant-root/share/hunspell"
		cp -R "$HUNSPELL"/. "$RES/enchant-root/share/hunspell/"
		# Copier également les fichiers de licence Hunspell associés si présents.
		for docdir in "$(brew --prefix)/share/doc/hunspell"* "$(brew --prefix)/opt/hunspell/share/doc/hunspell"*; do
			if [[ -d "$docdir" ]]; then
				mkdir -p "$RES/enchant-root/share/hunspell/licenses/$(basename "$docdir")"
				cp -R "$docdir"/. "$RES/enchant-root/share/hunspell/licenses/$(basename "$docdir")/"
			fi
		done
	fi
	if [[ -z "$(find "$RES/enchant-root/lib/enchant-2" -name '*.so' -print -quit)" ]]; then
		echo "Aucun module Enchant copié dans le bundle." >&2
		exit 1
	fi
fi

# Embarquer les dylibs non-système (Homebrew / préfixes locaux) dans Contents/Frameworks.
# install_name_tool de Xcode 16 refuse ces binaires (« link edit information does not
# fill the __LINKEDIT segment ») et laisse le chemin absolu : dyld cherche alors
# /AbiWord.app/Contents/Frameworks et le processus avorte. On réécrit les commandes
# de chargement sur place, dans la marge d'en-tête.
python3 - "$APP" <<'PY'
import glob, os, shutil, struct, subprocess, sys

app = sys.argv[1]
fw_dir = os.path.join(app, "Contents", "Frameworks")

MH_MAGIC_64 = 0xFEEDFACF
FAT_MAGIC = 0xCAFEBABE
LC_SEGMENT_64 = 0x19
DYLIB_CMDS = {0x0C, 0x0D, 0x80000018, 0x8000001F, 0x80000023, 0x20}

brew_prefix = ""
try:
    brew_prefix = subprocess.check_output(["brew", "--prefix"], text=True).strip()
except Exception:
    pass

search_dirs = [fw_dir]
if brew_prefix:
    search_dirs.append(os.path.join(brew_prefix, "lib"))
    search_dirs.extend(glob.glob(os.path.join(brew_prefix, "opt", "*", "lib")))

def resolve_rpath(dep):
    rel = dep[len("@rpath/"):]
    for d in search_dirs:
        cand = os.path.join(d, rel)
        if os.path.exists(cand):
            return cand
    return None

def is_system_lib(path):
    return (
        path.startswith("/System/")
        or path.startswith("/usr/lib/")
        or path.startswith("@executable_path/")
        or path.startswith("@loader_path/")
    )

def bundled_ref(path):
    return f"@executable_path/../Frameworks/{os.path.basename(path)}"

def list_deps(binary):
    out = subprocess.check_output(["otool", "-L", binary], text=True)
    deps = []
    for line in out.splitlines()[1:]:
        dep = line.strip().split(" (", 1)[0]
        if dep and not is_system_lib(dep):
            deps.append(dep)
    return deps

def install_id(binary):
    lines = subprocess.check_output(["otool", "-D", binary], text=True).splitlines()
    if len(lines) >= 2:
        return lines[1].strip()
    return ""

def align(n, a=8):
    return (n + a - 1) & ~(a - 1)

def slice_bases(buf):
    if struct.unpack_from(">I", buf, 0)[0] == FAT_MAGIC:
        nfat = struct.unpack_from(">I", buf, 4)[0]
        bases = []
        off = 8
        for _ in range(nfat):
            _, _, offset, _, _ = struct.unpack_from(">IIIII", buf, off)
            bases.append(offset)
            off += 20
        return bases
    if struct.unpack_from("<I", buf, 0)[0] == MH_MAGIC_64:
        return [0]
    raise SystemExit(f"Mach-O 64 bits attendu : {app}")

def header_pad(buf, base):
    if struct.unpack_from("<I", buf, base)[0] != MH_MAGIC_64:
        raise SystemExit("tranche Mach-O 64 bits attendue")
    ncmds, sizeofcmds = struct.unpack_from("<II", buf, base + 16)
    off = base + 32
    first = None
    for _ in range(ncmds):
        cmd, cmdsize = struct.unpack_from("<II", buf, off)
        if cmdsize < 8 or off + cmdsize > len(buf):
            raise SystemExit("commande Mach-O tronquée")
        if cmd == LC_SEGMENT_64:
            nsects = struct.unpack_from("<I", buf, off + 64)[0]
            if nsects and first is None:
                first = struct.unpack_from("<I", buf, off + 72 + 48)[0]
        off += cmdsize
    if first is None:
        raise SystemExit("section Mach-O introuvable")
    return first - (32 + sizeofcmds)

def rewrite_slice(buf, base, old, new):
    ncmds, sizeofcmds = struct.unpack_from("<II", buf, base + 16)
    count = 0
    off = base + 32
    for _ in range(ncmds):
        cmd, cmdsize = struct.unpack_from("<II", buf, off)
        if cmd in DYLIB_CMDS:
            name_off = struct.unpack_from("<I", buf, off + 8)[0]
            if name_off < 24 or name_off >= cmdsize:
                raise SystemExit("offset de nom de bibliothèque invalide")
            raw = bytes(buf[off + name_off:off + cmdsize]).split(b"\0", 1)[0]
            if raw == old:
                need = len(new) + 1
                capacity = cmdsize - name_off
                if need <= capacity:
                    buf[off + name_off:off + name_off + capacity] = new + b"\0" * (capacity - len(new))
                else:
                    new_cmdsize = align(name_off + need)
                    extra = new_cmdsize - cmdsize
                    pad = header_pad(buf, base)
                    if extra > pad:
                        raise SystemExit(
                            "marge d'en-tête insuffisante pour "
                            + new.decode()
                            + " (recompiler avec -Wl,-headerpad_max_install_names)"
                        )
                    end_cmds = base + 32 + sizeofcmds
                    tail = bytes(buf[off + cmdsize:end_cmds])
                    buf[off + new_cmdsize:end_cmds + extra] = tail
                    struct.pack_into("<I", buf, off + 4, new_cmdsize)
                    sizeofcmds += extra
                    struct.pack_into("<I", buf, base + 20, sizeofcmds)
                    area = new_cmdsize - name_off
                    buf[off + name_off:off + name_off + area] = new + b"\0" * (area - len(new))
                    cmdsize = new_cmdsize
                count += 1
        off += cmdsize
    return count

def apply_changes(path, changes):
    pending = [(old, new) for old, new in changes if old != new]
    if not pending:
        return
    data = bytearray(open(path, "rb").read())
    for old, new in pending:
        found = 0
        for base in slice_bases(data):
            found += rewrite_slice(data, base, old.encode(), new.encode())
        if found == 0:
            raise SystemExit(f"{path} : chemin introuvable : {old}")
    with open(path, "wb") as handle:
        handle.write(data)

queue = []
for root, _, files in os.walk(app):
    for name in files:
        path = os.path.join(root, name)
        if os.path.islink(path):
            continue
        if name == "AbiWord" or name.endswith(".dylib") or name.endswith(".so"):
            queue.append(path)

seen = set()
copied = {}

while queue:
    target = queue.pop(0)
    if target in seen or not os.path.isfile(target):
        continue
    seen.add(target)
    os.chmod(target, os.stat(target).st_mode | 0o200)
    subprocess.run(["codesign", "--remove-signature", target], check=False)

    changes = []
    seen_old = set()
    for dep in list_deps(target):
        base = os.path.basename(dep)
        new_ref = bundled_ref(dep)
        if dep.startswith("/AbiWord.app/Contents/Frameworks/"):
            if dep != new_ref and dep not in seen_old:
                changes.append((dep, new_ref))
                seen_old.add(dep)
            continue
        src_path = resolve_rpath(dep) if dep.startswith("@rpath/") else dep
        if not src_path or not os.path.exists(src_path):
            raise SystemExit(f"{target} : bibliothèque introuvable : {dep}")
        real_dep = os.path.realpath(src_path)
        dst = os.path.join(fw_dir, base)
        if base not in copied:
            if not os.path.exists(dst):
                shutil.copy2(real_dep, dst)
                os.chmod(dst, os.stat(dst).st_mode | 0o200)
            copied[base] = dst
            queue.append(dst)
        if dep != new_ref and dep not in seen_old:
            changes.append((dep, new_ref))
            seen_old.add(dep)

    if target.endswith(".dylib") and os.path.dirname(target) == fw_dir:
        new_id = bundled_ref(target)
        ident = install_id(target)
        if ident and ident != new_id and ident not in seen_old:
            changes.append((ident, new_id))

    apply_changes(target, changes)
    left = list_deps(target)
    if left:
        raise SystemExit(target + " : dépendances non embarquées : " + ", ".join(left))
PY

# Retirer les symboles locaux et de debug (en conservant les symboles exportés
# pour dlopen/plugins) avant la signature afin de réduire la taille du .dmg.
if command -v strip >/dev/null 2>&1; then
	strip -x "$APP/Contents/MacOS/AbiWord"
	while IFS= read -r bin; do
		[[ -n "$bin" ]] || continue
		strip -x "$bin"
	done < <(find "$FW" -maxdepth 1 -type f -name 'libabiword-*.dylib' | sort)
	while IFS= read -r bin; do
		[[ -n "$bin" ]] || continue
		strip -x "$bin"
	done < <(find "$PLUGINS" -type f -name '*.so' | sort)
fi

# Signature durcie. CODESIGN_IDENTITY=- reste ad hoc. Sans variable, un
# seul « Developer ID Application » dans le trousseau est utilisé ; sinon ad hoc.
if [[ -z "${CODESIGN_IDENTITY+x}" ]]; then
	identities=$(security find-identity -v -p codesigning 2>/dev/null | sed -n 's/.*"\(Developer ID Application:[^"]*\)".*/\1/p' || true)
	count=$(printf '%s\n' "$identities" | sed '/^$/d' | wc -l | tr -d ' ')
	if [[ "$count" == "1" ]]; then
		IDENTITY="$identities"
	else
		IDENTITY="-"
	fi
else
	IDENTITY="${CODESIGN_IDENTITY:--}"
fi
ENTITLEMENTS="$(cd "$(dirname "$0")" && pwd)/entitlements.plist"
# macOS /bin/bash is 3.2. With set -u, an empty array expansion
# "${timestamp_args[@]}" is an unbound variable, and a while-read loop
# does not stop the script. The signature then never reaches hdiutil.
sign_item() {
	if [[ "$IDENTITY" != "-" ]]; then
		codesign --force --sign "$IDENTITY" --options runtime --timestamp --entitlements "$ENTITLEMENTS" "$1"
	else
		codesign --force --sign "$IDENTITY" --options runtime --entitlements "$ENTITLEMENTS" "$1"
	fi
}
while IFS= read -r bin; do
	[[ -n "$bin" ]] || continue
	sign_item "$bin" || exit 1
done < <(find "$APP/Contents" -type f \( -name '*.dylib' -o -name '*.so' \) | sort)
while IFS= read -r bin; do
	[[ -n "$bin" ]] || continue
	sign_item "$bin" || exit 1
done < <(find "$APP/Contents" -type d -name '*.framework' | sort)
sign_item "$APP" || exit 1
codesign --verify --deep --strict "$APP"

cp -R "$APP" "$DMGROOT/AbiWord.app"
ln -s /Applications "$DMGROOT/Applications"

mkdir -p "$(dirname "$OUTFILE")"
rm -f "$OUTFILE"
hdiutil create \
	-volname "AbiWord ${VERSION}" \
	-srcfolder "$DMGROOT" \
	-ov \
	-format UDZO \
	-imagekey zlib-level=9 \
	"$OUTFILE"

if [[ "$IDENTITY" != "-" ]]; then
	if [[ -n "${NOTARY_KEYCHAIN_PROFILE:-}" ]]; then
		xcrun notarytool submit "$OUTFILE" --keychain-profile "$NOTARY_KEYCHAIN_PROFILE" --wait
		xcrun stapler staple "$OUTFILE"
	elif [[ -n "${APPLE_ID:-}" && -n "${APPLE_TEAM_ID:-}" && -n "${APPLE_APP_PASSWORD:-}" ]]; then
		xcrun notarytool submit "$OUTFILE" --apple-id "$APPLE_ID" --team-id "$APPLE_TEAM_ID" --password "$APPLE_APP_PASSWORD" --wait
		xcrun stapler staple "$OUTFILE"
	else
		echo "Identité de signature sans identifiants de notarisation : le dmg n'est pas notarisé."
	fi
fi

echo "DMG créé : $OUTFILE"
