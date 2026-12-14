#!/usr/bin/env bash
# the voice: a WAV a line of script.txt (id|caption|spoken words), voice/<id>.wav, with Kokoro. run it in the
# film's folder. every line at SPEED (1.15), the lines named in SLOW at SLOW_SPEED (0.95), for a solemn title.
#   ./voice.sh                 every line
#   SLOW="01" ./voice.sh       the title slower
#   ONLY="07 12" ./voice.sh    those lines only (keep the others as they are)
#   PHONEMES=1 ./voice.sh      print what the g2p makes of every line, say nothing
# KS is your text-to-speech program (voice.md: text on stdin, --voice, --speed, -o file.wav, --phonemes "text");
# VOICE the voice (am_michael)
set -euo pipefail
F=$(pwd)
KS=${KS:?set KS to your text-to-speech program (voice.md)}
PROBE=${FFPROBE:-ffprobe}
VOICE=${VOICE:-am_michael}
SPEED=${SPEED:-1.15}
SLOW_SPEED=${SLOW_SPEED:-0.95}
winpath() { if command -v cygpath >/dev/null 2>&1; then cygpath -w "$1"; else echo "$1"; fi; }
mkdir -p voice
tr -d '\r' < script.txt | while IFS='|' read -r id caption words; do
  [ -z "$id" ] && continue
  if [ -n "${ONLY:-}" ]; then
    case " $ONLY " in *" $id "*) ;; *) continue ;; esac
  fi
  speed=$SPEED
  case " ${SLOW:-} " in *" $id "*) speed=$SLOW_SPEED ;; esac
  if [ -n "${PHONEMES:-}" ]; then
    printf '%s  %s\n' "$id" "$("$KS" --phonemes "$words")"
    continue
  fi
  n=$(printf '%s' "$words" | awk -F'[.!?] ' '{m=0; for (i=1;i<=NF;i++) if (length($i)>m) m=length($i); print m}')
  if [ "$n" -gt 150 ]; then echo "$id: a sentence of $n letters, split it (over about 150 the voice loses its tune)" >&2; fi
  printf '%s' "$words" | "$KS" --voice "$VOICE" --speed "$speed" -o "$(winpath "$F/voice/$id.wav")"
  printf '%-4s %s s  %s\n' "$id" "$($PROBE -v error -show_entries format=duration -of csv=p=0 "voice/$id.wav")" "$words"
done
