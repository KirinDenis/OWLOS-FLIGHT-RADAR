// a line of the voice: its words from script.txt (id|caption|spoken words), its length from voice/<id>.wav. with no
// WAV yet the length is guessed from its letters, so takes can be tried before the voice is made
const fs = require('fs');
const path = require('path');

function table(folder, name) {
  const file = path.join(folder, name);
  const rows = new Map();
  if (fs.existsSync(file)) {
    for (const line of fs.readFileSync(file, 'utf8').split(/\r?\n/)) {
      const cells = line.split('|');
      if (cells[0]) {
        rows.set(cells[0], cells[cells.length - 1]);
      }
    }
  }
  return rows;
}

function wavSeconds(file) {
  const b = fs.readFileSync(file);
  let at = 12;
  let bytesPerSecond = 0;
  while (at + 8 <= b.length) {
    const id = b.toString('latin1', at, at + 4);
    const size = b.readUInt32LE(at + 4);
    if (id === 'fmt ') {
      bytesPerSecond = b.readUInt32LE(at + 16);
    } else if (id === 'data') {
      return Math.min(size, b.length - at - 8) / bytesPerSecond;
    }
    at += 8 + size + (size % 2);
  }
  throw new Error(`${file} is not a WAV`);
}

function lineLength(folder, id) {
  const spoken = table(folder, 'script.txt').get(id);
  if (spoken === undefined) {
    throw new Error(`no line ${id} in script.txt`);
  }
  const file = path.join(folder, 'voice', `${id}.wav`);
  if (fs.existsSync(file)) {
    return { seconds: wavSeconds(file), file };
  }
  return { seconds: 0.4 + spoken.length / 16, file: null };
}

// the words as the captions write them: subs.txt, or the spoken ones
function lineWords(folder, id) {
  return table(folder, 'subs.txt').get(id) ?? table(folder, 'script.txt').get(id);
}

module.exports = { lineLength, lineWords };
