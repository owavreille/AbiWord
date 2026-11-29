#!/bin/bash
# Publie l'installateur de la release et met à jour le README.
# Variables : SETUP, GH_TOKEN, SOURCE_SHA, INSTALLER_SIGNED, RELEASE_TAG, UPDATE_NOTES.
set -euo pipefail

if [[ -z "${SETUP:-}" || ! -f "$SETUP" ]]; then
	echo "SETUP introuvable" >&2
	exit 1
fi

py=python3
if ! command -v python3 >/dev/null 2>&1; then
	py=python
fi

base=$(basename "$SETUP")
meta=$("$py" -c 'import hashlib, pathlib, sys
path = pathlib.Path(sys.argv[1])
data = path.read_bytes()
sys.stdout.write(hashlib.sha256(data).hexdigest() + " " + str(len(data)))' "$SETUP")
digest=${meta%% *}
bytes=${meta##* }
{
	cd "$(dirname "$SETUP")"
	printf '%s  %s\n' "$digest" "$base"
} > "${SETUP}.sha256"
gh release upload "$RELEASE_TAG" "$SETUP" "${SETUP}.sha256" --clobber
if [[ "${UPDATE_NOTES:-}" != "yes" ]]; then
	exit 0
fi
size=$("$py" -c 'import sys; print(f"{int(sys.argv[1]):,}".replace(",", " "))' "$bytes")
gh release view "$RELEASE_TAG" --json body --jq .body > /tmp/release-notes.md
DIGEST="$digest" SIZE="$size" NAME="$base" SOURCE_SHA="$SOURCE_SHA" INSTALLER_SIGNED="${INSTALLER_SIGNED:-no}" "$py" - <<'PY'
import os, re
digest = os.environ["DIGEST"]
size = os.environ["SIZE"]
name = os.environ["NAME"]
sha = os.environ["SOURCE_SHA"]
signed = os.environ.get("INSTALLER_SIGNED") == "yes"
notes = open("/tmp/release-notes.md", encoding="utf-8").read()
notes, n_src = re.subn(
    r"(?m)^Code source de l'installateur : `[^`]+`\.$",
    f"Code source de l'installateur : `{sha}`.",
    notes, count=1)
notes, n_file = re.subn(
    r"(?m)^Installateur : `[^`]+` \([^)]+ octets\)\.$",
    f"Installateur : `{name}` ({size} octets).",
    notes, count=1)
notes, n_hash = re.subn(
    r"(?m)^SHA-256 : `[0-9a-fA-F]+`$",
    f"SHA-256 : `{digest}`",
    notes, count=1)
if signed:
    notes = notes.replace(
        "L'installateur n'est pas signé.",
        "L'installateur est signé (Authenticode SHA-256, horodaté).")
policy = (
    "Code signing policy : Free code signing provided by SignPath.io, "
    "certificate by SignPath Foundation."
)
if "Code signing policy" not in notes:
    notes = notes.rstrip() + "\n\n" + policy + "\n"
if n_src != 1 or n_file != 1 or n_hash != 1:
    raise SystemExit("notes de release : lignes de l'installateur introuvables")
open("/tmp/release-notes.md", "w", encoding="utf-8").write(notes)
PY
gh release edit "$RELEASE_TAG" --notes-file /tmp/release-notes.md
git fetch --depth=1 origin main
git checkout -B publish-installer FETCH_HEAD
DIGEST="$digest" SIZE="$size" SOURCE_SHA="$SOURCE_SHA" INSTALLER_SIGNED="${INSTALLER_SIGNED:-no}" "$py" - <<'PY'
import os, re
digest = os.environ["DIGEST"]
size = os.environ["SIZE"]
sha = os.environ["SOURCE_SHA"]
readme = open("README.md", encoding="utf-8").read()
readme, a = re.subn(
    r"\| Taille \| [^|\n]*octets \|",
    f"| Taille | {size} octets |", readme, count=1)
readme, b = re.subn(
    r"\| SHA-256 \| `[^`]+` \|",
    f"| SHA-256 | `{digest}` |", readme, count=1)
readme, c = re.subn(
    r"\| Code source de ce binaire \| `[^`]+` \|",
    f"| Code source de ce binaire | `{sha}` |", readme, count=1)
signed = os.environ.get("INSTALLER_SIGNED") == "yes"
signature = "Authenticode SHA-256, horodatée" if signed else "non signée"
readme, d = re.subn(
    r"\| Signature \| [^|\n]* \|",
    f"| Signature | {signature} |", readme, count=1)
if a != 1 or b != 1 or c != 1 or d != 1:
    raise SystemExit("README : lignes de l'installateur introuvables")
open("README.md", "w", encoding="utf-8").write(readme)
PY
git add README.md
if git diff --cached --quiet; then
	echo "Le README cite déjà cet installateur."
	exit 0
fi
git -c user.name='github-actions[bot]' \
    -c user.email='41898282+github-actions[bot]@users.noreply.github.com' \
    commit -m "Mettre à jour la taille et le condensat de l'installateur publié." \
    -m "Le binaire vient de ${SOURCE_SHA}."
git push origin HEAD:main
