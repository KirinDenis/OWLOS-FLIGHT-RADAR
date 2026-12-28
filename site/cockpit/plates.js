// Where the plates lie round a board's picture, millimetres (deck.js says why so), and what the page needs to know of them.
export const W = 461;
export const PLATES = {
  says: { x: 0, y: 0, w: 88, h: 165 },                 // what the board says
  stand: { x: 88, y: 0, w: 285, h: 165 },              // the board itself, no plate under it
  hands: { x: 373, y: 0, w: 88, h: 165 },              // what is used every day
  pick: { x: 0, y: 165, w: W, h: 25.7 },               // which panel is in the bay, the search, the way back
  bay: { x: 0, y: 190.7, w: W, h: 109 },               // the bay: one of seven
};
export const HIGH = PLATES.bay.y + PLATES.bay.h;
export const FIND = { x: 306, y: 171.3, w: 112, h: 13 };   // the search's field, on the row of keys
