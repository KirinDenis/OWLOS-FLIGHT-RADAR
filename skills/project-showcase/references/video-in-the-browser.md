# A video made in the browser

How OWLOS Git Tower makes an MP4 of its WebGL tower in the person's own browser, nothing uploaded (`src/video.js`
there). Found 2026-11-25.

## The pieces

- **The muxer**: mp4-muxer 5.2.2 (MIT, one 69 KB module, `Muxer` and `ArrayBufferTarget`), vendored with its
  licence. Its author now points to Mediabunny (MPL-2.0, a much bigger package, new versions every few days); for
  H.264 frames into one MP4 the finished small one is enough [docs: npm, 2026-11-25; checksum checked against npm].
- **The encoder**: WebCodecs `VideoEncoder`, H.264 at 1920x1080 and 1080x1920 (1080x1920 is 8160 macroblocks,
  under level 4.0's 8192). A keyframe every 2 s. `new VideoFrame(canvas, { timestamp, duration })` from a 2D canvas
  the frame is put together on.
- **Which H.264: try it for real, through the muxer.** `isConfigSupported` says yes to High and Main in Firefox, and
  Firefox does encode them, but with B-frames: the chunks come out of order and the first is stamped a frame late
  (`key 33333, delta 100000, delta 66666, ...`). mp4-muxer 5 refuses them ("first chunk must have a timestamp of 0",
  then "monotonically increasing"), and since the refusal was thrown inside the encoder's `output`, the count of
  frames back never grew and the film waited forever at frame 13 [measured, Firefox 160, headless and the
  maintainer's]. Chrome gives High in order. So the page encodes four frames of each candidate (High 4.0, High 5.0,
  Main, Constrained Baseline) into a throwaway muxer and takes the first whose chunks all go in: Chrome gets
  `avc1.640028`, Firefox `avc1.42e028` (Baseline has no B-frames). In the film's own `output`, count the chunk
  before giving it to the muxer and keep the muxer's error, so a refusal stops the film with its message.
- **Firefox's description of the stream is wrong; make it from the key frame.** The `decoderConfig.description`
  (avcC) Firefox gives with its first chunk holds an SPS that starts with the NAL header byte twice and differs from
  the SPS inside the frames, and a PPS that differs too. Firefox made the whole film with it (996 frames, 41 MB), and
  Chrome would not play it past the first frames: `PIPELINE_ERROR_DECODE` [measured, Firefox 160]. The key frame
  carries its own SPS and PPS as length-prefixed NALs, so the page builds the avcC from those (version 1, profile,
  compatibility, level, `ff`, `e1`, the SPS, one PPS; four more bytes for High) and gives that to the muxer. Then
  Chrome played Firefox's file to its end. Check a film by playing it in the other browser, not only in the one
  that made it.
- **Testing in Firefox without the person**: `firefox --headless --no-remote -profile <an empty folder> <url>` runs
  the page with WebCodecs; the page posts its report to the local server. A fresh folder for each run: a profile
  still held by the last one makes Firefox quietly do nothing. **Close it when the report is in**: a headless
  Firefox never closes itself, and seven runs left behind were 77 processes and 6.4 GB a day later [the maintainer's
  Task Manager]. Kill the tree of the one started (`taskkill /PID <pid> /T /F`), never every firefox.exe: the
  person's own is among them.
- **Time stepped by hand**: the view has `manual(true)`, `step(dt)`, `draw()`, `size(w, h)`; a frame of the film is a
  fixed step of the view's own time, so a slow machine makes the same film, only slower.

## Making each frame

- Drawn twice as big and made smaller with `imageSmoothingQuality = 'high'`: smooth threads and text-like edges.
  With that, the view's own 4x MSAA is pointless; turned off for the film it took a frame part from 900 to 200 ms
  on a GeForce GT 710 at 3080x2160 [measured].
- Motion blur: each frame is the mean of 4 moments inside its own time, a running mean with `globalAlpha = 1/k` for
  the k-th moment on a 2D canvas.
- A WebGL canvas can be drawn into a 2D canvas right after `render()` in the same task, without
  `preserveDrawingBuffer`.
- The words (the repository, the date, the version, the commit's words, the parts' names where the 3D view puts
  them) are drawn in 2D on top at the film's own size, crisp; the view gives their places (`marks()`).

## Never setTimeout between frames

A tab not looked at gets `setTimeout` about once a second: a film being made while the person reads another tab
crawled at a frame a second [measured]. Give the page its breath with a message to itself (`MessageChannel`), and
wait for the encoder with its `dequeue` event.

## The film's shape

- The first frame is the finished picture (the networks take it as the thumbnail), then it goes back to the start
  and grows, then 2 s held on the name, its address and the page's address.
- A tall film is laid out for its shape, not cut from the wide one.
- **Everything written and the page's mark stay where no player covers them.** On 1080x1920 the strictest published
  and measured margins together: 288 px top (15 %), 672 px bottom (35 %), 65 px left (6 %), 192 px right (10 %)
  [docs: Google's Shorts ad guidance, Meta's Reels ad guidance; the apps publish none for ordinary videos, and
  third-party measurements of TikTok disagree, so the strictest wins]. The picture itself may run under the
  buttons. On 16:9: 5 % in from the sides, the words below a player's title line, nothing in the lowest ~11 % where
  the controls are [reasoned].
- The page's mark in a corner of that safe part, half lit, the name as the page's header writes it [the
  maintainer's wish].

## The encoder's own queue is not a limit

Waiting on `encodeQueueSize` (with the `dequeue` event) kept Chrome's memory flat, but in Firefox the maintainer's
machine went up 20 GB during one film and the film hung near its end [the maintainer, Firefox, KirinDenis/owlos]:
frames of 8 MB each were held past that count. So count the encoded chunks that come back in `output` and keep at
most 12 frames given and not yet back; when none comes back for a second, `flush()`. The MP4 itself is small (25 MB
for 18 s at 12 Mbit/s), so writing it out as it is made would not have helped: the frames waiting to be encoded were
the memory.

First film [measured, Chrome in the pane, GeForce GT 710]: lukeed/clsx, 16:9, 15 s of growing, 546 frames, 456 s to
make, 25.3 MB; first frame the finished tower, the growing captions readable, the end held on the name and the
addresses.
