// the page's own sound: a short click
let audio = null;
export function play(kind, side = 0) {
  audio ??= new AudioContext();
  const tone = audio.createOscillator();
  const level = audio.createGain();
  const pan = audio.createStereoPanner();
  tone.frequency.value = kind === 'click' ? 1900 : 900;
  level.gain.setValueAtTime(0.2, audio.currentTime);
  level.gain.exponentialRampToValueAtTime(0.0001, audio.currentTime + 0.06);
  pan.pan.value = side;
  tone.connect(level).connect(pan).connect(audio.destination);
  tone.start();
  tone.stop(audio.currentTime + 0.07);
}
