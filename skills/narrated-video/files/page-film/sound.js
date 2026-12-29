// the film's sound from the takes' own logs: the voice, and every sound at the moment its picture shows it.
// node sound.js FILM-FOLDER TAKE ...    finish.sh calls it
//   sounds/<name>.wav    a sound by its name: what the page plays, "key" and "tap" from the director. any rate
//   levels.txt           optional: name|loudness, 1 as the file is ("key|0.5")
// makes mix/voice.wav, mix/effects.wav, mix/captions.txt (start|length|words) and mix/film.json (where each take begins)
const { execFileSync } = require('child_process');
const fs = require('fs');
const path = require('path');
const { lineLength, lineWords } = require('./lines.js');

const RATE = 48000;
const FPS = 30;
const FFMPEG = process.env.FFMPEG || 'ffmpeg';
const folder = path.resolve(process.argv[2]);
const names = process.argv.slice(3);
const inFolder = (...parts) => path.join(folder, ...parts);

// ---- the takes one after another
const takes = [];
const events = [];
let total = 0;
for (const name of names) {
  const told = JSON.parse(fs.readFileSync(inFolder('out', `${name}.json`), 'utf8'));
  const there = fs.readdirSync(inFolder('out', name)).filter((f) => /^\d+\.jpg$/.test(f)).length;
  if (!told.whole || told.every !== 1) {
    throw new Error(`${name} is not a whole take: shoot it again, without EVERY`);
  }
  if (there !== told.pictures) {
    throw new Error(`${name}: ${told.pictures} pictures were taken and ${there} are there: shoot it again`);
  }
  takes.push({ name, at: total, pictures: there });
  for (const e of told.log) {
    if (e.t >= 0) {
      events.push({ ...e, t: total + e.t });
    }
  }
  total += there / FPS;
}

// ---- laying a sound at its time
const samples = Math.ceil(total * RATE);
const voice = new Float32Array(samples);
const left = new Float32Array(samples);
const right = new Float32Array(samples);
const read = new Map();
function wave(file) {
  if (!read.has(file)) {
    const b = execFileSync(FFMPEG, ['-v', 'error', '-i', file, '-ac', '1', '-ar', String(RATE), '-f', 'f32le', '-'], { maxBuffer: 1 << 28 });
    read.set(file, new Float32Array(b.buffer.slice(b.byteOffset, b.byteOffset + b.length - (b.length % 4))));
  }
  return read.get(file);
}
let seed = 1;
function chance() {                                    // the same film gets the same sound every time
  seed = (seed * 1103515245 + 12345) % 2147483648;
  return seed / 2147483648;
}
function lay(file, t, gain, side) {
  const s = wave(file);
  const speed = 0.975 + 0.05 * chance();               // no two clicks quite alike, or a row of them sounds like a machine
  const angle = (Math.max(-1, Math.min(1, side)) + 1) * Math.PI / 4;
  const from = Math.round(t * RATE);
  for (let i = 0; i < s.length / speed - 1 && from + i < samples; i++) {
    const at = i * speed;
    const k = Math.floor(at);
    const v = (s[k] + (s[k + 1] - s[k]) * (at - k)) * gain * Math.SQRT2;
    left[from + i] += v * Math.cos(angle);
    right[from + i] += v * Math.sin(angle);
  }
}

const levels = new Map();
if (fs.existsSync(inFolder('levels.txt'))) {
  for (const line of fs.readFileSync(inFolder('levels.txt'), 'utf8').split(/\r?\n/)) {
    const [name, level] = line.split('|');
    if (name) {
      levels.set(name, Number(level));
    }
  }
}

const captions = [];
const missing = new Set();
let effects = 0;
for (const e of events) {
  if (e.voice) {
    const line = lineLength(folder, e.voice);
    captions.push(`${e.t.toFixed(3)}|${line.seconds.toFixed(3)}|${lineWords(folder, e.voice)}`);
    if (!line.file) {
      missing.add(`voice/${e.voice}.wav`);
      continue;
    }
    const s = wave(line.file);
    const from = Math.round(e.t * RATE);
    if (from + s.length > samples) {
      throw new Error(`the line ${e.voice} is cut by the film's end: hold the last take longer`);
    }
    for (let i = 0; i < s.length; i++) {
      voice[from + i] += s[i];
    }
  } else {
    const file = inFolder('sounds', `${e.sound}.wav`);
    if (!fs.existsSync(file)) {
      missing.add(`sounds/${e.sound}.wav`);
      continue;
    }
    lay(file, e.t, (levels.get(e.sound) ?? 1) * (0.9 + 0.2 * chance()), 0.45 * (e.side ?? 0));
    effects++;
  }
}

// ---- out
function save(file, channels) {
  const size = samples * 4 * channels.length;
  const b = Buffer.alloc(44 + size);
  b.write('RIFF', 0);
  b.writeUInt32LE(36 + size, 4);
  b.write('WAVEfmt ', 8);
  b.writeUInt32LE(16, 16);
  b.writeUInt16LE(3, 20);                              // 32-bit floats
  b.writeUInt16LE(channels.length, 22);
  b.writeUInt32LE(RATE, 24);
  b.writeUInt32LE(RATE * 4 * channels.length, 28);
  b.writeUInt16LE(4 * channels.length, 32);
  b.writeUInt16LE(32, 34);
  b.write('data', 36);
  b.writeUInt32LE(size, 40);
  let at = 44;
  for (let i = 0; i < samples; i++) {
    for (const c of channels) {
      b.writeFloatLE(c[i], at);
      at += 4;
    }
  }
  fs.writeFileSync(file, b);
}
fs.mkdirSync(inFolder('mix'), { recursive: true });
save(inFolder('mix', 'voice.wav'), [voice, voice]);
save(inFolder('mix', 'effects.wav'), [left, right]);
fs.writeFileSync(inFolder('mix', 'captions.txt'), captions.join('\n') + '\n');
fs.writeFileSync(inFolder('mix', 'film.json'), JSON.stringify({ seconds: total, pictures: Math.round(total * FPS), takes }, null, 1));
for (const name of missing) {
  console.log(`no ${name}: silent there`);
}
console.log(`${total.toFixed(2)} s, ${captions.length} lines, ${effects} sounds`);
for (const t of takes) {
  console.log(`  ${Math.floor(t.at / 60)}:${String(Math.floor(t.at % 60)).padStart(2, '0')}  ${t.name}`);
}
