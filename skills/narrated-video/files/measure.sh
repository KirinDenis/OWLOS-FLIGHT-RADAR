#!/usr/bin/env bash
# the mix's stems measured against each other: the voice, the ducked music, the effects, 100 ms momentary loudness.
# usage: measure.sh MUSIC_LUFS THRESHOLD RATIO [EQ]   (run in the film's folder after assemble.sh made mix/)
# e.g.   measure.sh -30 0.035 4
# then:  awk -f peaks.awk mix/st/sfx.m   each effect's start and its loudest 100 ms
set -euo pipefail
FFBIN=${FFMPEG:-ffmpeg}
FF="$FFBIN -hide_banner -loglevel error -y"
lufs() { $FFBIN -hide_banner -i "$1" -af loudnorm=print_format=summary -f null - 2>&1 | awk '/Input Integrated/{print $3}'; }
calc() { awk "BEGIN{printf \"%.3f\", $1}"; }
ML=$1; THR=$2; RAT=$3; EQ=${4:-anull}
GV=$(calc "-16-($(lufs mix/voice.wav))")
GM=$(calc "$ML-($(lufs mix/music.wav))")
mkdir -p mix/st
$FF -i mix/voice.wav -i mix/music.wav -filter_complex \
  "[0:a]volume=${GV}dB,asplit=2[vo][sc];[1:a]volume=${GM}dB,$EQ[mu];
   [mu][sc]sidechaincompress=threshold=$THR:ratio=$RAT:attack=20:release=800[duck]" \
  -map "[vo]" -c:a pcm_s16le mix/st/voice.wav -map "[duck]" -c:a pcm_s16le mix/st/duck.wav
for s in voice duck; do
  $FFBIN -hide_banner -loglevel error -i mix/st/$s.wav -af "ebur128=metadata=1,ametadata=print:key=lavfi.r128.M:file=mix/st/$s.m" -f null -
done
$FFBIN -hide_banner -loglevel error -i mix/sfx.wav -af "ebur128=metadata=1,ametadata=print:key=lavfi.r128.M:file=mix/st/sfx.m" -f null -
paste <(grep -o 'M=.*' mix/st/voice.m | cut -c3-) <(grep -o 'M=.*' mix/st/duck.m | cut -c3-) | awk '
  { v=$1; d=$2; if (v > -30) { ns++; sv+=v; sd+=d; diff[ns]=v-d } else if (v < -45) { np++; sp+=d } }
  END { asort(diff); printf "speech: voice %.1f, music %.1f LUFS-M, voice over music %.1f dB (10%% worst %.1f)\n", sv/ns, sd/ns, (sv-sd)/ns, diff[int(ns*0.1)];
        printf "pauses: music %.1f LUFS-M\n", sp/np }'
echo "voice gain $GV, music gain $GM"
