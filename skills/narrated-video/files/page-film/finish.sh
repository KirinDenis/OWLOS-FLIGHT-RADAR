#!/usr/bin/env bash
# the film from its takes: finish.sh FILM-FOLDER TAKE ...     the takes in the film's order
# makes NAME.mp4 and NAME.srt in the film's folder and says whether the file is whole
#   NAME=film        the file's name
#   music            audio/music.wav, if it is there, from its start again when it is shorter than the film
#   VOICE_LUFS (-16), MUSIC_LUFS (-39: so quiet that the page's clicks are heard), EFFECTS_DB (0), FINAL_LUFS (-14)
#   FFMPEG, FFPROBE  their paths, when they are not on the PATH
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
F=$(cd "$1" && pwd)
shift
export FFMPEG=${FFMPEG:-ffmpeg}
PROBE=${FFPROBE:-ffprobe}
FF="$FFMPEG -hide_banner -loglevel error -y"
NAME=${NAME:-film}
VOICE_LUFS=${VOICE_LUFS:--16}
MUSIC_LUFS=${MUSIC_LUFS:--39}
EFFECTS_DB=${EFFECTS_DB:-0}
FINAL_LUFS=${FINAL_LUFS:--14}
winpath() { if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else echo "$1"; fi; }
calc() { awk "BEGIN{printf \"%.3f\", $1}"; }
cd "$F"

# the sound first: it also counts the pictures of every take against what the camera wrote down
node "$(winpath "$HERE")/sound.js" "$(winpath "$F")" "$@"
SECONDS_ALL=$(node -p "require('./mix/film.json').seconds")
PICTURES=$(node -p "require('./mix/film.json').pictures")

# the picture: a piece a take, near lossless. a JPG is full range BT.601, a film is tv range BT.709: said and converted
TAGS="setparams=color_primaries=bt709:color_trc=bt709:colorspace=bt709:range=tv"
mkdir -p pieces
: > pieces/list.txt
for t in "$@"; do
  $FF -framerate 30 -i "out/$t/%05d.jpg" -vf "scale=in_range=pc:out_range=tv:in_color_matrix=bt601:out_color_matrix=bt709:flags=lanczos+accurate_rnd+full_chroma_int,format=yuv420p,$TAGS" \
    -c:v libx264 -preset medium -crf 16 -r 30 "pieces/$t.mp4"
  echo "file '$t.mp4'" >> pieces/list.txt
done

# the levels: a silent track has none, and stays as it is
gain() {
  local now
  now=$($FFMPEG -hide_banner -i "$1" -af loudnorm=print_format=summary -f null - 2>&1 | awk '/Input Integrated/{print $3}')
  case "$now" in *inf*) echo 0 ;; *) calc "$2-($now)" ;; esac
}
MIX=(-i mix/voice.wav -i mix/effects.wav)
GRAPH="[0:a]volume=$(gain mix/voice.wav "$VOICE_LUFS")dB[v];[1:a]volume=${EFFECTS_DB}dB[e]"
PARTS="[v][e]"
if [ -f audio/music.wav ]; then
  MIX+=(-stream_loop -1 -i audio/music.wav)
  GRAPH="$GRAPH;[2:a]aresample=48000,aformat=channel_layouts=stereo,volume=$(gain audio/music.wav "$MUSIC_LUFS")dB,atrim=0:$SECONDS_ALL,afade=t=in:d=1.2,afade=t=out:st=$(calc "$SECONDS_ALL-3"):d=3[m]"
  PARTS="$PARTS[m]"
fi
COUNT=$(( ${#MIX[@]} / 2 ))
if [ -f audio/music.wav ]; then COUNT=3; fi
$FF "${MIX[@]}" -filter_complex "$GRAPH;${PARTS}amix=inputs=$COUNT:normalize=0:duration=first,aresample=192000,alimiter=limit=0.56:attack=3:release=60:level=disabled,aresample=48000[a]" \
  -map "[a]" -c:a pcm_s24le mix/before.wav

# two passes to the final loudness; the second must say Linear (mix.md says why)
NORM="loudnorm=I=$FINAL_LUFS:TP=-1.5:LRA=20"
SEEN=$($FFMPEG -hide_banner -i mix/before.wav -af "$NORM:print_format=json" -f null - 2>&1 | sed -n '/^{/,/^}/p')
of() { echo "$SEEN" | grep "\"$1\"" | sed 's/.*: "\(.*\)".*/\1/'; }
$FFMPEG -hide_banner -y -i mix/before.wav -af "$NORM:measured_I=$(of input_i):measured_TP=$(of input_tp):measured_LRA=$(of input_lra):measured_thresh=$(of input_thresh):offset=$(of target_offset):linear=true:print_format=summary" \
  -ar 48000 -c:a pcm_s16le mix/final.wav 2>&1 | awk '/Normalization Type|Output Integrated|Output True Peak/'

$FF -f concat -safe 0 -i pieces/list.txt -i mix/final.wav -map 0:v -map 1:a -vf "$TAGS,format=yuv420p" \
  -c:v libx264 -preset slow -crf 17 -r 30 -c:a aac -b:a 192k -movflags +faststart -t "$SECONDS_ALL" "$NAME.mp4"
awk -f "$HERE/../srt.awk" mix/captions.txt > "$NAME.srt"

# what must be so in the file that goes out
HAS=$($PROBE -v error -select_streams v -count_packets -show_entries stream=nb_read_packets -of csv=p=0 "$NAME.mp4" | tr -d '\r,')
BLACK=$($FFMPEG -hide_banner -i "$NAME.mp4" -vf "blackdetect=d=0.05:pix_th=0.04" -an -f null - 2>&1 | grep -c black_start || true)
$FF -i "$NAME.mp4" -frames:v 1 mix/first.png
$FF -i "$NAME.mp4" -vf "fps=30/$SECONDS_ALL,scale=480:-1,tile=5x6" -frames:v 1 mix/sheet.png
echo "$NAME.mp4: $HAS pictures of $PICTURES, black stretches $BLACK. look at mix/first.png and mix/sheet.png"
[ "$HAS" = "$PICTURES" ]
