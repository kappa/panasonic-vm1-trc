#!/bin/sh
# SPDX-License-Identifier: LGPL-2.1-or-later
# Download the public sample recordings into samples/public/ and unpack the VM1 files.
# The samples carry no stated licence, so they are fetched, not redistributed here.
set -eu
cd "$(dirname "$0")/.."
D=samples/public
mkdir -p "$D"
command -v 7z >/dev/null || { echo "fetch-samples: 7z is required" >&2; exit 1; }

# name  md5-of-download  url  (name.vm1 is the result)
list='
comm-ram-23      38aab0bfcd4e4ed1c7de2dba5f55e2f8 https://samples.ffmpeg.org/A-codecs/pvc/comm-ram-23.pvc
dictation-en     fbafb2468aa92f94fc34b3950ddff40c https://samples.ffmpeg.org/A-codecs/pvc/Dictation_sample.pvc
dictation-jp-pro 502e3373a5727086b7ccb93b663ab5e7 https://eww.pavc.panasonic.co.jp/cnc/ve/support/Dictation_Sample_Pro.exe
dictation-jp-mo  8b7eb436976475ca423e912d2e1aa8f7 https://eww.pavc.panasonic.co.jp/cnc/ve/support/Dictation_Sample_Mo.exe
unknown          eb40ab551e0d678e5d920374b2c487f1 https://samples.ffmpeg.org/A-codecs/pvc/1162053294289920.VM1
'
echo "$list" | while read -r name md5 url; do
  [ -n "$name" ] || continue
  f="$D/$(basename "$url")"
  if [ ! -f "$f" ] || [ "$(md5sum < "$f" | cut -d' ' -f1)" != "$md5" ]; then
    echo "fetching $url"
    curl -fsSL -A 'Mozilla/5.0' -o "$f" "$url"
  fi
  [ "$(md5sum < "$f" | cut -d' ' -f1)" = "$md5" ] || { echo "md5 mismatch: $f" >&2; exit 1; }
  case "$f" in
    *.VM1) cp "$f" "$D/$name.vm1" ;;
    *)  # .pvc is a ZIP; the .exe files are ZIP self-extractors holding a .pvc. Nothing is executed.
      t=$(mktemp -d)
      7z x -y -o"$t" "$f" >/dev/null
      pvc=$(find "$t" -iname '*.pvc' | head -n 1)
      [ -z "$pvc" ] || 7z x -y -o"$t/in" "$pvc" >/dev/null
      cp "$(find "$t" -iname 'MOB001.VM1' | head -n 1)" "$D/$name.vm1"
      cp "$(find "$t" -iname 'SD_VOICE.TKM' | head -n 1)" "$D/$name.tkm"
      cp "$(find "$t" -iname 'SD_VOICE.PLM' | head -n 1)" "$D/$name.plm"
      chmod 644 "$D/$name.vm1" "$D/$name.tkm" "$D/$name.plm"
      rm -rf "$t" ;;
  esac
done
echo "samples ready in $D"
