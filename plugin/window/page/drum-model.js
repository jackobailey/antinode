/* Drum physics: turns "this drum, hit here, with that" into a list of sine waves.
   No audio or page code in here, so it can be tested in Node or ported to a plugin.

   A round skin can only vibrate in certain patterns, written (m,n): m straight nodal lines
   and n nodal circles (the rim counts as one). Pattern (m,n) has the shape J_m(j_mn r/a) cos(m angle)
   and rings at j_mn c / (2 pi a), where a is the radius, c the wave speed in the skin and
   j_mn the nth zero of the Bessel function J_m. Everything below refines that one line. */
(function (root) {
'use strict';
const RHO = 1.2, C0 = 343, TAU = Math.PI * 2;   // air density and speed of sound
const J_MAX = 23;                               // skin patterns are modelled one by one up to this Bessel zero
const JP = [0, 1.841, 3.054, 4.201, 5.318, 6.416, 7.501, 8.578, 9.647]; // sideways air modes in the shell

/* Bessel functions J_0..J_M at x, by downward recurrence. */
function besselAll(x, M) {
  const out = new Float64Array(M + 1);
  if (x < 1e-9) { out[0] = 1; return out; }
  const top = Math.max(M, x);
  let k = 2 * Math.ceil((top + 14 + Math.sqrt(40 * top)) / 2), hi = 0, lo = 1e-30, sum = 0;
  for (; k > 0; k--) {
    const next = 2 * k / x * lo - hi; hi = lo; lo = next;
    if (k - 1 <= M) out[k - 1] = lo;
    if ((k - 1) % 2 === 0) sum += (k === 1 ? 1 : 2) * lo;
    if (Math.abs(lo) > 1e200) { lo *= 1e-200; hi *= 1e-200; sum *= 1e-200; for (let i = 0; i <= M; i++) out[i] *= 1e-200; }
  }
  for (let i = 0; i <= M; i++) out[i] /= sum;
  return out;
}
/* One of them on its own: the same sums in the same order, without making a list. */
function besselJ(m, x) {
  if (x < 1e-9) return m ? 0 : 1; const top = Math.max(m, x); let k = 2 * Math.ceil((top + 14 + Math.sqrt(40 * top)) / 2), hi = 0, lo = 1e-30, sum = 0, val = 0;
  for (; k > 0; k--) { const next = 2 * k / x * lo - hi; hi = lo; lo = next; if (k - 1 === m) val = lo; if ((k - 1) % 2 === 0) sum += (k === 1 ? 1 : 2) * lo; if (Math.abs(lo) > 1e200) { lo *= 1e-200; hi *= 1e-200; sum *= 1e-200; val *= 1e-200; } }
  return val / sum;
}
/* How fast the skin itself loses a sine at f, per second. Fitted to recordings, octave by octave. */
const skinLoss = (d, f, muffle) => d.b0 + d.b1 * f / (1 + f / 9000) + muffle * muffle * (26 + .09 * f / (1 + f / 4000));

/* A pad of gel or tape near the rim, as most recorded toms wear. It takes from each pattern by how far the skin moves under it, and hardly at all from slow movement:
   share is that, against the most the pattern's edge moves. */
const gelLoss = (d, f, share) => (d.gel || 0) * share * f * f / (f * f + 160000);

function rng(seed) { let s = seed >>> 0 || 1; return () => { s = (s + 0x6D2B79F5) | 0; let t = Math.imul(s ^ s >>> 15, 1 | s); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; }; }

/* Every zero j_mn below J_MAX, lowest first. No two of one family are closer than about 3, so a look every .4 finds them all. The slope of J_m is known too
   (m J_m / x less J_m+1), and following it doubles the number of right digits each time: five goes are as good as a number can hold. */
const ZEROS = (() => {
  const M = 20, step = .4, list = [], count = new Array(M + 1).fill(0);
  let prev = besselAll(step, M);
  for (let x = 2 * step, x0 = step; x0 < J_MAX; x0 = x, x += step) {
    const cur = besselAll(x, M);
    for (let m = 0; m <= M; m++) if (x > m && prev[m] * cur[m] < 0) {
      let j = x0 + step * prev[m] / (prev[m] - cur[m]), slope = 0; for (let i = 0; i < 5; i++) { const v = besselAll(j, m + 1); slope = v[m + 1]; j += v[m] / (slope - m / j * v[m]); }
      if (j < J_MAX) list.push({ m, n: ++count[m], j, slope, norm: slope * slope * (m ? .5 : 1) });
    }
    prev = cur;
  }
  list.sort((a, b) => Math.ceil(a.j * 20) - Math.ceil(b.j * 20) || a.m - b.m);      // the order in which they are given their chance numbers
  const r = rng(77);
  for (const z of list) { z.axis = r() * TAU; z.split = .0015 + .0035 * r(); z.sign = r() < .5 ? -1 : 1; z.half = besselJ(z.m, z.j * .5); }
  return list.sort((a, b) => a.j - b.j);
})();

/* The drums. beater: what each one is played with. Lengths in metres. sigma: skin mass (kg/m2). c: wave speed in the skin with no air (m/s).
   heads 2 = second skin below (sigma2, c2 relative to c). body: 'closed' kettle, 'open' tube or two-headed 'shell'.
   b0, b1: decay rate of the skin itself, b0 + b1 f per second. low: extra (or less) loss for the two lowest patterns, (0,1) and (1,1).
   glide: how much a full-force hit raises the tension, fitted to recordings. shell: sines of the shell itself [Hz at stock size, level, seconds].
   lift: a little more body, to sit as loud in a kit as when its stick was louder. feel: how much louder a harder hit is, against a skin with nothing done to it:
   less for a kick and toms, which are kept even in a finished mix. note, desk: see toned.
   touch: how much shorter a harder hit's touch is than on the other drums, and how much more its tap grows. gel: how hard a damping pad takes hold. send: see sent. */
const DRUMS = {
  snare:  { name: 'Snare', beater: 'stick',      d: .356, depth: .14, sigma: .36, c: 104, heads: 2, sigma2: .16, c2: 1.42, b0: 16, b1: .022, low: [9, 0], glide: .28, snares: .32, hit: .2, lift: 1.27, feel: 1, note: 190, desk: [-5.3, -4, -2.8, -19.5, -5.5, -7.5, -4.8, -.5, -2.8], send: [9, 6, -3, 2],
            shell: [[611, .5, .12], [835, .6, .11], [1064, .5, .1], [1710, .7, .08], [2480, .7, .07], [3650, .5, .05]] },
  tom:    { name: 'Rack tom', beater: 'stick',   d: .305, depth: .23, sigma: .36, c: 55,  heads: 2, sigma2: .30, c2: 1.06, b0: 3, b1: .0102, low: [-1.6, 5.25], glide: .72, snares: 0, hit: .13, feel: .62, note: 90, desk: [-6, -6, -5.8, -21.2, -5.7, -9.4, -6, -2.2, -6.1], touch: .13, gel: 11, send: [0, -1.5, -2, 4],
            shell: [[540, .6, .1], [790, .6, .09], [1180, .5, .08], [1830, .6, .06], [2900, .4, .05]] },
  floor:  { name: 'Floor tom', beater: 'stick',  d: .406, depth: .40, sigma: .40, c: 49.5, heads: 2, sigma2: .33, c2: 1.08, b0: 3, b1: .0112, low: [-1.5, 9], glide: .8, snares: 0, hit: .13, feel: .62, note: 90, desk: [-5.5, -5.5, -1.5, -25, -5.5, -4.1, 1.8, .5, -4.4], touch: -.03, gel: 9, send: [0, -2.5, -8, 4],
            shell: [[390, .6, .12], [580, .6, .1], [920, .5, .09], [1500, .6, .07], [2500, .4, .05]] },
  kick:   { name: 'Bass drum', beater: 'pedal',  d: .56,  depth: .45, sigma: .46, c: 39.5, heads: 2, sigma2: .36, c2: .9, b0: 16.4, b1: .016, low: [-2.1, -2.2], glide: 1.9, snares: 0, hit: .12, lift: 1.18, feel: .3, note: 36, desk: [0, 7.1, -10.1, -15.5, -1.1, -1.9, -2.1, -4.9, -2.4], gel: 7.5, send: [0, 12, 6, 6],
            shell: [[260, .5, .1], [410, .5, .09], [680, .4, .08], [1300, .4, .05]] },
  timp:   { name: 'Timpani', beater: 'felt',    d: .656, depth: .41, sigma: .262, c: 122, heads: 1, body: 'closed', b0: .7, b1: .0026, low: [4, 0], glide: .03, snares: 0, hit: .74,
            shell: [[330, .2, .3], [720, .2, .25], [1240, .15, .2]] },
  conga:  { name: 'Conga', beater: 'hand',      d: .28,  depth: .70, sigma: 1.15, c: 142, heads: 1, body: 'open', b0: 5, b1: .012, low: [0, 2], glide: .07, snares: 0, hit: .5,
            shell: [[470, .5, .1], [880, .5, .07], [1420, .4, .05]] },
  frame:  { name: 'Frame drum', beater: 'hand', d: .46,  depth: .07, sigma: .55, c: 78,  heads: 1, body: 'open', b0: 5, b1: .012, low: [-1, 1], glide: .3, snares: 0, hit: .55,
            shell: [[360, .4, .08], [640, .4, .06], [1190, .4, .05]] }
};

/* What you hit with. contact: ms in touch with the skin at a firm stroke (a wooden stick measures 3.5 to 7).
   order: how fast the push loses high sines. patch: radius of the touching area (m). click: level of the short
   attack burst, spread between lo and hi Hz over len seconds. own: the object's own ring [Hz, level, seconds].
   tap: the share of both that is heard off the skin, matched to recordings of toms, snares and bass drums. The hoop gives all of it.
   scatter: seconds over which many separate touches arrive. hold: how much it mutes a skin already ringing. */
const BEATERS = {
  stick:  { name: 'Drumstick',   contact: 3.6, order: 1.4, patch: .004, click: 1,   tap: .4,  lo: 500,  hi: 11000, len: .022, gain: 1,   hold: .04, own: [[1130, .10, .035], [2870, .13, .025], [4900, .10, .02]] },
  felt:   { name: 'Felt mallet', contact: 7,   order: 1.9,  patch: .017, click: .10, tap: 1,   lo: 200,  hi: 1500,  len: .03,  gain: 2, hold: .06, own: [] },
  hand:   { name: 'Open hand',   contact: 6, order: 1.6,  patch: .032, click: .3,  tap: 1,   lo: 300,  hi: 7000,  len: .02,  gain: 1.9, hold: .55, scatter: .003, own: [] },
  pedal:  { name: 'Kick beater', contact: 8,   order: 2,  patch: .02,  click: .5,  tap: .28, lo: 700,  hi: 8000,  len: .012, gain: 2.5, hold: .3, own: [] }
};

/* Where each drum stands, in metres, for how well its neighbours hear it. */
const SPOTS = { snare: [0, 0], tom: [.1, .45], floor: [.62, .05], kick: [.32, .42], timp: [-.3, .95], conga: [-.75, .1], frame: [-.6, .5] }, REACH = { snare: .7, kick: .45 };

/* All the vibration patterns of one drum: frequency, decay and shape. Depends on the drum only, not on the hit. */
function buildDrum(p) {
  const base = DRUMS[p.drum], a = p.size / 200, L = p.depth / 100;             // p.size and p.depth are in cm
  const c = base.c * p.tight, T1 = base.sigma * c * c, two = base.heads === 2;
  const T2 = two ? base.sigma2 * (c * base.c2) ** 2 : 0, area = Math.PI * a * a;
  const modes = [];
  for (const z of ZEROS) {
    const k = z.j / a, { m, n } = z;
    const outer = RHO / k * (1 + 2.5 / z.j);                                   // air dragged along on the open side
    const G = m ? 0 : 4 / (z.j * z.j);                                         // how much a ring pattern pumps air
    const kd = m && n === 1 && m < JP.length ? JP[m] / a : k;                  // sideways slosh inside the shell
    const slosh = RHO / kd * (kd === k ? 1 : .9);
    const sol = [];
    if (two && (m === 0 ? n <= 3 : m <= 3 && n === 1)) {
      // Two skins joined by the air between them: every low pattern splits into a pair.
      const th = Math.tanh(kd * L / 2), same = m ? slosh * th : RHO * L / 2 * G, opp = m ? slosh / th : RHO * L / 6 * G;
      const s = (same + opp) / 2, t = (same - opp) / 2, ka = m ? 0 : RHO * C0 * C0 * G / L;
      const M11 = base.sigma + outer + s, M22 = base.sigma2 + outer + s, M12 = t;
      const K11 = T1 * k * k + ka, K22 = T2 * k * k + ka, K12 = -ka;
      const A = M11 * M22 - M12 * M12, B = K11 * M22 + K22 * M11 - 2 * K12 * M12, D = K11 * K22 - K12 * K12;
      const q = Math.sqrt(Math.max(0, B * B - 4 * A * D));
      for (const lam of [(B - q) / (2 * A), (B + q) / (2 * A)]) {
        const r1 = [-(K12 - lam * M12), K11 - lam * M11], r2 = [K22 - lam * M22, -(K12 - lam * M12)];
        const v = Math.hypot(...r1) > Math.hypot(...r2) * 1e-0 ? r1 : r2;
        const g = 1 / Math.sqrt(M11 * v[0] * v[0] + 2 * M12 * v[0] * v[1] + M22 * v[1] * v[1]) * (v[0] < 0 ? -1 : 1);
        sol.push([Math.sqrt(lam), v[0] * g, v[1] * g]);
      }
    } else {
      let inner = slosh, ka = 0;
      if (base.body === 'closed') { inner = m ? slosh / Math.tanh(Math.min(20, kd * L)) : RHO * L / 3 * G; ka = m ? 0 : RHO * C0 * C0 * G / L; }
      else if (base.body === 'open') inner = m ? slosh * Math.tanh(kd * L) : Math.min(RHO * (L + .6 * a) * G, 4) + RHO / k * .4;
      const M = base.sigma + outer + inner;
      // The skin's small stiffness lifts the high patterns a little.
      sol.push([Math.sqrt((T1 * k * k + ka) / M * (1 + 1.5e-5 * z.j * z.j)), 1 / Math.sqrt(M), base.body === 'open' ? 1 / Math.sqrt(M) : 0]);
    }
    sol.forEach(([w, u1, u2], pair) => {
      const f = w / TAU, k0 = w / C0;
      // Sound sent into the room, worked out over all angles. It is also what drains the pattern's energy.
      const beam = th => {
        const x = k0 * a * Math.sin(th), Jm = besselJ(m, x), den = z.j * z.j - x * x;
        const h = Math.abs(den) < .4 ? z.slope * z.slope / 2 : z.j * z.slope * Jm / den;
        const b = k0 * L / 2 * Math.cos(th);
        return [a * a * h * (u1 - u2) * Math.cos(b), a * a * h * (u1 + u2) * Math.sin(b)];
      };
      let W = 0; const N = 8;
      for (let i = 0; i < N; i++) { const th = (i + .5) * Math.PI / N, [re, im] = beam(th); W += (re * re + im * im) * Math.sin(th) * Math.PI / N; }
      /* The two skins move as one breath and as one sway, and a mic hears their sum: along is the part in step with the skin that is hit, across the part a quarter turn behind.
         Which way it points decides whether a pattern adds to its neighbours or cancels them, so it has to follow the first of the two smoothly from one pattern to the next. */
      const along = ([x, y], th) => { const b = k0 * L / 2 * Math.cos(th); return x * Math.cos(b) + y * Math.sin(b); }, across = ([x, y], th) => { const b = k0 * L / 2 * Math.cos(th); return y * Math.cos(b) - x * Math.sin(b); };
      const tilt = base.beater === 'pedal' ? 1.35 : .5, toward = beam(tilt), round = Math.sqrt(W * (m ? .5 : 1) / 2 * (base.body === 'open' ? .45 : 1)), up = Math.hypot(...toward) * (along(toward, tilt) < 0 ? -1 : 1);
      W *= Math.PI * (m ? .5 : 1) * RHO * w * w / (4 * C0);
      const rad = Math.min(W / (area * z.norm) * (base.body === 'open' ? .45 : 1), 160);
      // A neighbouring drum is close enough to feel mostly the nearest skin, and the stands carry the rest: more of it the higher the pitch.
      const x2 = 2.2 * a, hum = a * a * z.j * z.slope * besselJ(m, x2) / (z.j * z.j - x2 * x2) * u1 * (REACH[p.drum] || 1) * f / Math.hypot(f, 110);
      const kz = Math.sqrt(Math.max(k * k - k0 * k0, 9)), side = beam(.72), here = along(side, .72) * .45 + u1 * Math.exp(-kz * .03) / kz * z.half, near = Math.hypot(here, across(side, .72) * .45) * (here < 0 ? -1 : 1);
      const under = besselJ(m, z.j * .85) / z.slope, loss = skinLoss(base, f, p.muffle) + gelLoss(base, f, under * under) + (z.j < 4 ? base.low[m] : 0);
      modes.push({ z, m, n, j: z.j, f, pair, u1, hum, near, up, round, alpha: rad + loss, rad });
    });
  }
  const drum = { p: { ...p }, base, a, L, area, modes, ref: 1 };
  drum.top = modes.reduce((x, q) => Math.max(x, q.f), 0);
  // Fix the loudness so that a firm stick stroke is equally loud on every drum.
  const probe = strike(drum, { r: base.hit, angle: 0, force: .75, seed: 5, raw: true });
  let e = 0; for (const q of probe.parts) e += (q.L * q.L + q.R * q.R) / 2;
  drum.ref = (base.lift || 1) / Math.sqrt(e);
  drum.main = mainTone(drum);
  return drum;
}

/* The tone you would sing back: (1,1) on a timpani, whose kettle smothers (0,1), and (0,1) on the rest. */
const mainTone = d => d.modes.find(q => q.n === 1 && q.m === (d.p.drum === 'timp' ? 1 : 0));

const MODE_KEYS = [[0, 1], [1, 1], [2, 1], [0, 2], [3, 1], [1, 2], [4, 1], [2, 2], [0, 3], [5, 1], [3, 2], [6, 1]];
const keyOf = (m, n) => MODE_KEYS.findIndex(k => k[0] === m && k[1] === n);

/* One hit. r is 0 at the centre and 1 at the rim; past 1 you are on the hoop.
   Returns parts: {f, alpha, L, R, up, round, phase, delay, onset, sus, kind, w, mode}. L and R are what the close mics hear.
   up and round are what reaches a mic a metre above, and one a metre off on any side on average. */
/* Past a full-force hit, which is as hard as the recordings go, up to twice as fast a stick. What a hit gains there is mostly bite: the stick is off the skin
   sooner and the tap grows, while the loudness and the pitch drop level off, as a skin near its limit would. This part is judged, not measured. */
/* The mixing desk. desk says how far an engineer would turn each octave of this drum up or down, in dB, from 45 Hz to 11.5 kHz, and it follows the drum's own note, given
   for the usual tuning by note, so a small drum is not robbed of its body. Matched to ten professionally recorded kits (StemGMD). */
const toned = ({ base, main }, f) => {
  if (!base.note) return 1; const top = Math.log2(2000), l = Math.log2(f), at = l < top ? top - (top - l) * (top - Math.log2(base.note)) / (top - Math.log2(Math.min(1000, Math.max(20, main ? main.f : 0)))) : l;
  const u = Math.min(8, Math.max(0, at - Math.log2(45))), i = Math.min(7, Math.floor(u)); return Math.pow(10, (base.desk[i] + (base.desk[i + 1] - base.desk[i]) * (u - i)) / 20);
};
/* What a room mic hears of the drum against its close mic, in dB at 100, 400, 1600 and 6400 Hz. Matched to the same kits. */
const sent = ({ send }, f) => { if (!send) return 1; const u = Math.min(3, Math.max(0, Math.log2(f / 100) / 2)), i = Math.min(2, Math.floor(u)); return Math.pow(10, (send[i] + (send[i + 1] - send[i]) * (u - i)) / 20); };
const beyond = (v, share) => v > 1 ? 1 + share * (v - 1) : v;
function strike(drum, hit) {
  const b = BEATERS[drum.base.beater], { p, base, a, area } = drum, rnd = rng(hit.seed || (Math.random() * 1e9));
  const v = Math.max(.02, hit.force), loud = beyond(v, .35), over = Math.max(1, v), onHoop = hit.r > 1, r = Math.min(hit.r, .985);
  const levels = p.levels || [], swing = (hit.raw ? 1 : drum.ref * .27) * b.gain * Math.pow(loud / .75, 1.25 * (base.feel ?? 1));
  // Harder strokes and strokes near the rim leave the skin sooner, which lets more high sines through.
  const contact = b.contact * 1e-3 * Math.pow(v / .75, -.2 - (base.touch || 0)) * Math.pow(over, -.35) * (1 - .3 * r * r), fc = .59 / contact;
  const push = f => Math.pow(1 + (f / fc) ** 2, -b.order / 2);
  // A shorter touch would also lift the drum's main note. That is taken back out, so past full force it only adds brightness.
  const low = drum.main ? drum.main.f : 0, amp = over > 1 ? swing * Math.pow(1 + (low / fc * Math.pow(over, .35)) ** 2, -b.order / 2) / push(low) : swing;
  const spread = kk => { const x = kk * Math.min(b.patch, a * .5); return x < .05 ? 1 : 2 * besselJ(1, x) / x; };
  const parts = [], skin = onHoop ? .3 : 1, late = () => b.scatter ? Math.pow(rnd(), 1.6) * b.scatter : 0;
  /* How far each pattern swings where the stick lands. Most hits land where the last one did, so the answers are kept for next time. */
  const at = drum.at?.r === r ? drum.at.by : (drum.at = { r, by: new Map() }).by;
  let E = 0;
  for (const q of drum.modes) {
    const { z, m, n } = q, ang = hit.angle;
    let sh = at.get(z); if (sh === undefined) at.set(z, sh = besselJ(m, z.j * r)); const wide = q.wide = q.wide ?? spread(z.j / a);
    const li = keyOf(m, n), lev = li >= 0 && levels[li] != null ? levels[li] : 1;
    const drive = amp * skin * sh * q.u1 * push(q.f) * wide / (area * z.norm);
    // How it reaches two close microphones, 22 degrees either side of the player. Close mics favour the lows.
    const pick = (mic, ax, fn) => TAU * q.f * Math.sqrt(1 + (150 / q.f) ** 2) * q.near * fn(m * (mic - ax));
    // The lift below 400 Hz was fitted to three kits recorded with every mic on its own track: real drums send out more low sound than two ideal skins would.
    const carry = lev * TAU * q.f * (1 - .55 / (1 + (700 / q.f) ** 4)) * (1 + 6.2 / (1 + (q.f / 400) ** 2));
    const add = (fn, ax, f) => {
      const g = drive * fn(m * (ang - ax)), eng = g * g * z.norm; E += eng;     // g is speed, so this is energy
      const L = g * pick(-.38, ax, fn) * lev, R = g * pick(.38, ax, fn) * lev;
      parts.push({ f, alpha: q.alpha, L, R, up: g * carry * q.up * fn(m * (1.1 - ax)), round: g * carry * q.round, phase: 0, delay: late(), onset: Math.min(contact * .5, .22 / f), sus: 1, kind: 0, w: eng, g: g * lev, mode: q });
    };
    if (m && m <= 5 && n <= 2) {            // uneven tension splits each off-centre pattern into two that beat slowly
      add(Math.cos, z.axis, q.f * (1 + z.split)); add(Math.sin, z.axis, q.f * (1 - z.split));
    } else add(Math.cos, m ? ang + z.sign * .12 : 0, q.f);
  }
  for (const q of parts) q.w /= E || 1;
  let edge = 0, cnt = 0; for (const q of parts) if (q.mode.j > J_MAX - 5) { edge += (q.L * q.L + q.R * q.R) / 2; cnt++; }
  edge = Math.sqrt(edge / (cnt || 1));                                         // level where the one-by-one patterns stop

  const unit = hit.raw ? 0 : .27 * b.gain * Math.pow(loud / .75, 1.25 * (base.feel ?? 1) + .2), bite = Math.pow(over, .7);
  if (unit) {
    // Above J_MAX the patterns crowd together: a sample of them stands in for the rest.
    const lo = drum.top, hi = 9500, N = 44;
    if (lo < hi * .8) for (let i = 0; i < N; i++) {
      const f = lo * Math.pow(hi / lo, (i + rnd()) / N), crowd = J_MAX * 1.5 * Math.sqrt(Math.log(hi / lo) / N / 2);
      const g = edge * crowd * Math.pow(lo / f, b.order - .7) / (1 + (f / b.hi) ** 4) * (.5 + rnd());
      const pan = rnd() - .5, sg = rnd() < .5 ? -1 : 1;
      parts.push({ f, alpha: skinLoss(base, f, p.muffle) + gelLoss(base, f, .6), L: sg * g * (1 - pan * .6), R: sg * g * (1 + pan * .6), phase: 0, delay: late(), onset: 0, sus: .25, kind: 1, w: 0 });
    }
    // The tap itself: a burst of closely packed sines that is gone in a few hundredths of a second.
    const K = 46, near = .75 + .5 * r, tap = onHoop ? 1 : b.tap;
    for (let i = 0; i < K; i++) {
      const u = (i + rnd()) / K, f = b.lo * Math.pow(b.hi / b.lo, u), bell = Math.min(1, .35 + 2 * u) * Math.min(1, 3.2 * (1 - u) + .25);
      const g = unit * b.click * near * (onHoop ? 1.2 : b.tap) * Math.pow(v / .75, .35 + 4 * (base.touch || 0)) * bite * bell * (.4 + rnd()) * .19, pan = rnd() - .5, sg = rnd() < .5 ? -1 : 1;
      parts.push({ f, alpha: 6.9 / b.len * (.8 + .5 * rnd()), L: sg * g * (1 - pan), R: sg * g * (1 + pan), phase: 0, delay: late(), onset: 0, sus: 0, kind: 3, w: 0 });
    }
    for (const [f, g, t] of b.own) parts.push({ f: f * (1 + .01 * (rnd() - .5)), alpha: 6.9 / t, L: unit * g * tap, R: unit * g * tap, phase: 0, delay: 0, onset: 0, sus: .1, kind: 3, w: 0 });
    // The shell: barely heard from the skin, loud when you catch the hoop.
    const sc = base.d / (p.size / 100), sg = onHoop ? 1.5 * Math.min(1.2, .5 + b.click * .6) : .05 + .12 * Math.max(0, r - .8) / .2;
    for (const [f, g, t] of base.shell) { const ff = f * sc; if (ff < 15000) parts.push({ f: ff, alpha: 6.9 / t * (1 + p.muffle), L: unit * g * sg * .5, R: unit * g * sg * .42, phase: 0, delay: 0, onset: 0, sus: .3, kind: 2, w: 0 }); }
    // Snare wires: a cluster of sines whose pitch jitters, which the ear hears as a rattle.
    if (p.snares > 0) {
      const S = 84, drive = unit / b.gain * Math.min(1, b.gain) * bite * p.snares * Math.pow(1 - .55 * r * r, 1) * (onHoop ? .8 : .6);
      for (let i = 0; i < S; i++) {
        const u = (i + rnd()) / S, f = 900 * Math.pow(13, u), tilt = Math.exp(-(((u - (onHoop ? .62 : .5)) / .42) ** 2)), pan = rnd() - .5;
        const g = drive * .182 * (.35 + tilt) * (.5 + rnd());
        parts.push({ f, alpha: 6.9 / (.5625 - .18 * u) * (1 + 2.2 * p.muffle), L: g * (1 - pan), R: g * (1 + pan), phase: rnd() * TAU, delay: .001 + .003 * rnd(), onset: .035 * (.6 + .8 * rnd()), sus: .35, kind: 4, w: 0 });
      }
    }
  }
  for (const q of parts) if (q.kind) q.up = q.round = (q.L + q.R) / 2;         // the tap, the wires and the crowded top go out alike on every side
  if (!hit.raw && base.note) for (const q of parts) { const g = toned(drum, q.f), h = g * sent(base, q.f); q.L *= g; q.R *= g; q.up *= h; q.round *= h; }
  return { parts, glide: base.glide * p.glide * Math.pow(beyond(v, .2), 1.2) * Math.min(1.1, .5 + b.gain * .5) * (onHoop ? .1 : 1) / (p.tight * p.tight), hold: b.hold, contact };
}

/* Partials in the flat form the sine bank takes. */
const STRIDE = 11;
function pack(parts, level = 1) {
  const out = new Float32Array(parts.length * STRIDE); let o = 0;
  for (const q of parts) { out[o] = q.f; out[o + 1] = q.alpha; out[o + 2] = q.L * level; out[o + 3] = q.R * level; out[o + 4] = q.phase; out[o + 5] = q.delay; out[o + 6] = q.onset; out[o + 7] = q.kind; out[o + 8] = q.w; out[o + 9] = q.up * level; out[o + 10] = q.round * level; o += STRIDE; }
  return out;
}
/* The same for a cymbal's tap, which needs less. */
function packTap(parts, level = 1) {
  const out = new Float32Array(parts.length * 7); let o = 0;
  for (const q of parts) { out[o] = q.f; out[o + 1] = q.alpha; out[o + 2] = q.L * level; out[o + 3] = q.R * level; out[o + 4] = q.phase; out[o + 5] = q.delay; out[o + 6] = q.kind; o += 7; }
  return out;
}

/* ---------- Drums setting each other ringing ----------
   What a drum's low patterns do when another drum is hit. One sine per pattern. L, R, up and round are how it is heard for each unit of swing. */
function answerer(drum) {
  const { p, a, area } = drum, levels = p.levels || [];
  return drum.modes.filter(q => q.f < 500 && q.hum).map(q => {
    const { z, m, n } = q, li = keyOf(m, n), lev = (li >= 0 && levels[li] != null ? levels[li] : 1) * toned(drum, q.f), w = TAU * q.f;
    const pick = lev * w * Math.sqrt(1 + (150 / q.f) ** 2) * q.near;
    const carry = lev * w * (1 - .55 / (1 + (700 / q.f) ** 4)) * (1 + 6.2 / (1 + (q.f / 400) ** 2));
    return { f: q.f, alpha: q.alpha, L: pick * Math.cos(m * -.38), R: pick * Math.cos(m * .38), up: carry * q.up * Math.cos(m * 1.1), round: carry * q.round, take: Math.abs(TAU * q.hum) / (area * z.norm) * drum.ref };
  });
}
/* How far one hit sets each of those patterns swinging, once it has built up. Patterns tuned close to the hit's own notes answer most.
   parts: the hit's sines. list: the answering drum's patterns. gap: metres between the two. Energies add, never waves.
   However closely two long-ringing drums are tuned, an answer never outgrows the hit that caused it. And where it would sit right on top of the
   hit's own lasting note, a few hertz off and fading at about the same pace, the two would beat against each other and the note would come and go, so there it stays far below. */
function answers(from, parts, list, gap) {
  const S = parts.filter(q => q.mode && q.f < 700).map(q => ({ f: q.f, a: q.alpha, p: RHO / (4 * Math.PI) * TAU * q.f * TAU * q.mode.hum * q.g / from.ref }));
  const out = Float32Array.from(list, y => { let e = 0; for (const x of S) e += (x.p * y.take * ANSWER / gap) ** 2 / ((x.a + y.alpha) ** 2 + (TAU * (x.f - y.f)) ** 2); return Math.sqrt(e); });
  const later = parts.filter(q => q.mode).map(q => ({ f: q.f, a: q.alpha, e: (q.L * q.L + q.R * q.R) * Math.exp(-.3 * q.alpha) })), rest = later.reduce((s, q) => s + q.e, 0);
  list.forEach((y, i) => {                       // later: what is left of the hit after 0.15 s
    let c = 0; for (const q of later) if (Math.abs(q.f - y.f) < 9 && q.a < 1.5 * y.alpha && y.alpha < 1.5 * q.a) c += q.e; if (c < .2 * rest) return;
    const most = NEAR * Math.sqrt(c / ((y.L * y.L + y.R * y.R) || 1)); if (out[i] > most) out[i] = most;
  });
  let own = 0, back = 0; for (const q of parts) if (q.mode) own += q.L * q.L + q.R * q.R; list.forEach((y, i) => { back += (y.L * y.L + y.R * y.R) * out[i] * out[i]; });
  const fit = Math.min(1, .23 * Math.sqrt(own / (back || 1))); return fit < 1 ? out.map(v => v * fit) : out;
}
const NEAR = .08, ANSWER = 3;                                // sets the level, so that the dial runs from under to about level with recordings of real kits
const gapOf = (a, b) => a === b ? .5 : Math.hypot(SPOTS[a][0] - SPOTS[b][0], SPOTS[a][1] - SPOTS[b][1], .3);

const api = { answerer, answers, gapOf, SPOTS, DRUMS, BEATERS, ZEROS, MODE_KEYS, buildDrum, strike, pack, packTap, besselJ, besselAll, STRIDE };
if (typeof module !== 'undefined' && module.exports) module.exports = api; else root.DrumModel = api;
})(typeof self !== 'undefined' ? self : this);
