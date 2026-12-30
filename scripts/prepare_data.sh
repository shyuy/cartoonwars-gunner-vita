#!/usr/bin/env bash
# Creates the ux0:data/cwgunner folder from the original 1.1.1 APK.
set -euo pipefail
[ $# -eq 1 ] || { echo "usage: $0 path/to/game.apk" >&2; exit 1; }
sha=8fd90df985bc6bdc2db2ff9fb8df996bf4846bee753b3c7dde152bba1481bf47
echo "$sha  $1" | sha256sum --check --status || { echo "Not the expected 1.1.1 APK: $1" >&2; exit 1; }
out="$(cd "$(dirname "$0")/.." && pwd)/gamedata/cwgunner"
mkdir -p "$out/saves"
cp -- "$1" "$out/game.apk"
unzip -qoj "$1" 'lib/armeabi/libgameDSO.so' -d "$out"
unzip -qo "$1" 'res/raw/*.ogg' 'assets/font/*' -d "$out"
echo "Copy this folder to ux0:data/ on the Vita: $out"
