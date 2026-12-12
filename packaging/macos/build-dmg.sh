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
# recopie des dylibs liées les laisse dehors du bundle.
if command -v brew >/dev/null 2>&1 && [[ -d "$(brew --prefix)/lib/enchant-2" ]]; then
	ENCHANT_MODULES="$(brew --prefix)/lib/enchant-2"
	mkdir -p "$RES/enchant-root/lib/enchant-2"
	while IFS= read -r -d '' item; do
		cp -L "$item" "$RES/enchant-root/lib/enchant-2/$(basename "$item")"
	done < <(find "$ENCHANT_MODULES" -mindepth 1 -maxdepth 1 -print0)
	HUNSPELL="$(brew --prefix)/share/hunspell"
	if [[ -d "$HUNSPELL" ]]; then
		mkdir -p "$RES/enchant-root/share/hunspell"
		cp -R "$HUNSPELL"/. "$RES/enchant-root/share/hunspell/"
	fi
fi

# Embarquer les dylibs non-système (Homebrew / préfixes locaux) dans Contents/Frameworks et réécrire les chemins
python3 - "$APP" <<'PY'
import glob, os, shutil, subprocess, sys

app = sys.argv[1]
fw_dir = os.path.join(app, "Contents", "Frameworks")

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

def list_deps(binary):
    out = subprocess.check_output(["otool", "-L", binary], text=True)
    deps = []
    for line in out.splitlines()[1:]:
        dep = line.strip().split(" (", 1)[0]
        if dep and not is_system_lib(dep):
            deps.append(dep)
    return deps

queue = []
for root, _, files in os.walk(app):
    for f in files:
        p = os.path.join(root, f)
        if os.path.islink(p):
            continue
        if f == "AbiWord" or f.endswith(".dylib") or f.endswith(".so"):
            queue.append(p)

seen = set()
copied = {}

while queue:
    target = queue.pop(0)
    if target in seen or not os.path.isfile(target):
        continue
    seen.add(target)
    os.chmod(target, os.stat(target).st_mode | 0o200)
    # Homebrew libraries are already signed. Rewriting them otherwise
    # prints "will invalidate the code signature" once per dependency.
    subprocess.run(["codesign", "--remove-signature", target], check=False)

    if target.endswith(".dylib") and os.path.dirname(target) == fw_dir:
        new_id = f"@executable_path/../Frameworks/{os.path.basename(target)}"
        subprocess.run(["install_name_tool", "-id", new_id, target], check=False)

    for dep in list_deps(target):
        base = os.path.basename(dep)
        if dep.startswith("/AbiWord.app/Contents/Frameworks/"):
            new_ref = f"@executable_path/../Frameworks/{base}"
            if dep != new_ref:
                subprocess.run(["install_name_tool", "-change", dep, new_ref, target], check=False)
            continue
        src_path = resolve_rpath(dep) if dep.startswith("@rpath/") else dep
        if not src_path or not os.path.exists(src_path):
            continue
        real_dep = os.path.realpath(src_path)
        dst = os.path.join(fw_dir, base)
        if base not in copied:
            if not os.path.exists(dst):
                shutil.copy2(real_dep, dst)
                os.chmod(dst, os.stat(dst).st_mode | 0o200)
            copied[base] = dst
            queue.append(dst)
        new_ref = f"@executable_path/../Frameworks/{base}"
        if dep != new_ref:
            subprocess.run(["install_name_tool", "-change", dep, new_ref, target], check=False)
PY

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
