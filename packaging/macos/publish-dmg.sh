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
fi
