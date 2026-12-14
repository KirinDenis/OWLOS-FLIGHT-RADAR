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
RETRY=(--retry 4 --retry-delay 5)   # Pages answers 503 now and then (archive.sh)
NL=$'\n'

# what may stand in a path here: a version as CHANGES.md numbers it, a twin as the web job names it, a
# commit's sha. the site's versions.json is read back from the published site, and a name in it that is
# none of these stops the run: never a path out of <radar>, never a glob (the 2026-12-14 review, L-16)
VERSION_RE='^[0-9]+(\.[0-9]+)*$'
TWIN_RE='^twin[0-9]*$'
SHA_RE='^[0-9a-f]{7,40}$'
must() {   # must <what it is> <the value> <its pattern>
  if ! [[ "$2" =~ $3 ]]; then
    echo "$1 is '$2', not one: stopping" >&2
    exit 1
  fi
}
must "this run's version" "$VER" "$VERSION_RE"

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
code=$(curl -sS "${RETRY[@]}" -o "$live" -w '%{http_code}' "$URL/radar/versions.json?run=${GITHUB_RUN_ID:-0}")
case "$code" in
  200) ;;
  404) echo "the site keeps no radars by version yet"
       : > "$live" ;;
  *)   echo "the site's radar/versions.json answered $code: stopping, or the radars it keeps would be lost" >&2
       exit 1 ;;
esac
while IFS='|' read -r v list <&3; do
  must "a version in the site's radar/versions.json" "$v" "$VERSION_RE"
  [ "$v" = "$VER" ] && continue                  # the same number: this build is that version's radar now
  read -r -a got <<< "$(printf '%s' "$list" | tr -d '",')"
  for t in "${got[@]}"; do                       # all of them before a file is written
    must "a twin of $v in the site's radar/versions.json" "$t" "$TWIN_RE"
  done
  mkdir -p "$RADAR/$v"
  for t in "${got[@]}"; do
    for x in js wasm; do
      code=$(curl -sS "${RETRY[@]}" -o "$RADAR/$v/$t.$x" -w '%{http_code}' "$URL/radar/$v/$t.$x?run=${GITHUB_RUN_ID:-0}")
      if [ "$code" != 200 ]; then
        echo "$URL/radar/$v/$t.$x answered $code: stopping, or the radar of $v would be lost" >&2
        exit 1
      fi
    done
  done
  kept="$kept$v "
  echo "$v: ${got[*]}, from the site"
done 3< <(sed -n 's/.*"version": "\([^"]*\)", "twins": \[ \(.*\) \].*/\1|\2/p' "$live")

# the versions from before, from the run that published them, while the site does not have them yet.
# a line: the version, the commit that run was for
while read -r v sha <&3; do
  case "$v" in ""|\#*) continue ;; esac
  must "a version in $SEEDS" "$v" "$VERSION_RE"
  must "the commit of $v in $SEEDS" "$sha" "$SHA_RE"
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

# every version here passed VERSION_RE, every twin is a file twins() found: nothing to escape
list=""
while read -r v; do
  names=$(twins "$RADAR/$v" | sed 's/.*/"&"/' | paste -sd, - | sed 's/,/, /g')
  list="$list${list:+,$NL}    { \"version\": \"$v\", \"twins\": [ $names ] }"
done < <(tr ' ' '\n' <<< "$kept" | grep . | sort -V -r)
printf '{\n  "current": "%s",\n  "versions": [\n%s\n  ]\n}\n' "$VER" "$list" > "$RADAR/versions.json"
cat "$RADAR/versions.json"
