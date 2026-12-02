# The Git Tower on a board's site

OWLOS Git Tower (https://github.com/kirindenis/OWLOS-GIT-TOWER, page https://kirindenis.github.io/OWLOS-GIT-TOWER/)
draws any public GitHub repository's history as a tower of time. A board's project can show its own tower on its
site as a frame. How the tower itself is made lives in that repository's `skills/`, not here: this note is only how
to put it on a board project's site.

## The frame

```html
<iframe src="https://kirindenis.github.io/OWLOS-GIT-TOWER/?repo=owner/name&embed=1&history=https://raw.githubusercontent.com/owner/name/tower-history/history.txt"
  title="owner/name as a tower of time" width="100%" height="560" style="border: 0; border-radius: 8px"
  allow="fullscreen" loading="lazy"></iframe>
```

The tower's page makes this code itself: show the repository, SETTINGS, Embed, COPY THE CODE. `embed=1` drops the
field for another repository and lets the wheel scroll the host page until the tower is clicked.

## The history, so visitors wait for nothing

Without `history=`, each visitor's browser reads GitHub's API: 60 requests an hour per address without a token, and
a big repository makes them wait. With it, one request, any size. In the board project's repository:

1. copy `.github/history.sh` from OWLOS-GIT-TOWER to `.github/history.sh`;
2. copy `embed/tower-history.yml` from OWLOS-GIT-TOWER to `.github/workflows/tower-history.yml`;
3. run it once from Actions; after that it runs on every push to main.

It keeps `history.txt` on a branch of its own, `tower-history`, replaced on each run. Names only, never emails.

## Where it fits a board's site

- The project's site on GitHub Pages (as OWLOS Flight Radar's): the frame goes in as is.
- A README: GitHub strips frames, so use SETTINGS, Embed, SAVE A PICTURE AND ITS MARKDOWN: a PNG that links to the
  tower.
- The page the board serves itself (from its flash, on the local network): the frame needs the internet, so the
  board's page shows it only when the browser is online. A link instead of a frame costs the board nothing. [not
  tried on a board yet]
- A sandboxed frame needs `allow-scripts` and `allow-same-origin`, and `allow-downloads` for its video button.
