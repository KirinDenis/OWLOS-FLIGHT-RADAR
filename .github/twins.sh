#!/usr/bin/env bash
# every version's radar in the page kept on the site, as archive.sh keeps their firmware: a board's window
# on the site shows its screen with the radar of the version the board runs (site/flow.js twinFor). this
# run's twins, as the web job built them, are the page's own in <radar>; they go to <radar>/<version>/ too.
# each older version the site keeps comes from the site as it is now, into <radar>/<its version>/, and
# the versions from before the site kept them from the run that published them (twin-seed.txt).
# <radar>/versions.json lists them, the newest first, with the twins each has: an older version has no
# twin for a board that came after it
# a version the site has and this run can't fetch stops the run before it publishes, as in archive.sh.
# a seed whose files GitHub no longer keeps is passed over: that version's boards get the next one's
#   twins.sh <radar> <version> <site url> <seed list>
# needs curl, and gh (GH_TOKEN, GH_REPO, actions: read) only while a seed is still to be fetched
set -euo pipefail
RADAR="$1"
VER="$2"
URL="${3%/}"
SEEDS="$4"
RETRY="--retry 4 --retry-delay 5"   # Pages answers 503 now and then (archive.sh)
NL=$'\n'

twins() {   # the twins in a folder, one a line: twin, twin1 ...
  local f
  for f in "$1"/twin*.js; do
    if [ -f "$f" ] && [ -f "${f%.js}.wasm" ]; then
      basename "$f" .js
    fi
  done
}

mkdir -p "$RADAR/$VER"
cp "$RADAR"/twin*.js "$RADAR"/twin*.wasm "$RADAR/$VER/"
kept=" $VER "                                    # the versions here, each between spaces

# what the site keeps now. versions.json is this script's own, one version a line, read back the way it
# is written: { "version": "0.17", "twins": [ "twin", "twin1" ] }
live=$(mktemp)
code=$(curl -sS $RETRY -o "$live" -w '%{http_code}' "$URL/radar/versions.json?run=${GITHUB_RUN_ID:-0}")
case "$code" in
  200) ;;
  404) echo "the site keeps no radars by version yet"
       : > "$live" ;;
  *)   echo "the site's radar/versions.json answered $code: stopping, or the radars it keeps would be lost" >&2
       exit 1 ;;
esac
while IFS='|' read -r v list <&3; do
  [ "$v" = "$VER" ] && continue                  # the same number: this build is that version's radar now
  mkdir -p "$RADAR/$v"
  for t in $(echo "$list" | tr -d '",'); do
    for x in js wasm; do
      code=$(curl -sS $RETRY -o "$RADAR/$v/$t.$x" -w '%{http_code}' "$URL/radar/$v/$t.$x?run=${GITHUB_RUN_ID:-0}")
      if [ "$code" != 200 ]; then
        echo "$URL/radar/$v/$t.$x answered $code: stopping, or the radar of $v would be lost" >&2
        exit 1
      fi
    done
  done
  kept="$kept$v "
  echo "$v: $(echo "$list" | tr -d '",'), from the site"
done 3< <(sed -n 's/.*"version": "\([0-9.]*\)", "twins": \[ \(.*\) \].*/\1|\2/p' "$live")

# the versions from before, from the run that published them, while the site does not have them yet.
# a line: the version, the commit that run was for
while read -r v sha <&3; do
  case "$v" in ""|\#*) continue ;; esac
  case "$kept" in *" $v "*) continue ;; esac
  run=$(gh run list --commit "$sha" --workflow pages.yml --status success --limit 1 --json databaseId --jq '.[0].databaseId' || true)
  tmp=$(mktemp -d)
  if [ -n "$run" ] && gh run download "$run" -n web -D "$tmp" && ls "$tmp"/twin*.wasm > /dev/null 2>&1; then
    mkdir -p "$RADAR/$v"
    cp "$tmp"/twin*.js "$tmp"/twin*.wasm "$RADAR/$v/"
    kept="$kept$v "
    echo "$v: $(twins "$RADAR/$v" | tr '\n' ' ')from run $run"
  else
    echo "no radar of $v this time: the run for $sha has no files now. its boards get the next version's" >&2
  fi
done 3< <(tr -d '\r' < "$SEEDS")

# all of it ours: CHANGES.md's numbers, the twins' file names. nothing to escape
list=""
for v in $(echo $kept | tr ' ' '\n' | sort -V -r); do
  names=$(twins "$RADAR/$v" | sed 's/.*/"&"/' | paste -sd, - | sed 's/,/, /g')
  list="$list${list:+,$NL}    { \"version\": \"$v\", \"twins\": [ $names ] }"
done
printf '{\n  "current": "%s",\n  "versions": [\n%s\n  ]\n}\n' "$VER" "$list" > "$RADAR/versions.json"
cat "$RADAR/versions.json"
