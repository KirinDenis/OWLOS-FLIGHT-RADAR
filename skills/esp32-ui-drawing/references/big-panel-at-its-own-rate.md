# A big RGB panel redrawn at its own rate

How a radar's round scope of 480 x 480 came to be drawn anew 34 times a second on an ESP32-S3 with an 800x480 RGB panel,
every picture on time, with an afterglow that fades by itself, planes, labels and a side panel of moving instruments.
The panel's own rate is 34.1 pictures a second there, so nothing faster can be shown.

How sure: (M) measured on a Waveshare ESP32-S3-Touch-LCD-7 unless another word stands. The renderer in strips for the
small SPI screens is another thing: frame-and-speed.md.

## What made it fast, in the order it mattered

1. **Write strips by DMA, not the frame by the processor** (M). The frame lies in the PSRAM; each write goes through the
   cache, which first reads the line it is about to write over. Four rows are drawn into a strip in the internal RAM and
   sent by a memory-to-memory GDMA channel, one channel a core: 17 to 19 pictures a second became 34. The bus side of
   it: `esp32-lcd-touch`, bus-rgb.md.
2. **Work the light out on nodes** (M). Only every other pixel of every other row is worked out, the ones between are
   their mean. On the glass it looks the same, and it is a quarter of the work.
3. **Two cores, one list of bands** (M). Bands of 16 rows, the middle ones first (they are the heaviest), each core
   takes the next. No fixed halves: one core also carries the panel's interrupts. 20 to 23 ms a core of the 29.3 there
   are.
4. **Tables by what the inner loop reads together** (M). All that depends on the beam's angle in one record of 8 bytes;
   the bearings in a pass of their own, so the loop fits the registers. Tables in the internal RAM where there is room.
5. **What stands still is drawn once** (M). Faces of instruments, frames, words: into a kept picture, laid on in pieces.
6. **What moves is worked out once a frame, not once a band** (M). A layer drawn in 28 bands had each of its 48 ships'
   places and a hill test worked out in every band: 6 to 7 pictures a second. Worked out once into a table, each mark
   then drawn only in the bands it touches: 13 to 15, not a pixel different.

What did not help (M): a 64 KB data cache, writing the cache back row by row, the pace set by a fixed margin.

## Every picture whole, every frame complete

Three frames are shown in turn. Three faults came from that, and none of them shows in "pictures a second" or "late":

- A frame that got only the changes there was time for: old and new pieces take turns on the glass, the needles tremble.
  **Each picture takes all changes of its own frame** before it is shown: cells of 32 x 8 px with a counter each (M).
- A frame drawn while it is on the glass, because two sides count the frames differently (M).
- The panel's own fill kept waiting by your copies: bands of an older picture (M).

So measure four numbers, not one: pictures late, fills late, pictures drawn into the shown frame, cells that go A, B, A.
All at 0 is a clean glass.

A picture that takes longer once (a new map, a page turned) is **not** made in the frame's time: it is made at half pace
beside it and shown whole. A step that redraws all three frames at once must be told to the pacer, or it takes them for
late pictures and holds the whole thing at half rate for good (M).

## A map that turns

- Decode the map **once, north up**, bigger than the glass, and turn it as it is read (M).
- The nodes read a small map of their own (256 x 256, a cell a node). Reading the big one turned was 17 pictures a
  second, all of it cache misses (M).
- For the sharp map, tiles in the PSRAM of the cache line's size (64 bytes: 8 x 8) and an **odd number of them across**,
  or at some angles neighbouring rows fall on the same cache lines and a picture takes 64 ms (M).
- A new range shows at once with the old map scaled; the sharp one comes 1.5 to 3.6 s later from tasks behind (M).
- Turning costs: 45 degrees a second ran at 34, a star chart of 680 marks at 23. That was left so: nobody turns it for
  long.

## Loops on the ESP32-S3

- `fminf`, `fmaxf` and `floorf` are real function calls and a float divide is a routine: never in a pixel loop (M).
  Whole numbers, fixed point and tables. `sqrtf` is inline.
- No bound test a pixel: split the loop at the edges and run the middle without one.
- What must stay the same, prove on the PC: render before and after, compare every pixel, say how far apart (0, or
  "within one step of RGB565").
- Count cycles by a wrapper that prints every tenth frame, all its lines marked with one word, and take it out again:
  search for the word before the build that goes on the board.

## Two cores and a static

A drawing **never writes a static**. Two strips are drawn at once; a page that set its colour ramp in a static for its
own strip gave the other core's strip the wrong one, and the shades rippled on the glass while the PC and the web twin,
with one core, were clean (M). What a strip needs is set in the frame step or comes as an argument.

## Memory

The lens, its maps and its tables leave little: 41 KB of internal RAM free and 32 at the least with the radar up (M).
Give the start screen's pictures back when an app opens and make them again on the way home (0.4 to 0.7 s). Unpack map
tiles **inside** the buffer of the new map instead of one of their own. When something does not open for want of memory,
go back to the start screen and say so there for 5 s. And count the code's own pages: `esp32-runtime`,
psram-code-pages.md.

## A tube's light, as people liked it

Chosen by eye on the glass over many rounds (one owner's verdicts):

- **Afterglow in seconds, not degrees**: 1.0, 2.0 or 2.2 s by the look. At the slow beam a tail of 100 degrees, at the
  fast one more than a turn; so the fast beam has half of it, or the whole lens glows.
- The beam goes round in 2, 4 or 8 s, the person's choice.
- **Labels never jump.** Only the echo waits for the beam. A label glides with its plane a pixel at a time, changes
  sides slowly, comes and goes softly. Labels that moved with each pass of the beam spoiled the calm.
- **What stands beside the scope is never brighter than it.** White words and planes at the side drew the eye off the
  lens; pressed down to the lamp's own colour the page became one thing.
- Another plane picked: its height and heading stand **at once**. Eased, the long hand of the altimeter whirls through
  many turns.
- The chosen answer of a setting has a small lit bar under its word, not a lit face.
- A range ring, a bearing line: painted by the beam in the tube look, steady in the digital one.
- The whole thing upside down for a board mounted the other way: draw as before, turn the place each pixel is written
  to. 1 ms.
