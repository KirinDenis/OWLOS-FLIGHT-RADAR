// The standard atmosphere (ICAO Doc 7488) for the plane card's instruments (gauges/panel.js). What ADS-B sends is in
// feet and knots on the standard 1013.25 hPa; the instruments turn it into what a crew's own instruments show, in the
// map's units (things.js units).

export const STD = 1013.25;         // hPa at sea level: what every transponder measures its altitude from
export const INHG = 0.02953;        // inches of mercury in a hectopascal
export const MMHG = 0.750062;       // millimetres of mercury in a hectopascal
export const FT = 0.3048;           // metres in a foot
export const KMH = 1.852;           // km/h in a knot
export const MPH = 1.15078;         // mph in a knot
export const MS = 0.00508;          // m/s in a foot a minute
const A0 = 661.4786;                // kt: the speed of sound at sea level, 15 degrees

// the pressure at a pressure altitude: the troposphere's lapse to 36,089 ft, then the stratosphere's even cold
export function pressureAt(ft) {
  if (ft <= 36089.24) {
    return STD * Math.pow(1 - 6.8755856e-6 * ft, 5.2558797);
  }
  return 226.3206 * Math.exp(-4.80634e-5 * (ft - 36089.24));
}

// the standard atmosphere's height of a pressure, counted from ref instead of from 1013.25
function heightOf(p, ref) {
  return 145366.45 * (1 - Math.pow(p / ref, 0.190284));
}

// what an altimeter set to qnh shows for a pressure altitude
export function indicated(pressureAlt, qnh) {
  const p = pressureAt(pressureAlt);
  return pressureAlt + heightOf(p, qnh) - heightOf(p, STD);
}

// the calibrated airspeed (kt) of a Mach number at a pressure altitude, and back: the pitot's impact pressure is
// the same for both
export function casFromMach(m, ft) {
  const p = pressureAt(ft);
  const qc = p * (Math.pow(1 + 0.2 * m * m, 3.5) - 1);
  return A0 * Math.sqrt(5 * (Math.pow(qc / STD + 1, 2 / 7) - 1));
}

export function machFromCas(kt, ft) {
  const p = pressureAt(ft);
  const qc = STD * (Math.pow(1 + 0.2 * (kt / A0) * (kt / A0), 3.5) - 1);
  return Math.sqrt(5 * (Math.pow(qc / p + 1, 2 / 7) - 1));
}

// the speed of sound (kt) in the standard atmosphere's temperature at a height
export function soundAt(ft) {
  const t = ft <= 36089.24 ? 288.15 - 0.0019812 * ft : 216.65;
  return A0 * Math.sqrt(t / 288.15);
}

// the true airspeed (kt) of a Mach number there
export function tasFromMach(m, ft) {
  return m * soundAt(ft);
}
