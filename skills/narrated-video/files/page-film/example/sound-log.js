// in the film this stands in place of the site's sound.js (film.json, "replace"): each sound is written down with its
// time, and the mix lays the real one there
export function play(kind, side = 0) {
  window.filmSound(kind, side);
}
