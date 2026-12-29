#!/usr/bin/env bash
# three short sounds of our own for the example, made by ffmpeg: a switch, a key, a finger. run it in the film's folder
set -euo pipefail
FF=${FFMPEG:-ffmpeg}
mkdir -p sounds
make() { $FF -hide_banner -loglevel error -y -f lavfi -i "aevalsrc='$2':d=0.12:s=48000" -c:a pcm_s16le "sounds/$1.wav"; }
make click "0.5*(random(0)*2-1)*exp(-t*160)+0.4*sin(2*PI*1900*t)*exp(-t*90)"
make key   "0.35*(random(0)*2-1)*exp(-t*260)+0.2*sin(2*PI*900*t)*exp(-t*140)"
make tap   "0.5*sin(2*PI*210*t)*exp(-t*70)"
