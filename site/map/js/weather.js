// The weather over the map's place, as the radar's WEATHER look has it (core/wx_parse.c, core/wx_alert.c): from
// Open-Meteo, the place rounded to 0.1 degree (some 10 km, as the board rounds its home), now, the day before and
// the next days; and the winds aloft at the five pressures nearest the flight levels the map rings (850 hPa near
// FL050 .. 200 hPa near FL390). Its words and its warnings are the board's:
//   the sky in eight words from the WMO code; STORM when a gust in the next 12 hours reaches 75 km/h (amber) or 100
//   (red), THUNDER when there will be; PRESSURE FALLING or RISING by 6 hPa (amber) or 10 (red) in the next 12 hours.
// ?wx=storm|rain|snow|fog|clear lays a made-up sky over the real one, so the page can show each.

const LEVELS = [850, 700, 500, 300, 200];                // hPa, the rings' FL050, FL100, FL200, FL300, FL400
const KINDS = ['CLEAR', 'PARTLY CLOUDY', 'CLOUDY', 'FOG', 'DRIZZLE', 'RAIN', 'SNOW', 'THUNDER'];
export const KIND = { CLEAR: 0, PARTLY: 1, CLOUDY: 2, FOG: 3, DRIZZLE: 4, RAIN: 5, SNOW: 6, STORM: 7 };
const AHEAD = 12;                                        // hours a warning looks ahead

// the board's eight skies from the WMO code (wx_parse.c kind_of)
export function kindOf(c) {
  if (c == null || Number.isNaN(c)) {
    return KIND.CLOUDY;
  }
  if (c <= 1) {
    return KIND.CLEAR;
  }
  if (c === 2) {
    return KIND.PARTLY;
  }
  if (c === 3) {
    return KIND.CLOUDY;
  }
  if (c === 45 || c === 48) {
    return KIND.FOG;
  }
  if (c >= 51 && c <= 57) {
    return KIND.DRIZZLE;
  }
  if ((c >= 61 && c <= 67) || (c >= 80 && c <= 82)) {
    return KIND.RAIN;
  }
  if ((c >= 71 && c <= 77) || c === 85 || c === 86) {
    return KIND.SNOW;
  }
  if (c >= 95) {
    return KIND.STORM;
  }
  return KIND.CLOUDY;
}
export const kindName = (k) => KINDS[k] ?? 'CLOUDY';

function url(lat, lon) {
  const aloft = LEVELS.flatMap((p) => [`wind_speed_${p}hPa`, `wind_direction_${p}hPa`]).join(',');
  const now = 'temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,cloud_cover_low,cloud_cover_mid,cloud_cover_high,'
    + 'pressure_msl,wind_speed_10m,wind_direction_10m,wind_gusts_10m,precipitation,snowfall,visibility,is_day';
  const hourly = `temperature_2m,cloud_cover,precipitation,pressure_msl,weather_code,wind_speed_10m,wind_gusts_10m,wind_direction_10m,${aloft}`;
  return `https://api.open-meteo.com/v1/forecast?latitude=${lat.toFixed(1)}&longitude=${lon.toFixed(1)}&current=${now}`
    + `&hourly=${hourly}&daily=weather_code,temperature_2m_max,temperature_2m_min&past_days=1&forecast_days=4`
    + '&timezone=auto&wind_speed_unit=kn';
}

// the weather now and round now, in kt, hPa, C, m; times as the place's clock (minutes of its day) and in ms
export async function fetchWeather(lat, lon) {
  const r = await fetch(url(lat, lon));
  if (!r.ok) {
    throw new Error(`Open-Meteo ${r.status}`);
  }
  const j = await r.json();
  const c = j.current, h = j.hourly, off = j.utc_offset_seconds * 1000;
  const t = h.time.map((s) => Date.parse(`${s}:00Z`) - off);   // the hours in ms (UTC)
  const nowMs = Date.parse(`${c.time}:00Z`) - off;
  let i0 = t.findIndex((x) => x > nowMs) - 1;               // the hour now is in
  if (i0 < 0) {
    i0 = 0;
  }
  const w = {
    lat,
    lon,
    at: Date.now(),
    said: nowMs,
    off,
    temp: c.temperature_2m,
    feels: c.apparent_temperature,
    humidity: c.relative_humidity_2m,
    code: c.weather_code,
    kind: kindOf(c.weather_code),
    clouds: [c.cloud_cover_low, c.cloud_cover_mid, c.cloud_cover_high].map((x) => (x ?? 0) / 100),
    hpa: c.pressure_msl,
    wind: c.wind_speed_10m,
    from: c.wind_direction_10m,
    gust: c.wind_gusts_10m,
    rain: c.precipitation,                               // mm in the last quarter hour, as Open-Meteo gives it now
    snow: c.snowfall,
    vis: c.visibility,
    day: !!c.is_day,
    aloft: LEVELS.map((p) => ({ hpa: p, kt: h[`wind_speed_${p}hPa`][i0] ?? 0, from: h[`wind_direction_${p}hPa`][i0] ?? 0 })),
    hours: t.map((ms, i) => ({
      ms, hpa: h.pressure_msl[i], kind: kindOf(h.weather_code[i]), gust: h.wind_gusts_10m[i], from: h.wind_direction_10m[i],
      temp: h.temperature_2m[i], cloud: h.cloud_cover[i] ?? 0, rain: h.precipitation[i] ?? 0, wind: h.wind_speed_10m[i] ?? 0,
    })),
    i0,
    days: j.daily.time.map((d, i) => ({ date: d, kind: kindOf(j.daily.weather_code[i]), hi: j.daily.temperature_2m_max[i], lo: j.daily.temperature_2m_min[i] }))
      .filter((d) => d.date > c.time.slice(0, 10)).slice(0, 3),
  };
  return w;
}

// a made-up sky over the real one (?wx=), so each can be seen: the winds aloft and the clock stay the real ones
export function staged(w, kind) {
  const s = structuredClone(w);
  const ahead = (f) => {
    for (const x of s.hours.slice(s.i0)) {
      f(x, (x.ms - s.said) / 3600000);
    }
  };
  if (kind === 'storm') {
    Object.assign(s, { code: 95, kind: KIND.STORM, clouds: [0.9, 0.85, 0.6], wind: 28, gust: 58, from: 230, rain: 2.5, snow: 0, vis: 6000 });
    ahead((x, hr) => {
      x.hpa = s.hpa - Math.min(11, Math.max(0, hr) * 1.6);
      x.kind = hr < 5 ? KIND.STORM : KIND.RAIN;
      x.gust = hr < 3 ? 58 : 35;
      x.cloud = 95;
      x.rain = hr < 5 ? 4 : hr < 9 ? 1.2 : 0;
      x.wind = hr < 3 ? 28 : 18;
    });
  } else if (kind === 'rain') {
    Object.assign(s, { code: 63, kind: KIND.RAIN, clouds: [1, 0.7, 0.4], rain: 1.2, snow: 0, wind: 14, gust: 24, vis: 9000 });
  } else if (kind === 'snow') {
    Object.assign(s, { code: 73, kind: KIND.SNOW, clouds: [1, 0.8, 0.3], temp: -3, feels: -8, rain: 0, snow: 0.6, wind: 9, gust: 18, vis: 3000 });
  } else if (kind === 'fog') {
    Object.assign(s, { code: 45, kind: KIND.FOG, clouds: [1, 0.2, 0], rain: 0, snow: 0, wind: 3, gust: 6, vis: 500 });
  } else if (kind === 'clear') {
    Object.assign(s, { code: 0, kind: KIND.CLEAR, clouds: [0, 0, 0.1], rain: 0, snow: 0, wind: 6, gust: 10, vis: 30000 });
  }
  if (kind !== 'storm') {                                // a quiet sky's hours are quiet too: no storm the real ones bring
    ahead((x, hr) => {
      x.hpa = s.hpa + Math.max(0, hr) * 0.15;
      x.kind = s.kind;
      x.gust = s.gust;
      x.wind = s.wind;
      x.cloud = kind === 'clear' ? 0 : kind === 'fog' ? 100 : 90;
      x.rain = kind === 'rain' ? (hr < 8 ? 1.5 : 0.4) : kind === 'snow' ? 0.6 : 0;
      if (kind === 'snow') {
        x.temp = s.temp - 2 * Math.sin(Math.max(0, hr) / 24 * Math.PI);
      }
    });
  }
  s.days.forEach((d, i) => {                             // and the next days go on from it
    d.kind = s.kind;
    if (kind === 'snow') {
      d.hi = s.temp + 1 - i;
      d.lo = s.temp - 6 - i;
    }
  });
  return s;
}

// the warnings, as the board's (wx_alert.c): [{ level 1 amber | 2 red, head, detail }]
export function warnings(w, u) {
  const out = [];
  const ahead = w.hours.slice(w.i0, w.i0 + AHEAD + 1);
  let gust = w.gust, at = w.said, thunder = w.kind === KIND.STORM ? w.said : null;
  for (const x of ahead) {
    if (x.gust > gust) {
      gust = x.gust;
      at = x.ms;
    }
    if (thunder === null && x.kind === KIND.STORM) {
      thunder = x.ms;
    }
  }
  const kmh = gust * 1.852;
  let level = kmh >= 100 ? 2 : kmh >= 75 ? 1 : 0, isThunder = false;
  if (!level && thunder !== null) {
    level = 1;
    at = thunder;
    isThunder = true;
  }
  if (level) {
    const soon = at - w.said < 3600000;
    out.push({ level, head: `${isThunder ? 'THUNDER' : 'STORM'} ${soon ? 'NOW' : 'AHEAD'}`, detail: isThunder ? `FROM ${clock(w, at)}` : `GUSTS ${u.speed(gust)} AT ${clock(w, at)}` });
  }
  let worst = 0, when = w.said;
  for (const x of ahead.slice(1)) {
    const d = x.hpa - w.hpa;
    if (Math.abs(d) > Math.abs(worst)) {
      worst = d;
      when = x.ms;
    }
  }
  const size = Math.abs(worst);
  if (size >= 6) {
    out.push({ level: size >= 10 ? 2 : 1, head: worst < 0 ? 'PRESSURE FALLING' : 'PRESSURE RISING', detail: `${u.pressDelta(worst)} BY ${clock(w, when)}`, pressure: true });
  }
  return out;
}

// the place's own clock at ms, hh:mm
export function clock(w, ms) {
  const d = new Date(ms + w.off);
  return `${String(d.getUTCHours()).padStart(2, '0')}:${String(d.getUTCMinutes()).padStart(2, '0')}`;
}

// where the pressure goes in the next 12 hours: the biggest change and when; and what it was a day ago
export function pressureWay(w) {
  let to = w.hpa, at = w.said;
  for (const x of w.hours.slice(w.i0 + 1, w.i0 + AHEAD + 1)) {
    if (Math.abs(x.hpa - w.hpa) > Math.abs(to - w.hpa)) {
      to = x.hpa;
      at = x.ms;
    }
  }
  const ago = w.hours[Math.max(0, w.i0 - 24)]?.hpa ?? null;
  return { to, at, ago };
}

// the next 24 hours' winds by the eighth of the compass they blow from: [{ n, gust }] x 8
export function rose(w) {
  const r = Array.from({ length: 8 }, () => ({ n: 0, gust: 0 }));
  for (const x of w.hours.slice(w.i0, w.i0 + 24)) {
    const s = Math.round(x.from / 45) % 8;
    r[s].n++;
    r[s].gust = Math.max(r[s].gust, x.gust);
  }
  return r;
}

export const COMPASS = ['N', 'NE', 'E', 'SE', 'S', 'SW', 'W', 'NW'];
export const compass8 = (deg) => COMPASS[Math.round(deg / 45) % 8];
