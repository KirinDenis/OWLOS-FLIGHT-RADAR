#!/usr/bin/env bash
# a narrated film from its parts, in one run. nothing in here belongs to one film: the film is the text files and the
# media in its folder. run it in the film's folder, or give the folder as the first argument.
#
#   script.txt   id|caption|spoken words           a line a beat, in order (the caption is for the slide maker)
#   subs.txt     id|written words                  the captions' text (optional: the spoken words are used)
#   beats.txt    id|lead|tail|transition           optional, a line for any beat that is not the default:
#                                                  lead 0.6 s of picture before the voice, tail 0.8 s after it,
#                                                  the transition into the beat: fade, or any xfade name (smoothleft,
#                                                  wipeleft, circleopen...). any name but fade starts a SECTION
#   cues.txt     id|seconds|sound|dB               optional, an effect: audio/sfx/<sound>.wav that many seconds after
#                                                  the beat's picture starts, at that gain (the file peaks at -6 dBFS)
#   places.txt   id|x y w h                        optional, where a beat's clip goes on its slide (1920x1080)
#   voice/<id>.wav                                 the beat's voice (voice.sh)
#   slides/<id>.png and/or clips/<id>.mp4          the beat's picture: a slide, a clip on a slide (places.txt), or a
#                                                  clip alone (fitted to the frame)
#   audio/music.wav                                optional, the music bed, at least as long as the film
#
#   KEEP=1     the segments already made are used again
#   SOUND=1    the sound and the captions only, no picture
#   REMUX=old.mp4   the new sound under an old film's picture, the picture copied as it is
#   PUSH=1     a slow push in on slides with no clip
#   NAME=...   the film's file name (default: film)
#   VOICE_LUFS (-16), MUSIC_LUFS (-30), FINAL_LUFS (-14), LIMIT (0.56): the levels, mix.md says why
#   DUCK_FROM=s  the music is ducked under the voice only from s on (default 0). before it, a run of short words
#                would pump the music down and up on each one: write the music quiet there in the score instead
#   DUCK_THR (0.035), DUCK_RATIO (4), DUCK_ATTACK (20 ms), DUCK_RELEASE (800 ms): the duck. ratio 2, attack 250,
#                release 1500 with the music 2 dB lower is the gentle one: the music leans back, it does not fall
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
F=$(cd "${1:-.}" && pwd)
FFBIN=${FFMPEG:-ffmpeg}
PROBE=${FFPROBE:-ffprobe}
FF="$FFBIN -hide_banner -loglevel error -y"
NAME=${NAME:-film}
OUT="$F/$NAME.mp4"
VOICE_LUFS=${VOICE_LUFS:--16}
MUSIC_LUFS=${MUSIC_LUFS:--30}
FINAL_LUFS=${FINAL_LUFS:--14}
LIMIT=${LIMIT:-0.56}
DUCK_FROM=${DUCK_FROM:-0}
DUCK_THR=${DUCK_THR:-0.035}
DUCK_RATIO=${DUCK_RATIO:-4}
DUCK_ATTACK=${DUCK_ATTACK:-20}
DUCK_RELEASE=${DUCK_RELEASE:-800}
XF=0.5                                                 # the crossfade between beats
FPS=30
SRT=$HERE/srt.awk
[ -f "$SRT" ] || SRT=$F/srt.awk
cd "$F"
mkdir -p seg mix
calc() { awk "BEGIN{printf \"%.3f\", $1}"; }
frames() { awk -v f=$FPS "BEGIN{x=($1)*f; n=int(x); if (n<x-0.001) n++; printf \"%.4f\", n/f}"; }   # up to a whole frame
dur() { $PROBE -v error -show_entries format=duration -of csv=p=0 "$1"; }
lufs() { $FFBIN -hide_banner "$@" -af loudnorm=print_format=summary -f null - 2>&1 | awk '/Input Integrated/{print $3}'; }
field() { if [ -f "$1" ]; then tr -d '\r' < "$1" | awk -F'|' -v id="$2" -v n="$3" '$1==id{print $n; exit}'; fi; }

# the clock: a beat lasts lead + voice + tail, up to a whole frame; it starts a crossfade before the last one ends
IDS=$(tr -d '\r' < script.txt | awk -F'|' 'NF>=3 && $1!=""{print $1}')
FIRST=$(echo "$IDS" | head -1)
LAST=$(echo "$IDS" | tail -1)
declare -A AT V T D TR
t=0
for id in $IDS; do
  if [ ! -f "voice/$id.wav" ]; then echo "no voice/$id.wav" >&2; exit 1; fi
  v=$(dur "voice/$id.wav")
  lead=$(field beats.txt "$id" 2); lead=${lead:-0.6}
  tail=$(field beats.txt "$id" 3); tail=${tail:-0.8}
  tr=$(field beats.txt "$id" 4); tr=${tr:-fade}
  V[$id]=$v
  D[$id]=$(frames "$lead+$v+$tail")
  T[$id]=$t
  TR[$id]=$tr
  AT[$id]=$(calc "$t+$lead")
  t=$(calc "$t+${D[$id]}-$XF")
done
TOTAL=$(calc "${T[$LAST]}+${D[$LAST]}")
echo "total $TOTAL s"
SECTIONS=""
for id in $IDS; do
  printf '%-6s at %8s  %6s s  %s\n' "$id" "${T[$id]}" "${D[$id]}" "${TR[$id]}"
  if [ "$id" != "$FIRST" ] && [ "${TR[$id]}" != fade ]; then SECTIONS="$SECTIONS $(calc "${T[$id]}+$XF/2")"; fi
done
if [ -n "$SECTIONS" ]; then echo "sections start at$SECTIONS s: the music changes there"; fi

# the segments, picture only, near lossless for the one encode at the end
if [ -z "${SOUND:-}" ] && [ -z "${REMUX:-}" ]; then
  ENC="-an -c:v libx264 -preset veryfast -crf 11 -pix_fmt yuv420p -r $FPS"
  FIT="scale=1920:1080:force_original_aspect_ratio=decrease:flags=lanczos,pad=1920:1080:(ow-iw)/2:(oh-ih)/2"
  HOLD="tpad=stop_mode=clone:stop_duration=3600"       # a clip shorter than its beat holds its last frame
  for id in $IDS; do
    Dd=${D[$id]}
    if [ -n "${KEEP:-}" ] && [ -f "seg/$id.mkv" ]; then continue; fi
    S="slides/$id.png"
    C="clips/$id.mp4"
    if [ -f "$S" ] && [ -f "$C" ]; then                # a clip in its place on the slide, overlaid in RGB
      read -r X Y W H <<< "$(field places.txt "$id" 2)"
      $FF -loop 1 -framerate $FPS -t "$Dd" -i "$S" -i "$C" \
        -filter_complex "[1:v]fps=$FPS,scale=$W:$H:flags=lanczos,format=gbrp,$HOLD[c];[0:v]format=gbrp[s];[s][c]overlay=$X:$Y:format=gbrp,format=yuv420p[v]" \
        -map "[v]" $ENC -t "$Dd" "seg/$id.mkv"
    elif [ -f "$C" ]; then                             # a clip alone, fitted to the frame
      $FF -i "$C" -vf "fps=$FPS,$FIT,$HOLD,format=yuv420p" $ENC -t "$Dd" "seg/$id.mkv"
    elif [ -n "${PUSH:-}" ]; then                      # a still slide, pushed in 2.2% by fractions of a pixel
      N=$(awk "BEGIN{printf \"%d\", $Dd*$FPS}")
      K="(1-1/(1+0.022*in/$N))/2"
      $FF -loop 1 -framerate $FPS -t "$Dd" -i "$S" \
        -filter_complex "[0:v]$FIT,scale=3840:2160:flags=lanczos,perspective=x0='W*$K':y0='H*$K':x1='W*(1-$K)':y1='H*$K':x2='W*$K':y2='H*(1-$K)':x3='W*(1-$K)':y3='H*(1-$K)':interpolation=cubic:eval=frame,scale=1920:1080:flags=lanczos,format=yuv420p[v]" \
        -map "[v]" $ENC -t "$Dd" "seg/$id.mkv"
    else                                               # a still slide
      $FF -loop 1 -framerate $FPS -t "$Dd" -i "$S" -vf "$FIT,format=yuv420p" $ENC -t "$Dd" "seg/$id.mkv"
    fi
  done
fi

# the picture: every segment crossfaded into the film at its own start; no fade in, frame 0 is a full picture
VIN=()
FG=""
prev=""
k=0
for id in $IDS; do
  VIN+=(-i "seg/$id.mkv")
  FG="$FG[$k:v]settb=AVTB,setpts=PTS-STARTPTS[s$k];"
  if [ -z "$prev" ]; then
    prev="[s$k]"
  else
    FG="$FG$prev[s$k]xfade=transition=${TR[$id]}:duration=$XF:offset=${T[$id]}[x$k];"
    prev="[x$k]"
  fi
  k=$((k+1))
done
# the film leaves in the usual colours, tv range BT.709, tagged so, whatever came in (JPG frames are full range
# BT.601). without the accurate flags this one step darkened the picture by 2 levels; setparams writes the tags
CS="scale=out_range=tv:out_color_matrix=bt709:flags=bicubic+accurate_rnd+full_chroma_int+full_chroma_inp,format=yuv420p"
CS="$CS,setparams=range=tv:colorspace=bt709:color_primaries=bt709:color_trc=bt709"
FG="$FG${prev}fade=t=out:st=$(calc "$TOTAL-1.5"):d=1.5,$CS[v]"
VN=$k

# the voice: each line delayed to its place; every input padded to the whole length BEFORE amix (apad after amix hung)
AIN=()
AF=""
AL=""
k=0
for id in $IDS; do
  AIN+=(-i "voice/$id.wav")
  ms=$(calc "${AT[$id]}*1000" | cut -d. -f1)
  AF="$AF[$k:a]aresample=48000,aformat=channel_layouts=stereo,adelay=${ms}|${ms},apad=whole_dur=$TOTAL[v$k];"
  AL="$AL[v$k]"
  k=$((k+1))
done
$FF "${AIN[@]}" -filter_complex "${AF}${AL}amix=inputs=$k:normalize=0:duration=longest,atrim=0:$TOTAL[a]" -map "[a]" -c:a pcm_s16le mix/voice.wav

# the music: cut to the film's length, the last 3 s faded; or silence
if [ -f audio/music.wav ]; then
  $FF -i audio/music.wav -af "aresample=48000,aformat=channel_layouts=stereo,apad=whole_dur=$TOTAL,atrim=0:$TOTAL,afade=t=out:st=$(calc "$TOTAL-3"):d=3" -c:a pcm_s16le mix/music.wav
  GM=$(calc "$MUSIC_LUFS-($(lufs -i mix/music.wav))")
else
  $FF -f lavfi -i "anullsrc=r=48000:cl=stereo" -t "$TOTAL" -c:a pcm_s16le mix/music.wav
  GM=0
fi

# the effects, from cues.txt
SIN=()
SF=""
SL=""
s=0
if [ -f cues.txt ]; then
  while IFS='|' read -r id at sound db; do
    if [ -z "$id" ]; then continue; fi
    if [ -z "${T[$id]:-}" ]; then echo "cues.txt: no beat $id" >&2; exit 1; fi
    ms=$(calc "(${T[$id]}+$at)*1000" | cut -d. -f1)
    SIN+=(-i "audio/sfx/$sound.wav")
    SF="$SF[$s:a]aresample=48000,aformat=channel_layouts=stereo,volume=${db}dB,adelay=${ms}|${ms},apad=whole_dur=$TOTAL[e$s];"
    SL="$SL[e$s]"
    s=$((s+1))
  done < <(tr -d '\r' < cues.txt)
fi
if [ "$s" -gt 0 ]; then
  $FF "${SIN[@]}" -filter_complex "${SF}${SL}amix=inputs=$s:normalize=0:duration=longest,atrim=0:$TOTAL[a]" -map "[a]" -c:a pcm_s16le mix/sfx.wav
else
  $FF -f lavfi -i "anullsrc=r=48000:cl=stereo" -t "$TOTAL" -c:a pcm_s16le mix/sfx.wav
fi

# the mix: the voice at VOICE_LUFS, the music at MUSIC_LUFS ducked under it, the effects as placed; a limiter, then
# loudnorm in two passes as one plain gain (linear)
GV=$(calc "$VOICE_LUFS-($(lufs -i mix/voice.wav))")
echo "voice ${GV} dB, music ${GM} dB"
$FF -i mix/voice.wav -i mix/music.wav -i mix/sfx.wav -filter_complex \
  "[0:a]volume=${GV}dB,asplit=2[vo][sc0];[sc0]volume=0:enable='lt(t,$DUCK_FROM)'[sc];[1:a]volume=${GM}dB[mu];
   [mu][sc]sidechaincompress=threshold=$DUCK_THR:ratio=$DUCK_RATIO:attack=$DUCK_ATTACK:release=$DUCK_RELEASE[duck];
   [vo][duck][2:a]amix=inputs=3:normalize=0:duration=first,aresample=192000,alimiter=limit=$LIMIT:attack=3:release=60:level=disabled,aresample=48000[a]" \
  -map "[a]" -c:a pcm_s24le mix/premix.wav
LN="I=$FINAL_LUFS:TP=-1.5:LRA=20"
J=$($FFBIN -hide_banner -i mix/premix.wav -af "loudnorm=$LN:print_format=json" -f null - 2>&1 | sed -n '/^{/,/^}/p')
get() { echo "$J" | grep "\"$1\"" | sed 's/.*: "\(.*\)".*/\1/'; }
echo "premix: $(get input_i) LUFS, true peak $(get input_tp), range $(get input_lra)"
NT=$($FFBIN -hide_banner -y -i mix/premix.wav -af "loudnorm=$LN:measured_I=$(get input_i):measured_TP=$(get input_tp):measured_LRA=$(get input_lra):measured_thresh=$(get input_thresh):offset=$(get target_offset):linear=true:print_format=summary,aresample=48000" \
  -c:a pcm_s16le mix/final.wav 2>&1 | awk '/Normalization Type/{print $3}')
echo "loudnorm: $NT"
if [ "$NT" != "Linear" ]; then echo "loudnorm fell back to $NT: lower LIMIT a little (mix.md)" >&2; exit 1; fi

# the captions: the written words, timed by the voice
: > mix/captions.txt
for id in $IDS; do
  words=$(field subs.txt "$id" 2)
  if [ -z "$words" ]; then words=$(field script.txt "$id" 3); fi
  printf '%s|%s|%s\n' "${AT[$id]}" "${V[$id]}" "$words" >> mix/captions.txt
done
awk -f "$SRT" mix/captions.txt > "$NAME.srt"
if [ -n "${SOUND:-}" ]; then exit 0; fi

if [ -n "${REMUX:-}" ]; then
  $FF -i "$REMUX" -i mix/final.wav -map 0:v -map 1:a -c:v copy -c:a aac -b:a 192k -movflags +faststart -t "$TOTAL" "$OUT"
else
  $FF "${VIN[@]}" -i mix/final.wav -filter_complex "$FG" -map "[v]" -map "$VN:a" -c:v libx264 -preset slow -crf 18 -pix_fmt yuv420p -r $FPS \
    -c:a aac -b:a 192k -movflags +faststart -t "$TOTAL" "$OUT"
fi

# the checks: frame 0 a picture (its brightness; black is about 16), the length and size, the loudness
$FF -i "$OUT" -frames:v 1 first-frame.png
$FFBIN -hide_banner -i "$OUT" -frames:v 1 -vf signalstats,metadata=print:key=lavfi.signalstats.YAVG -f null - 2>&1 | grep -o 'YAVG=[0-9.]*' | head -1
$PROBE -v error -show_entries format=duration,size -of csv=p=0 "$OUT"
$FFBIN -hide_banner -i "$OUT" -af loudnorm=print_format=summary -f null - 2>&1 | grep -E "Input Integrated|Input True Peak"
