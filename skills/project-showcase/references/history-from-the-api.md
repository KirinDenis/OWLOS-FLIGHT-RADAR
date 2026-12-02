# The history from GitHub's API, in the page

How a static page reads any public repository's history itself, with no server and no clone, as OWLOS Git Tower does
it (`src/data/` there). Found 2026-11-25 while building it.

## What the API allows a page [measured 2026-11-25]

- `api.github.com` answers any origin (`Access-Control-Allow-Origin: *`).
- The preflight allows `Authorization` and `If-None-Match` (and `X-GitHub-Api-Version`), so a token and a
  conditional request both work from a page. It exposes `ETag`, `Link` and the `X-RateLimit-*` headers, so the page
  can page through lists and read its own budget.
- Without a token: 60 requests an hour from one address. **A 304 to a conditional request still counts** without a
  token (remaining went 53, 52, 51 for three asks of the same repository with its ETag). The docs say a 304 is free
  only when authorized. So without a token keep what never changes and do not ask for it at all; a conditional
  request saves bandwidth, not budget.

## The cheap requests [measured on lukeed/clsx, 82 commits]

- `GET /repos/{o}/{r}/commits?sha={branch}&per_page=100`: a hundred commits, merges among them (two parents). The
  `Link` header's last page gives the count first. To go on from a list cut short, ask `?sha={oldest's parent}`
  page 1: robust against new commits shifting the pages.
- `GET /repos/{o}/{r}/git/trees/{sha}?recursive=1`: the whole tree of a commit in one request, `truncated` past
  100,000 entries [docs]. The commit list gives each commit's tree sha, so the newest tree costs one request: the
  final shape of the project at once.
- `GET /repos/{o}/{r}/tags?per_page=100`: the versions, each with its commit.
- `GET /repos/{o}/{r}/compare/{a}...{b}?per_page=1`: what changed between two commits in one request. `per_page=1`
  pages only the commits; the files list is whole on the first page, up to 300 files [docs; files came whole].
  One comparison a version is the coarse picture of every version for a handful of requests.
- `GET /repos/{o}/{r}/commits/{sha}`: one commit's files, each with `status` (added, removed, modified, renamed with
  `previous_filename`, copied, changed), `additions`, `deletions`. Up to 300 files a page.

## The order that makes a picture at once

1. The repository (its default branch) and the commit list: every commit a bead.
2. The newest tree: lay the floor out from it, once, so nothing moves as data comes in. Weigh a folder by the size
   of its files, pictures and binaries at a twentieth: by raw bytes a folder of screenshots outweighed the source.
3. The tags. A commit belongs to the first tag at or after it; commits after the newest tag are "unreleased"; a tag
   on a merge (dropped from the list) goes to the commit before it. No tags at all: a floor a year.
4. The first commit's files, then one comparison a version (at most 24, grouping versions beyond that): each
   version's changes drawn on its last commit, its light dashed, "the changes of N commits together" in the caption.
   A version's coarse files that a loaded commit of it touched are left out, so it sharpens without counting twice.
5. Each commit's own files, the newest first, or the picked version's first.

When `remaining` reaches the reserve, the loader says when the hour resets, waits for it and goes on; everything
asked is kept in IndexedDB, so a visit after the reset or the next day continues.

## Names, never emails

The API gives every author's email, in `commit.author.email` and often in the message (Signed-off-by) and in the
signature's payload. Keep only `commit.author.name`; take anything that looks like an address out of the words.
Recorded fixtures go through the same scrub (keys `email`, `patch`, `verification` dropped, addresses in strings
replaced) and a test reads every fixture file for an `@`-address.

## Testing without spending the hour

- Record one small repository once through the real loader: a page wraps `fetch`, saves each answer (status, `Link`,
  `ETag`, scrubbed body) through a local server into `fixtures/<owner>/<name>/`, with an index of request to file.
  What was recorded is replayed, so a run cut by the limit goes on after the reset.
- A file name from a request path must not keep `...` (the comparison's): a server that refuses `..` in paths lost
  fifteen recordings that way.
- The fake fetch replays the fixtures and can play the limit (a 403 with remaining 0 after N answers) to test the
  waiting, with the loader's clock and timer passed in.

## Colours checked for colour-blind eyes [measured]

The parts' colours are written in OKLCH and checked by simulating protan, deutan and tritan eyes (Machado, Oliveira
and Fernandes 2009, full strength, in linear light) and taking the smallest OKLab distance between any two. The
radar's palette with its red: 0.031 for tritan eyes (pink and red). A searched one (cyan 225, orange 67, blue violet
269, green 135, rose 339, aqua 190 at lightness 0.88, a blue grey, red 22): 0.08 or more for all four (0.082 protan, 0.082
deutan, 0.094 tritan). The names are still said in
words wherever a colour shows.

## The token, one click away

Where to make a token is hard to find on GitHub (avatar, Settings, Developer settings at the very bottom, Personal
access tokens, Fine-grained) [the maintainer, trying it]. Link the page that makes one,
`https://github.com/settings/personal-access-tokens/new`, and say the three choices in words beside it: a short
expiry, Repository access "Public repositories", no permissions.

## Polite, not a flood

The maintainer, watching the network tab with a token on a 360-commit repository: "this is a DDoS, they will ban us
for it". What it was [measured]: 119 entries in 6.8 minutes, one request at a time. Half of them are CORS preflights
(OPTIONS, answered 204), one per new URL, because `Authorization` and `If-None-Match` are not simple headers; they do
not count against the limit. The rest were well under GitHub's secondary limits (no more than 100 at once, 900
points a minute for REST [docs]). The bytes are the real cost: a commit's answer carries every file's patch, up to
1 MB, and REST has no way to leave the patches out; the page drops them after reading.

So the loader: one request at a time and at least 400 ms apart; `If-None-Match` only with a token (without one a
304 saves nothing and the header costs a preflight); a 403 or 429 that says "secondary rate limit", or carries
`Retry-After`, waits that long, a minute at least, and goes on.

## As few requests as possible

The maintainer's rule: "our task is to torment GitHub as little as possible". After a whole repository was read and
the page reloaded, any request for a commit already read was taken as a fault. So [built, tested on the fixtures and
on IndexedDB in the pane]:

- Everything asked is kept in IndexedDB by its request. What never changes (a commit, a tree, a comparison of two
  shas) is never asked again.
- What may change is taken from the browser without asking while it is under an hour old; the repository's own words
  for a day; the tags only when the newest commit moved. A later visit asks one request, the newest page of
  commits.
- A switch on the page, STOP READING GITHUB, holds every request and is remembered across reloads; while it holds,
  any kept answer is used whatever its age. The video's pause is not that switch: say which is which.
- The page says it in numbers: answers taken from this browser, answers asked of GitHub, this visit.
- Changing what is kept (a new trim of an answer) means a new key prefix, and the next visit reads everything again
  once. Say so before doing it.

## Height is time, compressed

A commit a step up (the radar's tower) misleads on a long history: OWLOS's 2020, busy, took nearly the whole tower,
and five quiet years after it sat in a thin top, and the maintainer asked why [the maintainer, on KirinDenis/owlos].
The height is now the playing time itself (a commit's gap: a quarter plus the log of its hours, capped at six times
the mean), so a quiet year is a gap one can see, a busy month still has room, and the camera rises evenly while it
plays. On a page whose main thing is the tower, the wheel over it zooms with no ctrl.
