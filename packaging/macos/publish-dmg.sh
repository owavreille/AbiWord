#!/bin/bash
# Publie l'image disque .dmg macOS et son condensat SHA-256 sur GitHub Releases.
# Variables : DMG, GH_TOKEN, SOURCE_SHA, RELEASE_TAG, UPDATE_NOTES.
set -euo pipefail

if [[ -z "${DMG:-}" || ! -f "$DMG" ]]; then
	echo "DMG introuvable" >&2
	exit 1
fi

base=$(basename "$DMG")
digest=$(shasum -a 256 "$DMG" | awk '{print $1}')
bytes=$(stat -f%z "$DMG")
size=$(python3 -c 'import sys; print(f"{int(sys.argv[1]):,}".replace(",", " "))' "$bytes")
printf '%s  %s\n' "$digest" "$base" > "${DMG}.sha256"

macos_ver=$(sw_vers -productVersion)
notes=$(cat <<EOF
Image disque macOS (Apple Silicon / arm64) construite sur macOS ${macos_ver}.

Code source du binaire : \`${SOURCE_SHA}\`.
Image disque : \`${base}\` (${size} octets).
SHA-256 : \`${digest}\`

Installation : ouvrir le fichier \`.dmg\` et glisser \`AbiWord.app\` dans \`Applications\`.
EOF
)

if ! gh release view "$RELEASE_TAG" >/dev/null 2>&1; then
	gh release create "$RELEASE_TAG" \
		--title "AbiWord 3.1 pour macOS (Apple Silicon .dmg)" \
		--notes "$notes"
fi

gh release upload "$RELEASE_TAG" "$DMG" "${DMG}.sha256" --clobber

if [[ "${UPDATE_NOTES:-}" == "yes" ]]; then
	gh release edit "$RELEASE_TAG" --notes "$notes"
	git fetch --depth=1 origin main
	git checkout -B publish-dmg FETCH_HEAD
	DIGEST="$digest" SIZE="$size" SOURCE_SHA="${SOURCE_SHA:-}" python3 - <<'PY'
import os, re
digest = os.environ["DIGEST"]
size = os.environ["SIZE"]
sha = os.environ["SOURCE_SHA"]
readme = open("README.md", encoding="utf-8").read()
readme, a = re.subn(
    r"\| Image size \| [^|\n]*bytes \|",
    f"| Image size | {size} bytes |", readme, count=1)
readme, b = re.subn(
    r"\| Image SHA-256 \| `[^`]+` \|",
    f"| Image SHA-256 | `{digest}` |", readme, count=1)
readme, c = re.subn(
    r"\| Image source commit \| `[^`]+` \|",
    f"| Image source commit | `{sha}` |", readme, count=1)
if a != 1 or b != 1 or c != 1:
    raise SystemExit("README: disk image rows not found")
open("README.md", "w", encoding="utf-8").write(readme)
PY
	git add README.md
	if git diff --cached --quiet; then
		echo "Le README cite déjà cette image disque."
	else
		git -c user.name='github-actions[bot]' \
		    -c user.email='41898282+github-actions[bot]@users.noreply.github.com' \
		    commit -m "Mettre à jour la taille et le condensat de l'image disque publiée." \
		    -m "Le binaire vient de ${SOURCE_SHA}."
		git push origin HEAD:main
	fi
fi
