// The weather's HUD over the map, after the radar's WEATHER column (core/ui_weather.c wx_hud): the sky in
// words, now's rows (their names dim, their values bright), the warnings in their boxes, the barometer and the wind's
// rose side by side, the next days. SVG and HTML here; the numbers in the visitor's units (things.js units()).
import { kindName, KIND, warnings, pressureWay, rose, clock, compass8 } from './weather.js';

const WDAY = ['SUN', 'MON', 'TUE', 'WED', 'THU', 'FRI', 'SAT'];
const FOCUS = '#5ce1ff', DIM = '#7f95ad', AMBER = '#ffb848', RED = '#ff6070', RAIN = '#4da6ff', SUN = '#ffcd50';
const esc = (s) => String(s).replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));

// the window's words under the dial, for w in the units u: the sky said, now's numbers (their names dim, their values
// bright), the warnings in their boxes, the barometer and the wind's rose side by side, the next days, the source
export function hudHtml(w, u) {
  const way = pressureWay(w), warn = warnings(w, u);
  const pw = warn.find((x) => x.pressure);
  const d = way.to - w.hpa, arrow = d <= -2 ? '\u2198\uFE0E' : d >= 2 ? '\u2197\uFE0E' : '';   // FE0E: as text, never a coloured emoji
  const gust = w.gust >= w.wind + 5 ? `-${u.windNum(w.gust)}` : '';
  const cells = [
    ['FEELS LIKE', u.temp(w.feels)],
    ['HUMIDITY', `${Math.round(w.humidity)}%`],
    [`WIND ${u.windUnit}`, `${compass8(w.from)} ${u.windNum(w.wind)}${gust}`, w.gust * 1.852 >= 75 ? AMBER : null],
    [`PRESSURE ${u.pressUnit}`, `${arrow}${u.press(w.hpa)}`, pw ? (pw.level > 1 ? RED : AMBER) : null],
    ['CLOUDS % L M H', `${Math.round(w.clouds[0] * 100)} ${Math.round(w.clouds[1] * 100)} ${Math.round(w.clouds[2] * 100)}`],
    ['VISIBILITY', u.vis(w.vis), w.vis < 1000 ? AMBER : null],
  ];
  const days = w.days.map((x) => {
    const wd = WDAY[new Date(`${x.date}T12:00:00Z`).getUTCDay()];
    return `<div class="day"><span>${wd}</span>${icon(x.kind, 18)}<b>${u.temp(x.hi)}</b><em>${u.temp(x.lo)}</em></div>`;   // in a row, three columns
  }).join('');
  return `
    <div class="cells">${cells.map(([k, v, c]) => `<div><i>${k}</i><b${c ? ` style="color: ${c}"` : ''}>${v}</b></div>`).join('')}</div>
    ${warn.map((x) => `<div class="warn ${x.level > 1 ? 'red' : ''}"><b>${esc(x.head)}</b><span>${esc(x.detail)}</span></div>`).join('')}
    <div class="inst">${baro(w, u, way, pw)}${windRose(w, u)}</div>
    <div class="days">${days}</div>
    <div class="wxsrc">WEATHER BY <a href="https://open-meteo.com/" target="_blank" rel="noopener">OPEN-METEO.COM</a>, ${clock(w, w.said)}</div>`;
}

// the folded panel's one line
export function hudLine(w, u) {
  return `${icon(w.kind, 16, !w.day)}<b>${u.temp(w.temp)}</b> ${kindName(w.kind)} <span>${compass8(w.from)} ${u.windNum(w.wind)} ${u.windUnit}</span>`;
}

/* the barometer, as the board's: a half dial, its scale fixed (960..1060 hPa), a band outside the arc from a storm's
 * dim to a fair day's bright, the needle now, the thin hand a day ago, a mark outside where the next 12 hours take it;
 * under the hub the value and by how much and when */
function baro(w, u, way, pw) {
  const cx = 60, cy = 50, r = 34, lo = 960, span = 100;
  const ang = (hpa) => Math.PI * (1 - Math.max(0, Math.min(1, (hpa - lo) / span)));
  const pt = (a, rr) => `${(cx + Math.cos(a) * rr).toFixed(1)} ${(cy - Math.sin(a) * rr).toFixed(1)}`;
  let band = '';
  for (let i = 0; i < 20; i++) {                         // the band in twenty steps, dim to bright
    const a0 = Math.PI * (1 - i / 20), a1 = Math.PI * (1 - (i + 1) / 20), f = i / 19;
    band += `<path d="M${pt(a0, r + 2)} A${r + 2} ${r + 2} 0 0 1 ${pt(a1, r + 2)}" stroke="${mix('#1d3a5c', FOCUS, f)}" stroke-width="5" fill="none"/>`;
  }
  let ticks = '';
  for (let k = 0; k <= 10; k++) {
    const a = Math.PI * (1 - k / 10), l = k % 5 ? 3 : 6;
    ticks += `<line x1="${pt(a, r - l).split(' ')[0]}" y1="${pt(a, r - l).split(' ')[1]}" x2="${pt(a, r).split(' ')[0]}" y2="${pt(a, r).split(' ')[1]}" stroke="${DIM}" stroke-width="${k % 5 ? 1 : 1.4}"/>`;
  }
  const mc = pw ? (pw.level > 1 ? RED : AMBER) : FOCUS;
  const ta = ang(way.to), tip = pt(ta, r + 4.5), b1 = pt(ta + 0.09, r + 11), b2 = pt(ta - 0.09, r + 11);
  const na = ang(w.hpa), needle = pt(na, r - 4);
  const ago = way.ago != null ? `<line x1="${cx}" y1="${cy}" x2="${pt(ang(way.ago), r - 7).split(' ')[0]}" y2="${pt(ang(way.ago), r - 7).split(' ')[1]}" stroke="${DIM}" stroke-width="1.2"/>` : '';
  const dp = way.to - w.hpa;
  const said = Math.abs(dp) >= 1 ? `${u.pressDelta(dp)} BY ${clock(w, way.at)}` : 'STEADY';
  return `<svg class="baro" viewBox="0 0 120 92" aria-label="The barometer">
    ${band}${ticks}${ago}
    <polygon points="${tip} ${b1} ${b2}" fill="${mc}"/>
    <line x1="${cx}" y1="${cy}" x2="${needle.split(' ')[0]}" y2="${needle.split(' ')[1]}" stroke="${FOCUS}" stroke-width="5" opacity="0.2"/>
    <line x1="${cx}" y1="${cy}" x2="${needle.split(' ')[0]}" y2="${needle.split(' ')[1]}" stroke="${FOCUS}" stroke-width="1.8"/>
    <circle cx="${cx}" cy="${cy}" r="3" fill="${FOCUS}"/>
    <text x="${cx}" y="${cy + 18}" text-anchor="middle" class="v" fill="${pw ? mc : FOCUS}">${u.press(w.hpa)}<tspan class="u" dx="3">${u.pressUnit}</tspan></text>
    <text x="${cx}" y="${cy + 31}" text-anchor="middle" class="s" fill="${pw ? mc : DIM}">${said}</text>
  </svg>`;
}

/* the wind's rose: a petal an eighth of the compass the next 24 hours blow from, as long as their share, amber where
 * the gusts would warn; the needle the way it blows now; north a mark on the ring */
function windRose(w, u) {
  const cx = 38, cy = 38, r = 24, pet = rose(w), most = Math.max(1, ...pet.map((p) => p.n));
  let petals = '';
  pet.forEach((p, s) => {
    if (!p.n) {
      return;
    }
    const a = s * 45 * Math.PI / 180, len = (r - 2) * p.n / most;
    const q = [[cx, cy], [cx + Math.sin(a - 0.3) * len, cy - Math.cos(a - 0.3) * len], [cx + Math.sin(a) * len * 1.05, cy - Math.cos(a) * len * 1.05], [cx + Math.sin(a + 0.3) * len, cy - Math.cos(a + 0.3) * len]];
    const col = p.gust * 1.852 >= 75 ? AMBER : '#3fa9d8';
    petals += `<polygon points="${q.map((x) => x.map((v) => v.toFixed(1)).join(' ')).join(' ')}" fill="${col}" opacity="0.6"/>`;
  });
  const to = (w.from + 180) * Math.PI / 180, dx = Math.sin(to), dy = -Math.cos(to);
  const x0 = cx - dx * (r - 5), y0 = cy - dy * (r - 5), x1 = cx + dx * (r - 6), y1 = cy + dy * (r - 6);
  const hx = cx + dx * (r - 2), hy = cy + dy * (r - 2), bx = cx + dx * (r - 8), by = cy + dy * (r - 8);
  const gust = w.gust >= w.wind + 5 ? `-${u.windNum(w.gust)}` : '';
  return `<svg class="rose" viewBox="0 0 76 92" aria-label="The wind">
    ${petals}
    <circle cx="${cx}" cy="${cy}" r="${r}" fill="none" stroke="${DIM}" stroke-width="1"/>
    <polygon points="${cx} ${cy - r - 1} ${cx - 3.5} ${cy - r + 5.5} ${cx + 3.5} ${cy - r + 5.5}" fill="${FOCUS}"/>
    <line x1="${x0.toFixed(1)}" y1="${y0.toFixed(1)}" x2="${x1.toFixed(1)}" y2="${y1.toFixed(1)}" stroke="${FOCUS}" stroke-width="1.8"/>
    <polygon points="${hx.toFixed(1)} ${hy.toFixed(1)} ${(bx - dy * 3.5).toFixed(1)} ${(by + dx * 3.5).toFixed(1)} ${(bx + dy * 3.5).toFixed(1)} ${(by - dx * 3.5).toFixed(1)}" fill="${FOCUS}"/>
    <circle cx="${cx}" cy="${cy}" r="2.4" fill="${FOCUS}"/>
    <text x="${cx}" y="${cy + r + 16}" text-anchor="middle" class="v" fill="${w.gust * 1.852 >= 75 ? AMBER : FOCUS}">${compass8(w.from)} ${u.windNum(w.wind)}${gust}</text>
    <text x="${cx}" y="${cy + r + 28}" text-anchor="middle" class="s" fill="${DIM}">${u.windUnit}</text>
  </svg>`;
}

// the sky's picture, small: the sun (or the moon by night), a cloud, rain, snow, a bolt, fog
export function icon(kind, size, night = false) {
  const cloud = (dx, dy, k, fill) => `<path transform="translate(${dx} ${dy}) scale(${k})" d="M6 16h12a4 4 0 0 0 0-8 6 6 0 0 0-11.3-1.5A4.5 4.5 0 0 0 6 16z" fill="${fill}" stroke="#cfe6f5" stroke-width="${1.1 / k}"/>`;
  const sun = (x, y, r) => (night
    ? `<path d="M${x + r * 0.4} ${y - r} a${r} ${r} 0 1 0 ${r * 0.6} ${r * 1.6} a${r * 0.8} ${r * 0.8} 0 1 1 ${-r * 0.6} ${-r * 1.6}z" fill="#dfe8f5"/>`
    : `<circle cx="${x}" cy="${y}" r="${r}" fill="${SUN}"/>${[0, 45, 90, 135, 180, 225, 270, 315].map((a) => {
      const c = Math.cos(a * Math.PI / 180), s = Math.sin(a * Math.PI / 180);
      return `<line x1="${x + c * (r + 1.5)}" y1="${y + s * (r + 1.5)}" x2="${x + c * (r + 3.5)}" y2="${y + s * (r + 3.5)}" stroke="${SUN}" stroke-width="1.2"/>`;
    }).join('')}`);
  let body;
  if (kind === KIND.CLEAR) {
    body = sun(12, 12, 5);
  } else if (kind === KIND.PARTLY) {
    body = sun(9, 8, 4) + cloud(2, 4, 0.85, '#0b1a33');
  } else if (kind === KIND.FOG) {
    body = [9, 13, 17].map((y, i) => `<line x1="${3 + i}" y1="${y}" x2="${21 - i}" y2="${y}" stroke="#cfe6f5" stroke-width="1.6" stroke-linecap="round"/>`).join('');
  } else {
    body = cloud(0, 0, 1, '#0b1a33');
    if (kind === KIND.DRIZZLE || kind === KIND.RAIN) {
      const n = kind === KIND.RAIN ? [8, 12, 16] : [9, 15];
      body += n.map((x) => `<line x1="${x}" y1="18" x2="${x - 1.5}" y2="22" stroke="${RAIN}" stroke-width="1.4" stroke-linecap="round"/>`).join('');
    } else if (kind === KIND.SNOW) {
      body += [8, 12, 16].map((x, i) => `<circle cx="${x}" cy="${19 + (i % 2) * 2}" r="1.2" fill="#eaf7ff"/>`).join('');
    } else if (kind === KIND.STORM) {
      body += `<path d="M13 15l-3 5h3l-2 4 5-6h-3l2-3z" fill="${AMBER}"/>`;
    }
  }
  return `<svg class="ico" width="${size}" height="${size}" viewBox="0 0 24 24" aria-hidden="true">${body}</svg>`;
}

function mix(a, b, f) {
  const p = (h) => [1, 3, 5].map((i) => parseInt(h.slice(i, i + 2), 16));
  const x = p(a), y = p(b);
  return `rgb(${x.map((v, i) => Math.round(v + (y[i] - v) * f)).join(',')})`;
}
