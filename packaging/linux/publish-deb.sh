#!/bin/bash
# Publie le paquet .deb Linux et son condensat SHA-256 sur GitHub Releases.
# Variables : DEB, GH_TOKEN, SOURCE_SHA, RELEASE_TAG, UPDATE_NOTES.
set -euo pipefail

if [[ -z "${DEB:-}" || ! -f "$DEB" ]]; then
	echo "DEB introuvable" >&2
	exit 1
fi

base=$(basename "$DEB")
digest=$(sha256sum "$DEB" | awk '{print $1}')
bytes=$(stat -c%s "$DEB")
size=$(python3 -c 'import sys; print(f"{int(sys.argv[1]):,}".replace(",", " "))' "$bytes")
printf '%s  %s\n' "$digest" "$base" > "${DEB}.sha256"

# Créer la release Linux dédiée si elle n'existe pas encore
if ! gh release view "$RELEASE_TAG" >/dev/null 2>&1; then
	gh release create "$RELEASE_TAG" \
		--title "AbiWord 3.1 pour Linux (.deb)" \
		--notes "$(cat <<EOF
Paquet Debian/Ubuntu (x86_64 / amd64) construit sur Ubuntu 24.04 LTS.

Code source du paquet : \`${SOURCE_SHA}\`.
Paquet : \`${base}\` (${size} octets).
SHA-256 : \`${digest}\`

Installation :
\`\`\`bash
sudo apt install ./${base}
\`\`\`
EOF
)"
fi

gh release upload "$RELEASE_TAG" "$DEB" "${DEB}.sha256" --clobber

if [[ "${UPDATE_NOTES:-}" != "yes" ]]; then
	exit 0
fi

# Mettre à jour les notes de la release dédiée Linux (v3.1-linux)
gh release edit "$RELEASE_TAG" --notes "$(cat <<EOF
Paquet Debian/Ubuntu (x86_64 / amd64) construit sur Ubuntu 24.04 LTS.

Code source du paquet : \`${SOURCE_SHA}\`.
Paquet : \`${base}\` (${size} octets).
SHA-256 : \`${digest}\`

Installation :
\`\`\`bash
sudo apt install ./${base}
\`\`\`
EOF
)"
