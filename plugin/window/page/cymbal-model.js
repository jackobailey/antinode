/* Physics of a struck cymbal: turns a cymbal, a place and a force into a list of sine waves and settings
   for a set of comb filters, plus the rates at which strong vibration passes energy from slow sines to fast ones.

   A cymbal is a domed plate. Its own stiffness, not tension, pulls it back, so its patterns crowd far more closely than a
   drum's: a crash has hundreds below 10 kHz. Pattern (m,n) has m lines through the centre and n rings.
   Pitches: f = c (m + 4.9 n)^k, Chladni's law as fitted to real cymbals by Rossing and Peterson. */
const CymbalModel = (() => {
  'use strict';
  const TAU = Math.PI * 2, NB = 14, J = (typeof module !== 'undefined' && module.exports ? require('./drum-model.js') : window.DrumModel).besselJ;
  const X = Array.from({ length: NB }, (_, b) => Math.log2(.16) + b / 2 + .25);          // band centres, octaves above 1 kHz

  /* law: [c1, k1, c2, k2], the lower of c1 M^k1 and c2 M^k2, in Hz at the stock size. hit: where it is usually struck.
     fit: what was matched to recordings of real cymbals. W: how loudly each half-octave band is heard, in dB. a: how fast it
     dies, per second. k, p, g: energy passes upward at k E^p 2^(g x) per second, x octaves above 1 kHz, and s is
     the share that skips on past each band. The ride is a little splashier than what was matched: its top is stronger, fed sooner and slower to die. til: extra brightness of hard hits.
     W, a, rise and stick are set as an engineer would set them: each cymbal's level against the kick and snare, its tone, how soon it is gone and how much of
     it is stick are the middle of ten professionally recorded kits (StemGMD). rise: how many dB louder ten times the force is. stick: the wood's own
     notes, then the bottom and the top of its tick, in dB. The hi-hat has three fits: closed, half
     open and open. */
  const CYMBALS = {
    hat: { name: 'Hi-hat', d: .356, law: [20.6, 1.47, 20.6, 1.47], hit: .8, split: .016, fit: [
      { W: [-53.5, -45.5, -32.5, -25.7, -24.4, -26.4, -25.2, -22.6, -19.4, -11.8, -7.3, -1.9, -1.7, -5.4], a: [10.2, 15.1, 22.2, 32.8, 37.3, 38.8, 40.7, 40.8, 39.5, 38.1, 38.1, 41.8, 45.8, 50.2], k: 7.98, p: .46, g: .28, til: -1.45, s: .66, rise: 40, stick: [-12.3, 1.3, 3.9] },
      { W: [-54.4, -47.6, -30.5, -9, -19.6, -23.6, -22.8, -19, -13.5, -6.5, -.7, 5.6, 5.9, 1.8], a: [1.21, 3.73, 11.5, 35.7, 27.7, 13.5, 6.6, 4.62, 4.64, 4.66, 5.39, 9.57, 17, 30.3], k: .34, p: .1, g: -.59, til: -.91, s: .61, rise: 34, stick: [-4.6, 4.4, 9.9] },
      { W: [-46.6, -42.9, -39.7, -11.4, -14.8, -20.9, -17.8, -13.3, -5, 5.3, 11.7, 17.5, 19.4, 12.5], a: [.72, 2.24, 6.98, 21.6, 16.6, 7.94, 3.8, 2.9, 3.48, 4.2, 5.32, 7.84, 11.6, 17], k: .14, p: .1, g: -.58, til: .35, s: .31, rise: 28, stick: [3.5, 8.5, 16.9] }] },
    crash: { name: 'Crash', d: .457, law: [10.1, 1.75, 14.1, 1.56], hit: .96, split: .016, fit: [{ W: [-42, -37.6, -24.8, -22, -23.3, -23.9, -20.6, -18, -8.4, -5.6, -6.8, -4.4, -5.5, -9.2], a: [.2, .84, 3.52, 14.8, 9.48, 3.26, 1.12, .89, 1.65, 3.06, 5.89, 12.8, 27.7, 60], k: 10.8, p: .71, g: .16, til: .74, s: .39, rise: 19, stick: [-7.2, -5.6, -5.8] }] },
    ride: { name: 'Ride', d: .508, law: [11.6, 1.67, 16, 1.46], hit: .6, split: .012, fit: [{ W: [-53.7, -52.6, -47.4, -40, -38.9, -34.2, -24.9, -21.9, -16.6, -12.3, -9, -4.9, -4.5, -17.8], a: [.43, .76, 1.31, 2.29, 2.24, 1.8, 1.44, 1.59, 2.38, 3.47, 4.82, 5.89, 7.47, 9.68], k: .51, p: .19, g: 1, til: .16, s: .23, rise: 23, stick: [-10.3, 5.2, 15.4] }],
      zones: { bow: [-16.6, 8.1, .7, -3.8, -1.2, -4.6, -4.5, -1.6, -2.7, -.3, 3, 3.7, 4.4, 8.5], bell: [-17, 2.5, -1.2, .8, -5.4, -1.6, -1.2, -3.8, -2.2, -2.9, 5.7, 8.2, 6.4, 11.8], lift: [2.9, -5.3] } },
    splash: { name: 'Splash', d: .254, law: [30, 1.75, 41, 1.56], hit: .95, split: .02, fit: [{ W: [-52.3, -45.4, -41.1, -22.2, -13.6, -17.4, -18.6, -20.3, -11.3, -3.8, -4.4, -3.9, -6.8, -13.5], a: [.2, .84, 3.5, 14.6, 12.1, 5.78, 2.77, 2.64, 4.96, 9.34, 16.1, 21.1, 27.7, 36.3], k: 12.9, p: .5, g: .25, til: .15, s: .26, rise: 21, stick: [-9.7, -9.7, -9.7] }] },
    china: { name: 'China', d: .457, law: [10.1, 1.75, 14.1, 1.56], hit: .95, split: .024, fit: [{ W: [-44.4, -43.2, -39.6, -42.2, -30.9, -24.1, -16.2, -13, -6.1, -2.4, -1.6, -5.3, -8.7, -17.9], a: [1.38, 1.2, 1.05, .91, 1.15, 1.64, 2.35, 2.95, 3.23, 3.55, 3.9, 4.33, 4.81, 5.34], k: .14, p: .1, g: .32, til: 1, s: .13, rise: 21, stick: [-9.3, -9.3, -9.3] }] }
  };
  /* What a hit on the bow or the bell feeds each band, against one on the edge, in dB. Measured on an 18 inch crash ride. */
  const ZONES = { bow: [-3, -4.4, -8.3, -12.1, -5.8, -11.7, -3.2, 0, -.4, -3.5, 5.3, 13.8, 16.4, 16.6], bell: [-7.9, -13, -5.3, -5.1, .1, -2.9, -3.9, 3.3, 5.2, 3.6, 6.7, 7.1, 7.7, 4.1], lift: [-1.3, -3.7] };
  const RING = 4.9, BELL = .2, OCTAVES = 7, COMBS = 7;                                 // from this band up, 1.8 kHz, comb filters take over from sines

  const clamp = (x, a, b) => Math.min(b, Math.max(a, x)), rng = s => () => (s = (s * 16807) % 2147483647) / 2147483647;
  const curve = (A, x) => { const u = clamp((x - X[0]) * 2, 0, NB - 1), i = Math.min(NB - 2, Math.floor(u)); return A[i] + (A[i + 1] - A[i]) * (u - i); };
  const smooth = (a, b, x) => { const u = clamp((x - a) / (b - a), 0, 1); return u * u * (3 - 2 * u); };
  /* Low patterns differ a lot in strength. High up, each sine stands for several patterns, so their strengths even out. */
  const spread = x => 1 - .6 * smooth(-.6, 2.6, x), even = (v, x) => Math.sign(v) * Math.pow(Math.abs(v) + .02, spread(x));
  const pitch = ([c1, k1, c2, k2], M) => Math.min(c1 * Math.pow(M, k1), c2 * Math.pow(M, k2));

  /* Shape of pattern (m,n) from centre to edge, for a plate whose edge is free. Low patterns are solved exactly. */
  const logI = (m, x) => {                                     // log of the modified Bessel function, by running its recurrence downward
    let hi = 0, lo = 1e-280, sum = 0, val = 0; for (let k = 2 * Math.ceil((Math.max(m, x) + 30) / 2); k > 0; k--) { const t = hi + 2 * k / x * lo; hi = lo; lo = t; if (k - 1 === m) val = t; sum += k === 1 ? t : 2 * t; if (lo > 1e200) { hi *= 1e-200; lo *= 1e-200; sum *= 1e-200; val *= 1e-200; } }
    return Math.log(val / sum) + x;
  };
  const NU = .34, dJ = (m, x) => m / x * J(m, x) - J(m + 1, x), dI = (m, x) => m / x + Math.exp(logI(m + 1, x) - logI(m, x));
  const edge = (m, x) => {
    const j = J(m, x), d = x * dJ(m, x), i = x * dI(m, x), u = 1 - NU, q = x * x, a = q * j + u * (d - m * m * j), b = q - u * (i - m * m);
    return { err: a * (q * i - u * m * m * (i - 1)) - b * (q * d + u * m * m * (d - j)), mix: a / b };
  };
  const shapes = new Map();
  function shape(m, n) {                                       // {x: wave number, mix}: J(m, x r) + mix I(m, x r) / I(m, x)
    const key = m * 100 + n; if (shapes.has(key)) return shapes.get(key);
    let x = Math.max(1.2, m * .98), e = edge(m, x).err, left = n + (m === 0 ? 0 : m === 1 ? 0 : 1), out = null;       // the free edge also has rigid motions, which are skipped
    for (let i = 0; i < 4000 && !out; i++) { const y = x + .06, f = edge(m, y).err; if (e * f < 0 && (--left <= 0)) { let a = x, b = y, fa = e; for (let k = 0; k < 40; k++) { const c = (a + b) / 2, fc = edge(m, c).err; if (fa * fc <= 0) b = c; else { a = c; fa = fc; } } out = { x: a, mix: edge(m, a).mix }; } x = y; e = f; }
    out.I = logI(m, out.x); shapes.set(key, out); return out;
  }
  const height = (m, n, r) => { const s = shape(m, n), x = Math.max(1e-3, s.x * r); return J(m, x) + s.mix * Math.exp(logI(m, x) - s.I); };
  /* High patterns: ripples outside the still middle, which has radius m / x. */
  const roughHeight = (q, r) => { const u = q.x * r, d = u * u - q.m * q.m; return d > 1 ? Math.pow(d, -.25) * Math.sqrt(q.x) * Math.cos(Math.sqrt(d) - q.m * Math.acos(Math.min(1, q.m / u)) + q.turn) : .25 * Math.exp(-Math.min(30, Math.sqrt(Math.max(0, -d)) * .8)); };

  /* The bell, the raised cup in the middle. bell is its width against a standard one, and 0 is none at all, as on a flat ride.
     Measured on cymbals with two sizes of bell (Trans. JSME 86, 19-00237, 2020): a large one gives strong peaks from 1 to 3 kHz, from
     patterns with few lines through the centre that bend the bell itself; a small one is stronger from 4 to 5 kHz; and the pitches of
     the metal hardly differ. How much longer a bigger bell rings, and how much sooner it roars, is judged by ear from makers' descriptions. */
  const cupOf = p => clamp(p.bell ?? 1, 0, 2) - 1, near = (x, mid, wide) => Math.exp(-Math.pow((x - mid) / wide, 2));
  const cupTone = (d, x) => d ? d * (1.5 + 3 * near(x, .8, .85) - 10 * near(x, 2.35, .75) - 3 * smooth(2.4, 3.2, x)) : 0;      // in dB

  /* One cymbal: a sine for every pattern up to 1.8 kHz, and what the comb filters need to stand in for the thousands above. */
  function buildCymbal(p) {
    const base = CYMBALS[p.cymbal], grow = Math.pow(base.d * 100 / p.size, 2) * p.thick, law = [base.law[0] * grow, base.law[1], base.law[2] * grow, base.law[3]];
    const open = clamp(p.open, 0, 1) * (base.fit.length - 1), at = Math.min(Math.max(0, base.fit.length - 2), Math.floor(open)), u = open - at, A = base.fit[at], B = base.fit[at + 1] || A;
    const mix = (a, b) => a + (b - a) * u, geo = (a, b) => Math.exp(mix(Math.log(a), Math.log(b))), fit = { W: A.W.map((v, i) => mix(v, B.W[i])), a: A.a.map((v, i) => geo(v, B.a[i])), k: geo(A.k, B.k), p: mix(A.p, B.p), g: mix(A.g, B.g), til: mix(A.til, B.til), s: mix(A.s, B.s), rise: mix(A.rise, B.rise), stick: A.stick.map((v, i) => mix(v, B.stick[i])) };
    const cup = cupOf(p), dies = Math.pow(2, -.5 * cup), slide = .45 * Math.log2(grow), rnd = rng(7 + 97 * Object.keys(CYMBALS).indexOf(p.cymbal));      // a smaller or thicker cymbal is brighter all over
    const modes = [], top = 160 * Math.pow(2, COMBS / 2) / 1.012;
    for (let n = 0; n < 60; n++) for (let m = n ? 0 : 2; m < 400; m++) { const f = pitch(law, m + RING * n); if (f > top) break; modes.push({ m, n, f }); if (m) modes.push({ m, n, f, twin: true }); }
    modes.sort((a, b) => a.f - b.f || a.m - b.m || (a.twin ? 1 : 0) - (b.twin ? 1 : 0));
    const n = modes.length, f = new Float64Array(n), a = new Float64Array(n), gl = new Float64Array(n), gr = new Float64Array(n), band = new Uint8Array(n), hear = [new Float64Array(NB), new Float64Array(NB)];
    const bell = () => Math.sqrt(-2 * Math.log(rnd() + 1e-9)) * Math.cos(TAU * rnd());
    modes.forEach((q, i) => {
      q.f *= (1 + (q.twin ? -1 : 1) * base.split * rnd()) * (1 + (q.f > 700 ? .02 : .004) * (rnd() - .5)); const x = Math.log2(q.f / 1000);
      f[i] = q.f; band[i] = clamp(Math.floor((x - X[0]) * 2 + .5), 0, COMBS - 1); q.axis = rnd() * TAU; q.turn = rnd() * TAU; q.odd = bell();
      const s = q.m <= 12 && q.n <= 2 && q.f < 1500 ? null : Math.sqrt(q.m * q.m + Math.pow(Math.PI * (q.n + .25), 2) + 2 * q.m * q.n * 1.9); q.x = s;
      a[i] = curve(fit.a, x - slide) / Math.sqrt(p.thick) / p.decay * dies * (1 + spread(x) * .5 * (rnd() - .5)) + p.tape * (3 + 26 * p.tape) * (1 + Math.max(0, x + 1) * .6);
      // How strongly each microphone hears this pattern: a matter of where its crests lie, so close to chance.
      const both = bell(), l = even(both * .8 + bell() * .6, x), r = even(both * .8 + bell() * .6, x), soft = q.f < 160 ? Math.pow(q.f / 160, 2) : 1; gl[i] = l * soft; gr[i] = r * soft;
      hear[0][band[i]] += gl[i] * gl[i]; hear[1][band[i]] += gr[i] * gr[i]; q.count = 0;
    });
    const many = new Float64Array(NB); for (let i = 0; i < n; i++) many[band[i]]++;
    for (let i = 0; i < n; i++) {
      const x = Math.log2(f[i] / 1000), g = Math.SQRT2 * Math.pow(10, (curve(fit.W, x - slide * .6) + cupTone(cup, x) + (modes[i].m <= 2 && f[i] > 900 ? 5 * cup : 0)) / 20) * (p.bands[clamp(band[i] >> 1, 0, OCTAVES - 1)] ?? 1);
      gl[i] *= g / Math.sqrt(hear[0][band[i]] / many[band[i]]); gr[i] *= g / Math.sqrt(hear[1][band[i]] / many[band[i]]);
    }
    /* Above the cut, comb filters take over. How many patterns the metal has per hertz follows from the pitch law; a set of
       combs has as many per hertz as its echo times add up to in seconds, so that sum is the one number that matters. */
    const M5 = Math.pow(5000 / law[2], 1 / law[3]), crowd = M5 * M5 / RING * (2 / law[3]) / 5000, D = [], pick = rng(31 + 97 * Object.keys(CYMBALS).indexOf(p.cymbal));
    for (let i = 0; i < 8; i++) D.push(Math.pow(2.6, (i + .15 + .7 * pick()) / 8));
    for (let i = 0; i < 8; i++) D.push(D[i] * (1 + .002 * Math.pow(4, 2 * pick() - 1) * (pick() < .5 ? -1 : 1)));      // a near twin for each, because real patterns come in pairs that beat
    const sum = D.reduce((a, d) => a + d), fade = x => curve(fit.a, x - slide) / Math.sqrt(p.thick) / p.decay * dies + p.tape * (3 + 26 * p.tape) * (1 + Math.max(0, x + 1) * .6);
    const wash = { key: p.cymbal + crowd, from: COMBS, D: D.map(d => d / sum * crowd), w: Float64Array.from(X, (x, b) => Math.pow(10, (curve(fit.W, x - slide * .6) + cupTone(cup, x)) / 20) * (p.bands[clamp(b >> 1, 0, OCTAVES - 1)] ?? 1)), a: Float64Array.from(X, fade), lo: fade(1), hi: fade(3.3) };
    const stiff = Math.pow(p.thick, -3 * fit.p);                                // thick metal needs a much harder hit before it roars
    return { p, base, modes, n, f, a, gl, gr, band, fit, slide, k: fit.k * p.bloom * stiff * Math.pow(2, .4 * cup), pow: fit.p, skip: fit.s, up: Float64Array.from(X, x => Math.pow(2, fit.g * (x - slide))), rattle: p.rivets * p.rivets * 14, main: law[0], law, wash, ring: fade(1.58) };
  }

  /* One hit. r is 0 at the centre and 1 at the edge. Returns the swing each sine is given, and the tick of the stick itself. */
  function strike(cym, hit) {
    const { modes, n, band, fit, base, p } = cym, r = clamp(hit.r, .02, 1), hard = Math.max(.02, hit.force), v = hard > 1 ? 1 + .45 * (hard - 1) : hard, rnd = rng(hit.seed || 1 + Math.floor(Math.random() * 2e9));
    const cup = cupOf(p), wide = BELL * (1 + cup), onBell = (1 - smooth(wide - .04, wide + .1, r)) * Math.min(1, 2 * (1 + cup)), onEdge = smooth(.78, .95, r), onBow = 1 - onBell - onEdge, Z = base.zones || ZONES, lower = .8 * Math.log2(Math.max(.4, 1 + cup)), ping = b => cup ? curve(Z.bell, X[b] + lower) : Z.bell[b];      // a bigger bell has a lower note
    const amp = 25 * Math.log10(v) + Z.lift[0] * onBow + (Z.lift[1] + 3 * cup) * onBell, more = (fit.rise - 25) * Math.log10(v / .75), E = new Float64Array(NB); let norm = 0;
    for (let b = 0; b < NB; b++) { const x = X[b] - X[0]; norm += Math.pow(10, -.6 * x); E[b] = Math.pow(10, (amp + more + (-6 + fit.til * amp / 10) * x + Z.bow[b] * onBow + ping(b) * onBell) / 10); }
    const out = new Float64Array(n), sum = new Float64Array(NB);
    if (cym.at?.r !== r) cym.at = { r, h: Float64Array.from(modes, q => q.x === null ? height(q.m, q.n, r) * (q.m ? 1.4 : 1) : roughHeight(q, r) * .8) };      // most hits land where the last one did
    for (let i = 0; i < n; i++) {
      const q = modes[i], h = cym.at.h[i];
      const s = h * (q.m ? Math.cos(q.m * (hit.angle - q.axis) + (q.twin ? Math.PI / 2 : 0)) : .7) + .06 * q.odd * (.5 + rnd()), e = even(s, Math.log2(q.f / 1000));
      out[i] = e; sum[band[i]] += e * e;
    }
    for (let i = 0; i < n; i++) out[i] *= Math.sqrt(E[band[i]] / norm / (sum[band[i]] + 1e-12));
    return { amp: out, E: E.map(e => e / norm), keep: 1 - .05 * onBow - .12 * onEdge * v, tap: tap(v, fit.stick, onEdge, rnd) };
  }
  function tap(v, [own, from, to], onEdge, rnd) {              // the stick: three notes of its own wood and a very short tick
    const parts = [], g = .035 * Math.pow(v / .75, 1.3) * (1 - .5 * onEdge), wooden = g * Math.pow(10, own / 20), step = Math.pow(10, (to - from) / 480); let quick = g * .22 * Math.pow(10, from / 20);
    for (const [f, l, t] of [[1130, .5, .03], [2870, .8, .022], [4900, .6, .016]]) parts.push({ f: f * (.99 + .02 * rnd()), alpha: 6.9 / t, L: wooden * l, R: wooden * l, phase: 0, delay: 0, onset: 0, kind: 3, w: 0 });
    for (let i = 0; i < 24; i++) { const f = 2500 * Math.pow(4.5, (i + rnd()) / 24), s = rnd() < .5 ? -1 : 1, q = quick * (.4 + rnd()); quick *= step; parts.push({ f, alpha: 900, L: s * q, R: s * q * (.7 + .6 * rnd()), phase: 0, delay: 0, onset: 0, kind: 3, w: 0 }); }
    return parts;
  }
  /* What the sine bank needs to know to keep this cymbal ringing. */
  const message = (c, ch, level, release) => ({ type: 'plate', ch, level, release, f: c.f, a: c.a, gl: c.gl, gr: c.gr, band: c.band, k: c.k, p: c.pow, up: c.up, skip: c.skip, rattle: c.rattle, main: c.main, wash: c.wash });
  return { CYMBALS, NB, OCTAVES, BELL, COMBS, X, buildCymbal, strike, message, pitch, height, shape };
})();
if (typeof module !== 'undefined' && module.exports) module.exports = CymbalModel; else window.CymbalModel = CymbalModel;
