// The made-up ships of New York's harbour, the 0.18 beta film's harbour, word for word: name,
// destination, flag, AIS type, nav status (0 under way, 1 at anchor, 8 sailing), knots, course, length, beam,
// draught, where. Only for the harbour: a made-up fleet anywhere else would sit on the land.
export const HARBOUR = [
  ['SNOWY OWL', 'NEWARK', 'LR', 70, 0, 9.4, 2.0, 299, 40, 11.8, 40.6420, -74.0475],
  ['BARN OWL', 'ALBANY', 'MH', 80, 0, 8.1, 18.0, 183, 32, 9.9, 40.6745, -74.0400],
  ['OWL EXPRESS', 'ST GEORGE', 'US', 60, 0, 15.2, 218.0, 95, 21, 4.1, 40.6780, -74.0345],
  ['HARBOR LARK', 'WHITEHALL', 'US', 60, 0, 14.8, 38.0, 95, 21, 4.1, 40.6590, -74.0560],
  ['EAGLE OWL', '', 'US', 52, 0, 6.3, 95.0, 32, 11, 4.4, 40.6610, -74.0460],
  ['LITTLE OWL', '', 'US', 52, 0, 5.1, 280.0, 28, 10, 4.0, 40.6508, -74.0770],
  ['GREAT GREY', 'ANCHORAGE', 'PA', 80, 1, 0.0, 170.0, 228, 32, 12.1, 40.6570, -74.0350],
  ['OWL STAR', 'ANCHORAGE', 'MT', 70, 1, 0.0, 165.0, 190, 30, 9.2, 40.6495, -74.0372],
  ['NORTHERN HAWK', 'ANCHORAGE', 'SG', 70, 1, 0.1, 172.0, 170, 27, 8.6, 40.6655, -74.0302],
  ['TAWNY', '', 'US', 36, 8, 5.4, 320.0, 14, 4, 1.9, 40.6855, -74.0325],
  ['WHITE GULL', '', 'US', 36, 8, 4.7, 130.0, 12, 4, 1.8, 40.6810, -74.0480],
  ['OWL SPIRIT', 'WALL ST', 'US', 40, 0, 23.0, 40.0, 42, 11, 1.9, 40.6910, -74.0255],
  ['RIVER WREN', 'HOBOKEN', 'US', 60, 0, 11.0, 12.0, 26, 8, 1.6, 40.7090, -74.0225],
  ['PILOT OWL', '', 'US', 50, 0, 15.5, 185.0, 18, 5, 1.6, 40.6530, -74.0505],
  ['MARSH HARRIER', 'PT ELIZABETH', 'HK', 70, 0, 6.0, 262.0, 260, 32, 10.8, 40.6487, -74.0850],
  ['COOPERS', 'RED HOOK', 'BS', 70, 0, 3.2, 60.0, 148, 23, 7.7, 40.6735, -74.0265],
  ['SAW WHET', '', 'US', 52, 0, 7.0, 200.0, 30, 10, 4.3, 40.6990, -74.0265],
  ['CITY HERON', 'LIBERTY IS', 'US', 60, 0, 8.8, 235.0, 34, 9, 2.0, 40.6935, -74.0325],
  ['BURROWING', '', 'US', 31, 0, 4.8, 10.0, 25, 9, 3.5, 40.6675, -74.0530],
  ['OLD SCREECH', 'YONKERS', 'US', 80, 0, 7.4, 15.0, 120, 20, 5.8, 40.7200, -74.0195],
  ['FERRY SWIFT', 'PIER 11', 'US', 40, 0, 21.0, 62.0, 28, 9, 1.5, 40.7010, -74.0075],
  ['BAY TERN', 'BAY RIDGE', 'US', 40, 0, 19.5, 205.0, 28, 9, 1.5, 40.6440, -74.0385],
  ['LONG EARED', 'SEA', 'NO', 70, 0, 10.1, 180.0, 212, 32, 10.2, 40.6365, -74.0490],
  ['HALCYON', '', 'US', 37, 0, 5.9, 300.0, 16, 5, 1.7, 40.6720, -74.0590],
].map(([name, dest, flag, type, nav, sog, cog, len, beam, draught, lat, lon]) => ({ name, dest, flag, type, nav, sog, cog, len, beam, draught, lat, lon }));

// what an AIS type number is, in a word
export function shipKind(type) {
  if (type >= 70 && type <= 79) {
    return 'CARGO';
  }
  if (type >= 80 && type <= 89) {
    return 'TANKER';
  }
  if (type >= 60 && type <= 69) {
    return 'PASSENGER';
  }
  if (type === 52 || type === 31 || type === 32) {
    return 'TUG';
  }
  if (type === 50) {
    return 'PILOT';
  }
  if (type === 36) {
    return 'SAILING';
  }
  if (type === 37) {
    return 'PLEASURE';
  }
  if (type === 40) {
    return 'FAST CRAFT';
  }
  return 'VESSEL';
}
