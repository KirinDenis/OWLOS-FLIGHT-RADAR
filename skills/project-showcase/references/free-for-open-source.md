# Free for open source, a license for work

OWLOS Git Tower draws any repository's history and makes a video of it. The maintainer wanted it free for open
source and not free for a business presenting its own closed code. Decided and built 2026-11-26. Not legal advice:
before the first real commercial customer, the grant's words go past a lawyer once.

## What a license can and cannot do

- A license that forbids commercial use is not open source by the OSI's definition (no field of use may be barred).
  Such a project is "source-available": say so in the README, do not call it open source.
- A license binds those who take the code. It does not stop anyone from using the published page with a token
  that reads their private repositories. That part is the page's own: it knows a private repository and says so.
- One author rarely enforces a license against a company. What it gives is a clear way to pay for the honest ones
  and something to point to when someone sells the code as their own.
- The direction matters: a strict license can be loosened at any time; a permissive one cannot be taken back, the
  copies already given out stay free. Choose before the first public release.

## What was weighed

- **PolyForm Noncommercial 1.0.0**: only non-commercial use, short and clear; it also bars a company showing its
  own open source project.
- **Business Source License 1.1**: a fixed text with an "Additional Use Grant" of your own, each version becoming a
  real open source license (here MIT) after at most four years. Chosen: the grant says the rule exactly.
- **AGPL-3.0 with a commercial license**: open source, but a company using the page as it is breaks nothing; it
  does not reach this case.
- **CC BY-NC**: Creative Commons advise against it for software.

## What was done

- `LICENSE`: BSL 1.1, the text from mariadb.com/bsl11 unchanged, quotes made plain. The grant: production use for
  any purpose with publicly available repositories, and for personal non-commercial purposes with any. The covenants
  allow a grant only to add rights, so it is written as rights, never as a restriction; the restriction is the
  license's own default. Change License MIT (it must be compatible with GPL 2.0 or later).
- Freemium in the product rather than a wall: a wall loses the moment a person at a company is impressed and goes
  to ask for it to be bought.
  - GitHub's repository answer has `private`; the page keeps it as `info.closed`.
  - A private repository: a chip on the bar, PRIVATE: FREE FOR PERSONAL USE, linking to the README's license part.
  - Its video carries a plaque across the picture on every frame, the end card too: made with the page, free for
    open source, a private repository at work needs a license, and where to ask. A business cannot use it in a
    presentation; a person can still enjoy it.
  - Every video, public too, keeps the page's mark and its address at the end: the free users carry the page.
- README and the page's About say it in plain words: free with public repositories, personal use with private ones,
  a license for work with private ones, MIT four years after each version.

## How it was tested

The repository info was marked closed in the pane on a recording, a 15 s 9:16 film made, and two frames taken by
wrapping `window.VideoFrame` (the frame 300 and one in the end card) and shown over the page: the plaque on both.
