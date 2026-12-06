# Contributing

Thank you for helping. These few rules make a pull request easy to take in.

## Which branch

- `main` is the stable version, the firmware the site flashes. Pull requests are not merged into it.
- The next version is built on a branch of its own, named by its number: now `0.18`. Open your pull request
  against that branch (the "base" box at the top of a new pull request).
- If a pull request went to `main` by mistake, nothing is lost: the base can be changed on its page, by you or
  by the maintainer.

## A new board

Each board is a build of its own. A pull request for one brings:

- its number in `core/config.h`: the next free one on the version's branch, not on `main`, where a newer
  board may already have it;
- its block in `firmware/main/board.h`, its name in `firmware/BUILD.BAT` and `firmware/build.sh`;
- what it ran on: which board, which version of it, and what works (the picture, the colours, the touch,
  the WiFi, the LED). A photo helps.

The site flashes a board only once it is in `.github/workflows/pages.yml`, `.github/make-manifests.sh` and
`site/flow.js`. The maintainer adds those if you leave them out. Every step, as it was done for the boards
here: `skills/esp32-boards/references/new-board-recipe.md`.

## Any other change

- One change, one pull request. Say what it fixes or adds, and how you checked it.
- Build the boards your change touches: `firmware/BUILD.BAT <build>` on Windows, `firmware/build.sh <build>`
  on macOS and Linux, with ESP-IDF 5.5. The code in `core/` is built for every board, and for the PC preview
  in `tools/preview`.
- A new setting goes in the board's flash under a key of its own, not into an existing one, so that a board
  flashed back to an older version keeps its other settings.
- Plain C, in the style of the file around it.

## Issues

A bug, a board you would like, an idea: open an issue. For a bug, the version (SET, DATA, ABOUT, or READ WHAT
IT HAS on the site) and what the board was doing help most.

## License

The project is MIT licensed (`LICENSE`). What you contribute is under the same license.
