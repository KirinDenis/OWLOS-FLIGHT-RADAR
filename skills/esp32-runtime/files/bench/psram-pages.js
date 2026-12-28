// node psram-pages.js NM ELF: what a build that runs its code from the PSRAM takes out of it, in pages of 64 KB
// NM is the chip's nm out of ESP-IDF's tools (xtensa-esp32s3-elf-nm), ELF the application's .elf in its build folder.
// Neither count of pages may grow from one build to the next. The rodata's room left must not be 212 to 219 bytes with
// ESP-IDF 5.5: the board restarts for ever before app_main (references/psram-code-pages.md).
const { execFileSync } = require('child_process');
const [nm, elf] = process.argv.slice(2);
if (!nm || !elf) {
  console.log('node psram-pages.js NM ELF');
  process.exit(2);
}
const PAGE = 65536;
const at = {};
for (const line of execFileSync(nm, [elf], { encoding: 'utf8', maxBuffer: 1 << 28 }).split(/\r?\n/)) {
  const m = line.match(/^([0-9a-f]+) \w (_(?:instruction|rodata)_reserved_(?:start|end))$/);
  if (m) {
    at[m[2]] = parseInt(m[1], 16);
  }
}
let bad = 0;
for (const part of ['_instruction', '_rodata']) {
  const from = at[part + '_reserved_start'], to = at[part + '_reserved_end'];
  if (from === undefined || to === undefined) {
    console.log(part.slice(1), 'not in this ELF: is the code run from the PSRAM?');
    process.exit(2);
  }
  const pages = Math.ceil(to / PAGE) - Math.floor(from / PAGE), left = Math.ceil(to / PAGE) * PAGE - to;
  console.log(`${part.slice(1).padEnd(12)} ${pages} pages, ${left} bytes left in the last`);
  if (part === '_rodata' && left >= 212 && left <= 219) {
    console.log('the rodata ends 212 to 219 bytes before its page: this build restarts for ever on ESP-IDF 5.5');
    bad = 1;
  }
}
process.exit(bad);
