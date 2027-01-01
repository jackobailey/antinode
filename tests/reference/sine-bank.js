/* The synthesizer. No samples.
   Drums: sine oscillators and nothing else. Every hit starts its own set.
   Cymbals: one lasting set of sines per cymbal for the patterns below about 1.8 kHz, and a set of comb filters for the thousands above.
   Each hit adds to what is there, because metal is still ringing when the next stroke lands and strong ringing keeps moving energy
   from slow patterns to fast ones.
   Written as one self-contained function so the page can hand its source text to an AudioWorklet,
   run it on the page itself where worklets are missing, or run it in Node for tests. */
function sineBank(rate) {
  'use strict';
  const TAU = Math.PI * 2, STRIDE = 7, PART = 11, STEP = 64, MAX_VOICES = 20, FLOOR = 2e-5;
  const NB = 14;                                                       // cymbal energy is tracked in 14 half-octave bands from 160 Hz
  const plates = new Map(), many4 = () => new Float64Array(2048), at4 = new Int32Array(2048), c4 = many4(), s4 = many4(), l4 = many4(), r4 = many4();
  const seats = new Map(), LONG = 2 ** Math.ceil(Math.log2(rate * .13)), WRAP = LONG - 1;
  let voices = [], taps = [], leaving = [], waiting = [], clock = 0, seed = 1, level = 1, mixed = false;
  const rnd = () => (seed = (seed * 16807) % 2147483647) / 2147483647, block = () => new Float64Array(STEP);
  const busL = block(), busR = block(), combL = block(), combR = block(), low = block(), wireL = block(), wireR = block();
  const quickL = block(), quickR = block(), above = block(), around = block(), wash = block(), far = Array.from({ length: 6 }, block), fader = [1, 0, 0, 0, 0], faderTo = [1, 0, 0, 0, 0];

  function act(m) {
    if (m.type === 'hit') hit(m); else if (m.type === 'tap') tap(m);
    else if (m.type === 'plate') setPlate(m); else if (m.type === 'strike') strike(m);
    else if (m.type === 'damp') { const p = plates.get(m.ch); if (p) p.quiet = m.rate; }                  // closing the hi-hat, or grabbing a cymbal
    else if (m.type === 'place') place(m); else if (m.type === 'mics') { [m.close, m.over, m.room, m.tail, m.straight].forEach((x, i) => { faderTo[i] = x; if (!mixed) fader[i] = x; }); mixed = true; }
    else if (m.type === 'drop') { const s = seats.get(m.ch); const h = hums.get(m.ch); if (s && h) { h.aim.fill(0); s.hum = h; } plates.delete(m.ch); hums.delete(m.ch); seats.delete(m.ch); if (s) leaving.push(s); }
    else if (m.type === 'hum') setHum(m); else if (m.type === 'ring') ringTo = m.amount;
    else if (m.type === 'unschedule') waiting = [];
    else if (m.type === 'release') release(m.id);
    else if (m.type === 'tune') { for (const v of voices) if (v.drum === m.drum) v.tuneTo = m.main / v.main; const p = plates.get(m.ch); if (p) p.tuneTo = m.main / p.main; }
    else if (m.type === 'level') level = m.level; else if (m.type === 'loud') { const s = seats.get(m.ch), p = plates.get(m.ch); if (s) { s.loudTo = m.level; if (m.jump) s.loud = m.level; } if (p) p.levelTo = m.level; } else if (m.type === 'silence') silence();
  }
  /* ---------- Drums answering each other ----------
     A drum that was not hit still hums along with the one that was. Its sines never stop turning; a neighbour's hit only raises how far they swing.
     They swell in over a few hundredths of a second, so there is no second attack, and what a new hit adds is energy, so nothing can cancel. */
  const hums = new Map(), SWELL = 1 - Math.exp(-STEP / rate / .022); let ring = 0, ringTo = 0, ringWas = 0;
  function setHum(m) {
    const n = m.f.length, old = hums.get(m.ch), z = () => new Float64Array(n), h = { n, f: m.f, a: m.a, L: m.L, R: m.R, up: m.up, round: m.round, aim: z(), mid: z(), g: z(), x: z().fill(1), y: z(), on: false, size: 0 };
    if (old && old.n === n) {                                          // retuned or turned down while it hums: carry on from what is heard now
      h.aim = old.aim; h.x = old.x; h.y = old.y; h.on = old.on;
      for (let i = 0; i < n; i++) { const now = Math.abs(m.L[i]) + Math.abs(m.R[i]), k = now > 1e-9 ? (Math.abs(old.L[i]) + Math.abs(old.R[i])) / now : 0; h.mid[i] = old.mid[i] * k; h.g[i] = old.g[i] * k; }
    }
    hums.set(m.ch, h);
  }
  function stir(ch, add) { const h = hums.get(ch); if (!h || add.length !== h.n) return; for (let i = 0; i < h.n; i++) h.aim[i] = Math.hypot(h.aim[i], add[i]); h.on = true; }
  function stepHum(h, n) {
    let any = false, size = 0;
    for (let i = 0; i < h.n; i++) {
      h.aim[i] *= Math.exp(-h.a[i] * n / rate); h.mid[i] += (h.aim[i] - h.mid[i]) * SWELL; const g0 = h.g[i], g1 = h.g[i] = g0 + (h.mid[i] - g0) * SWELL, big = Math.abs(h.L[i]) + Math.abs(h.R[i]);
      if (Math.max(h.aim[i], h.mid[i], g0, g1) * big < 1e-6) continue; any = true;
      const w = TAU * h.f[i] / rate, c = Math.cos(w), s = Math.sin(w), l = h.L[i], r = h.R[i], u = h.up[i], o = h.round[i], dg = (g1 * ring - g0 * ringWas) / n; let x = h.x[i], y = h.y[i], g = g0 * ringWas;
      for (let k = 0; k < n; k++) { const e = y * g; busL[k] += e * l; busR[k] += e * r; above[k] += e * u; around[k] += e * o; const t = x * c - y * s; y = x * s + y * c; x = t; g += dg; }
      const fix = 1.5 - .5 * (x * x + y * y); h.x[i] = x * fix; h.y[i] = y * fix; size += (Math.max(Math.abs(l), Math.abs(r)) * g1 * ring) ** 2;
    }
    h.size = Math.sqrt(size); if (!any) { h.on = false; h.size = 0; h.aim.fill(0); h.mid.fill(0); h.g.fill(0); }
  }
  function release(id) {
    for (const v of voices) if ((id === undefined || v.id === id) && v.off < 0) v.off = v.t;
    for (const p of plates.values()) p.held = p.held.filter(h => id !== undefined && h.id !== id);
  }
  function silence() { for (const v of voices) { v.release = .03; if (v.off < 0) v.off = v.t; else v.off = Math.max(v.off, v.t - .001); v.choke *= .02; } for (const v of taps) v.fade = 200; for (const p of plates.values()) p.quiet = 40; for (const h of hums.values()) h.aim.fill(0); }
  function letDown(p, dt) {                                            // how much faster everything fades once the hand has let go
    let extra = p.quiet; if (!p.held.length && p.release < 19.5) extra += 6.91 / p.release;
    for (const h of p.held) h.left -= dt; if (p.held.length && p.held.some(h => h.left <= 0)) p.held = p.held.filter(h => h.left > 0);
    return extra;
  }
  function hold(p, m) { p.quiet = 0; p.held.push({ id: m.id, left: m.gate > 0 ? m.gate : Infinity }); if (p.held.length > 8) p.held.shift(); }

  /* ---------- Taps: the click of the stick on a cymbal, a few dozen sines that are gone in moments ---------- */
  function tap(m) {
    const n = m.parts.length / STRIDE, P = [], d = m.parts;
    for (let o = 0; o < n * STRIDE; o += STRIDE) { const w = TAU * d[o] / rate; if (w < 2.9) P.push({ c: Math.cos(w), s: Math.sin(w), a: d[o + 1], L: d[o + 2], R: d[o + 3], x: Math.cos(d[o + 4]), y: Math.sin(d[o + 4]), wait: Math.round(d[o + 5] * rate / STEP) }); }
    if (taps.length >= MAX_VOICES) taps.shift();
    taps.push({ P, fade: 0, seat: seat(m.ch) });
  }
  function stepTap(v, n) {
    let any = false;
    for (const q of v.P) {
      if (q.wait > 0) { q.wait--; any = true; continue; }
      const d = Math.exp(-(q.a + v.fade) / rate), c = q.c * d, s = q.s * d, l = q.L, r = q.R; let x = q.x, y = q.y; if ((x * x + y * y) * (l * l + r * r) < FLOOR * FLOOR) continue;
      any = true; for (let k = 0; k < n; k++) { quickL[k] += y * l; quickR[k] += y * r; const t = x * c - y * s; y = x * s + y * c; x = t; } q.x = x; q.y = y;
    }
    v.dead = !any;
  }

  /* ---------- Drums ----------
     Every hit starts its own set of sines. x, y: where each is in its swing. L, R: how loudly the close mics hear it.
     up, round: how loudly it carries upward, and all round on average, a metre away. */
  function hit(m) {
    const D = m.parts, P = [];
    for (let o = 0; o < D.length; o += PART) P.push({ f: D[o], a: D[o + 1], L: D[o + 2], R: D[o + 3], x: Math.cos(D[o + 4]), y: Math.sin(D[o + 4]), delay: D[o + 5], onset: D[o + 6], kind: D[o + 7], w: D[o + 8], up: D[o + 9], round: D[o + 10], g: -1, live: true });
    const own = hums.get(m.twin || m.ch); if (own) own.aim.fill(0);     // its own hit takes over from its humming
    if (m.stir) for (const [ch, add] of m.stir) stir(ch, add);
    for (const v of voices) if (m.hold && v.drum === m.drum) v.choke *= 1 - m.hold;   // the hand or stick deadens what was still ringing on that drum
    if (voices.length >= MAX_VOICES) voices.splice(voices.reduce((a, v, i) => v.loud < voices[a].loud ? i : a, 0), 1);   // drop the quietest
    voices.push({ id: m.id, P, t: 0, off: m.gate > 0 ? m.gate : -1, release: m.release, glide: m.glide, energy: 1, choke: 1, choked: 1, loud: 1, size: 0, tune: 1, tuneTo: 1, drum: m.drum, main: m.main, seat: seat(m.ch) });
  }
  /* Decay and release for one sine at time t since the hit. */
  function gain(v, q, t) {
    const u = t - q.delay; if (u < 0) return 0;
    let g = q.onset > 0 && u < q.onset ? .5 - .5 * Math.cos(Math.PI * u / q.onset) : 1;
    g *= Math.exp(-q.a * u);                                          // decay: every sine at its own speed
    if (v.off >= 0 && t > v.off) g *= Math.exp(-6.91 * (t - v.off) / v.release);
    return g;
  }
  /* A skin has one tension at a time: all the hits still ringing on a drum are bent by the one that pulls hardest, so an old one and a new one never beat against each other. */
  let taut = new Map();
  function tighten() { taut = new Map(); for (const v of voices) taut.set(v.drum, Math.max(taut.get(v.drum) || 0, v.glide * Math.pow(v.energy * v.choked * v.choked, .6))); }
  function stepHit(v, n) {
    const t1 = v.t + n / rate, bend = Math.sqrt(1 + taut.get(v.drum));
    v.tune += (v.tuneTo - v.tune) * .08; const c0 = v.choked; v.choked += (v.choke - v.choked) * .25;
    let any = false, wires = false, energy = 0, loud = 0, size = 0; low.fill(0);
    for (let i = 0; i < v.P.length; i++) {
      const q = v.P[i]; if (!q.live) continue;
      // The tension, and so the pitch, follows the energy left in the skin. The power .6 fits recorded toms.
      let f = q.f; if (q.kind <= 1) f *= bend * v.tune; else if (q.kind === 4) f += (rnd() - .5) * 900;
      if (f > rate * .46) { any = true; if (q.kind !== 4) q.live = false; continue; }
      const g0 = q.g < 0 ? gain(v, q, v.t) : q.g, g1 = gain(v, q, t1); q.g = g1; energy += q.w * g1 * g1;
      const big = Math.max(Math.abs(q.L), Math.abs(q.R)); loud += big * g1; size += big * g1 * big * g1;
      if (g0 === 0 && g1 === 0) { if (t1 > q.delay + .1) q.live = false; else any = true; continue; }
      if (big * g1 * v.choked < FLOOR && t1 > q.delay + q.onset + .005) { q.live = false; continue; }
      any = true;
      const w = TAU * f / rate, c = Math.cos(w), s = Math.sin(w), dg = (g1 * v.choked - g0 * c0) / n, l = q.L, r = q.R;
      let x = q.x, y = q.y, g = g0 * c0;
      if (q.kind === 0) { const u = q.up, o = q.round; for (let k = 0; k < n; k++) { const e = y * g; busL[k] += e * l; busR[k] += e * r; above[k] += e * u; around[k] += e * o; const xx = x * c - y * s; y = x * s + y * c; x = xx; g += dg; } }
      else {
        const wire = q.kind === 4, oL = wire ? wireL : quickL, oR = wire ? wireR : quickR; if (wire && !wires) { wires = true; wireL.fill(0); wireR.fill(0); }
        for (let k = 0; k < n; k++) { const e = y * g; oL[k] += e * l; oR[k] += e * r; const xx = x * c - y * s; y = x * s + y * c; x = xx; g += dg; }
      }
      const fix = 1.5 - .5 * (x * x + y * y); q.x = x * fix; q.y = y * fix;
      if (i === 0) for (let k = 0, a = Math.atan2(y, x) - w * n; k < n; k++) low[k] = Math.sin(a + w * k) * g1;
    }
    // The wires only touch the lower skin on part of each swing, so the rattle pulses with the lowest sine.
    if (wires) for (let k = 0; k < n; k++) { const e = .8 + .5 * low[k]; quickL[k] += wireL[k] * e; quickR[k] += wireR[k] * e; }
    v.energy = Math.min(1, energy); v.loud = loud * v.choked; v.size = Math.sqrt(size) * v.choked; v.t = t1; v.dead = !any;
  }

  /* ---------- Cymbals ----------
     x, y: each sine's swing, so x*x + y*y is its energy. gl, gr: how loudly it is heard. band: which band it belongs to. */
  function setPlate(m) {
    const old = plates.get(m.ch), n = m.f.length, same = old && old.n === n, p = {
      n, f: m.f, a: m.a, gl: m.gl, gr: m.gr, band: m.band, x: new Float64Array(n + 4), y: new Float64Array(n + 4), c: new Float64Array(n), s: new Float64Array(n), j: new Float64Array(n), u: new Float64Array(n), E: new Float64Array(NB), flow: new Float64Array(NB), grow: new Float64Array(NB),
      k: m.k, p: m.p, up: m.up, skip: m.skip, rattle: m.rattle, release: m.release, held: old ? old.held : [], quiet: old ? old.quiet : 0, tune: 1, tuneTo: 1, main: m.main, level: old ? old.level : m.level, levelTo: m.level, tick: 0 };
    if (old && !same) {                                                // resized: spread what is still ringing over the new set of sines
      const many = new Float64Array(NB); for (const b of p.band) many[b]++;
      for (let i = 0; i < n; i++) { const b = p.band[i], e = Math.sqrt(old.E[b] / many[b]), h = TAU * rnd(); p.x[i] = e * Math.cos(h); p.y[i] = e * Math.sin(h); p.u[i] = 1; }
      p.E.set(old.E); p.on = old.on;
    }
    p.wash = m.wash ? setWash(m.wash, old && old.wash) : null;
    if (same) { p.on = old.on; p.x.set(old.x); p.y.set(old.y); p.j.set(old.j); p.u.set(old.u); p.E.set(old.E); }
    for (let i = 0; i < n; i++) { const w = TAU * m.f[i] / rate; p.c[i] = Math.cos(w); p.s[i] = Math.sin(w); }
    plates.set(m.ch, p);
  }
  /* ---------- The wash: comb filters ----------
     Above a couple of kilohertz a cymbal has more patterns than anyone could list. A comb filter, a short echo fed back
     into itself, rings at a whole ladder of pitches at once, and a set of them packs in as many as their echo times add up to.
     So the echo times are chosen to give the metal's own count of patterns per hertz. The combs only supply the texture:
     how loud each half-octave is still comes from the energies above. */
  function setWash(w, old) {
    const N = w.D.length, q = { key: w.key, from: w.from, w: w.w, a: w.a, N, len: Int32Array.from(w.D, d => Math.max(8, Math.round(d * rate))), at: new Int32Array(N), g: new Float64Array(N), lp: new Float64Array(N), pole: 0, p: new Float64Array(NB), loop: new Float64Array(NB), K: new Float64Array(NB), G: new Float64Array(NB), G1: new Float64Array(NB), nb: NB - w.from, y: new Float64Array(N), sl: Float64Array.from(w.D, (_, i) => (i & 1 ? 1 : -1) / Math.sqrt(N)), sr: Float64Array.from(w.D, (_, i) => (i & 1 ? 1 : -1) * ([3, 6, 8, 13, 14].includes(i) ? -1 : 1) / Math.sqrt(N)), seen: 0 };
    q.start = new Int32Array(N); let tot = 0; for (let i = 0; i < N; i++) { q.start[i] = tot; tot += q.len[i]; } q.tot = tot; q.buf = new Float64Array(tot);
    // Each trip round a comb loses a little, more at high pitch, so the comb's ladder fades about as fast as the metal does.
    // A sound cannot fade faster than it goes round, so a very short decay is left to the band levels.
    const mean = tot / N / rate, slow = Math.min(w.lo, .35 / mean), lose = f => -Math.log(f) / mean, c = (pole, f) => (1 - pole) / Math.sqrt(1 - 2 * pole * Math.cos(TAU * f / rate) + pole * pole), want = Math.exp(-Math.min(w.hi - slow, .7 / mean) * mean);
    let lo = 0, hi = .95; for (let i = 0; i < 30; i++) { const m = (lo + hi) / 2; c(m, 10000) > want ? lo = m : hi = m; } q.pole = lo; q.loop.fill(slow);
    for (let i = 0; i < N; i++) q.g[i] = Math.exp(-slow * q.len[i] / rate);
    q.co = new Float64Array(q.nb * 20); q.zl = new Float64Array(q.nb * 8); q.zr = new Float64Array(q.nb * 8);
    for (let b = w.from; b < NB; b++) {
      const e0 = Math.min(rate * .4, 160 * Math.pow(2, b / 2)), e1 = Math.min(e0 * Math.SQRT2, rate * .47); q.loop[b] = lose(Math.exp(-slow * mean) * c(lo, Math.min(Math.sqrt(e0 * e1), rate * .45)));
      band8(q.co, (b - w.from) * 20, e0, e1); let k = 0; for (let i = 0; i < 400; i++) k += power(q.co, (b - w.from) * 20, (i + .5) / 800); q.K[b] = k / 400;
    }
    if (old && old.key === w.key) for (const k of ['buf', 'at', 'lp', 'p', 'zl', 'zr', 'G1']) q[k] = old[k];      // same cymbal, new settings: keep it ringing
    else if (old) { q.p.fill(1); fill(q, 0, 1); }
    return q;
  }
  /* An eighth-order Butterworth band-pass as four second-order sections, b0 b1 b2 a1 a2 each. Steep, so that a loud band does not spill over a quiet one. */
  function band8(co, o, f0, f1) {
    const w0 = Math.tan(Math.PI * f0 / rate), w1 = Math.tan(Math.PI * f1 / rate), bw = w1 - w0, c2 = w0 * w1;
    for (const [n, a] of [[0, 5 * Math.PI / 8], [2, 7 * Math.PI / 8]]) {    // each low-pass pole p becomes two: s*s - p*bw*s + c2 = 0
      const pr = Math.cos(a) * bw / 2, pi = Math.sin(a) * bw / 2, dr = pr * pr - pi * pi - c2, di = 2 * pr * pi, m = Math.sqrt(Math.hypot(dr, di)), th = Math.atan2(di, dr) / 2, rr = m * Math.cos(th), ri = m * Math.sin(th);
      [[pr + rr, pi + ri], [pr - rr, pi - ri]].forEach(([x, y], k) => { const A = 1 - 2 * x + x * x + y * y, i = o + (n + k) * 5; co[i] = bw / A; co[i + 2] = -bw / A; co[i + 3] = 2 * (x * x + y * y - 1) / A; co[i + 4] = (1 + 2 * x + x * x + y * y) / A; });
    }
  }
  function power(co, o, nu) { let g = 1; const c = Math.cos(TAU * nu), s = Math.sin(TAU * nu), c2 = Math.cos(2 * TAU * nu), s2 = Math.sin(2 * TAU * nu); for (let i = o; i < o + 20; i += 5) { const nr = co[i] + co[i + 2] * c2, ni = co[i + 2] * s2, dr = 1 + co[i + 3] * c + co[i + 4] * c2, di = co[i + 3] * s + co[i + 4] * s2; g *= (nr * nr + ni * ni) / (dr * dr + di * di); } return g; }
  /* Runs one channel through one band. */
  function filter(inp, out, co, o, z, zo, g0, dg, n) {
    const a0 = co[o], a3 = co[o + 3], a4 = co[o + 4], b0 = co[o + 5], b3 = co[o + 8], b4 = co[o + 9], c0 = co[o + 10], c3 = co[o + 13], c4 = co[o + 14], d0 = co[o + 15], d3 = co[o + 18], d4 = co[o + 19];
    let p0 = z[zo], p1 = z[zo + 1], q0 = z[zo + 2], q1 = z[zo + 3], r0 = z[zo + 4], r1 = z[zo + 5], s0 = z[zo + 6], s1 = z[zo + 7], g = g0;
    for (let k = 0; k < n; k++) {                                      // every section passes b0 (x - x two samples ago)
      const x = inp[k], u = x * a0 + p0; p0 = p1 - a3 * u; p1 = -x * a0 - a4 * u;
      const v = u * b0 + q0; q0 = q1 - b3 * v; q1 = -u * b0 - b4 * v;
      const w = v * c0 + r0; r0 = r1 - c3 * w; r1 = -v * c0 - c4 * w;
      const y = w * d0 + s0; s0 = s1 - d3 * y; s1 = -w * d0 - d4 * y;
      g += dg; out[k] += y * g;
    }
    z[zo] = p0; z[zo + 1] = p1; z[zo + 2] = q0; z[zo + 3] = q1; z[zo + 4] = r0; z[zo + 5] = r1; z[zo + 6] = s0; z[zo + 7] = s1;
  }
  /* A stroke lands: scale what is in the combs and stir in fresh random swing, as if every pattern got its own push. */
  function fill(q, keep, add) { const B = q.buf; for (let i = 0; i < q.tot; i++) B[i] = B[i] * keep + add * 3.4641 * (rnd() - .5); for (const z of [q.lp, q.zl, q.zr]) for (let i = 0; i < z.length; i++) z[i] *= keep; }
  function strikeWash(p, keep, E) {
    const q = p.wash; let old = 0, now = 0, pp = 0; for (let b = q.from; b < NB; b++) { const w = q.w[b] * q.w[b]; old += p.E[b] * keep * keep * w; now += E[b] * w; pp += q.p[b] * p.E[b] * w; p.E[b] = p.E[b] * keep * keep + E[b]; }
    let rho = now / (old + now + 1e-30); const avg = pp / (old / (keep * keep) + 1e-30); if (q.p[0] * (1 - rho) > 100 * avg) rho = 1 - 100 * avg / q.p[0];      // no more is kept than leaves the rumble below the bands, which fades more slowly, a hundred times as strong as they are
    if (!(avg > 1e-25) || rho > .9999) { q.p.fill(1); fill(q, 0, 1); q.G1.fill(0); q.zl.fill(0); q.zr.fill(0); } else { fill(q, Math.sqrt((1 - rho) / avg), Math.sqrt(rho)); for (let b = 0; b < NB; b++) { q.p[b] = q.p[b] / avg * (1 - rho) + rho; } for (let b = q.from; b < NB; b++) q.G1[b] *= Math.sqrt(avg); }
    q.jump = true;
  }
  function stepWash(p, n, extra, flow) {
    const q = p.wash, dt = n / rate, { N, len, start, at, g, lp, y, buf, co, zl, zr, sl, sr, G, G1 } = q, pole = q.pole, one = 1 - pole; let mix = 0, tot = 1e-30, any = 0;
    for (let b = q.from; b < NB; b++) { const w = p.E[b] * q.w[b] * q.w[b]; tot += w; mix += w * Math.min(1, flow[b] * .5); }
    let pa = 0; for (let b = q.from; b < NB; b++) pa += q.p[b] * p.E[b] * q.w[b] * q.w[b]; pa /= tot; if (tot < 1e-13) return;
    const fresh = Math.min(.5, mix / tot) * pa, amp = Math.sqrt(fresh * q.tot / (N * n)) * 3.4641;               // strong flow keeps stirring the patterns
    q.p[0] = q.p[0] * Math.exp(-2 * q.loop[0] * dt) + fresh; for (let b = q.from; b < NB; b++) { q.p[b] = q.p[b] * Math.exp(-2 * q.loop[b] * dt) + fresh; G[b] = q.w[b] * p.level * Math.sqrt(p.E[b] / (Math.max(q.p[b], pa * 1e-5) * q.K[b] + 1e-30)); if (q.jump) G1[b] = G[b]; } q.jump = false;
    const nb = q.nb, half = N >> 1, inv = 2 / half;
    for (let k = 0; k < n; k++) {
      let l = 0, r = 0, sum = 0, sum2 = 0; const x = amp ? amp * (rnd() - .5) : 0;
      for (let i = 0; i < N; i++) { const v = buf[start[i] + at[i]]; l += v * sl[i]; r += v * sr[i]; const f = lp[i] = v * one + lp[i] * pole; y[i] = f * g[i]; if (i < half) sum += y[i]; else sum2 += y[i]; }
      sum *= inv; sum2 *= inv; for (let i = 0; i < N; i++) { buf[start[i] + at[i]] = y[i] - (i < half ? sum : sum2) + (i & 2 ? x : -x); if (++at[i] === len[i]) at[i] = 0; }
      combL[k] = l; combR[k] = r;
    }
    for (let j = 0; j < nb; j++) { const g0 = G1[j + q.from], dg = (G[j + q.from] - g0) / n; filter(combL, busL, co, j * 20, zl, j * 8, g0, dg, n); filter(combR, busR, co, j * 20, zr, j * 8, g0, dg, n); }
    for (let b = q.from; b < NB; b++) G1[b] = G[b];
  }
  function strike(m) {
    const p = plates.get(m.ch); if (!p) return;
    if (m.amp.length === p.n) for (let i = 0; i < p.n; i++) { const a = m.amp[i], h = TAU * rnd(); p.x[i] = p.x[i] * m.keep + a * Math.cos(h); p.y[i] = p.y[i] * m.keep + a * Math.sin(h); }
    p.levelTo = m.level; hold(p, m);
    if (p.wash) strikeWash(p, m.keep, m.E); const top = p.wash ? p.wash.from : NB; for (let b = 0; b < top; b++) p.E[b] = 0; for (let i = 0; i < p.n; i++) p.E[p.band[i]] += p.x[i] * p.x[i] + p.y[i] * p.y[i];
    p.on = true;
  }
  function stepPlate(p, n) {
    const dt = n / rate, { E, flow, grow } = p; let tot = 0; for (let b = 0; b < NB; b++) tot += E[b];
    if (tot < 1e-11) { p.on = false; p.x.fill(0); p.y.fill(0); E.fill(0); return; }
    // Each band hands energy to those above it, faster the harder the metal is moving. This is what makes a crash bloom.
    const push = p.k * Math.pow(tot, p.p); grow.fill(0); let climb = 0;
    for (let b = 0; b < NB; b++) {
      const out = b < NB - 1 ? E[b] * (1 - Math.exp(-Math.min(push * p.up[b], .5 / dt) * dt)) : 0, into = Math.min((1 - p.skip) * climb, E[b] * .5);
      grow[b] += into - out; climb = p.skip * climb + out; flow[b] = (out + into) / (E[b] + 1e-20);
    }
    // Rivets bounce on the metal: they take energy from the slow bands and shake the fast ones with it, most noticeably as the ring dies away.
    if (p.rattle > 0) for (let b = 0; b < 6; b++) { const q = Math.min(E[b] * p.rattle * dt / (1 + tot * 40), E[b + 7] * .5 + 1e-13); grow[b] -= q; grow[b + 7] += q; }
    for (let b = 0; b < NB; b++) grow[b] = E[b] > 1e-16 ? Math.min(.5 * grow[b] / E[b], 1) : 0;                  // energy to amplitude
    const extra = letDown(p, dt); p.tune += (p.tuneTo - p.tune) * .08; const bend = p.tune - 1, l0 = p.level; p.level += (p.levelTo - p.level) * .2;
    const fresh = p.tick++ % 6 === 0; let m = 0;
    for (let i = 0; i < p.n; i++) {
      const b = p.band[i], e0 = p.x[i] * p.x[i] + p.y[i] * p.y[i], big = Math.abs(p.gl[i]) + Math.abs(p.gr[i]);
      if (e0 * big * big < 2e-11) { if (e0) p.x[i] = p.y[i] = 0; continue; }                         // far below hearing
      if (fresh) { const jolt = Math.sqrt(Math.min(1, flow[b] * 5)); p.j[i] = (rnd() - .5) * jolt; p.u[i] = rnd() * 2; }
      const w = TAU * p.f[i] / rate; if (w * p.tune > 2.9) continue;
      // Strong flow jostles each sine's pitch and share a little, so a hard crash turns to a roar and a soft one stays clear.
      const g = grow[b] > 0 ? grow[b] * p.u[i] : grow[b], d = Math.exp((-(p.a[i] + extra) * dt + g) / n), v = w * bend + p.j[i] / n, far = Math.abs(v) > .02, v1 = far ? Math.sin(v) : v, v2 = far ? Math.cos(v) : 1 - v * v / 2;
      at4[m] = i; c4[m] = d * (p.c[i] * v2 - p.s[i] * v1); s4[m] = d * (p.s[i] * v2 + p.c[i] * v1); l4[m] = p.gl[i] * l0; r4[m] = p.gr[i] * l0; m++;
    }
    for (let i = p.n; m & 3; i++, m++) { at4[m] = i; c4[m] = s4[m] = l4[m] = r4[m] = 0; }
    const X = p.x, Y = p.y; let top = NB;
    if (p.wash) { top = p.wash.from; for (let b = top; b < NB; b++) E[b] *= Math.exp(-2 * (p.wash.a[b] + extra) * dt + 2 * grow[b]); stepWash(p, n, extra, flow); }
    for (let b = 0; b < top; b++) E[b] = 0;
    for (let a = 0; a < m; a += 4) {                                    // four sines at a time
      const i0 = at4[a], i1 = at4[a + 1], i2 = at4[a + 2], i3 = at4[a + 3], ca = c4[a], cb = c4[a + 1], cc = c4[a + 2], cd = c4[a + 3], sa = s4[a], sb = s4[a + 1], sc = s4[a + 2], sd = s4[a + 3];
      const la = l4[a], lb = l4[a + 1], lc = l4[a + 2], ld = l4[a + 3], ra = r4[a], rb = r4[a + 1], rc = r4[a + 2], rd = r4[a + 3];
      let xa = X[i0], xb = X[i1], xc = X[i2], xd = X[i3], ya = Y[i0], yb = Y[i1], yc = Y[i2], yd = Y[i3], t = 0;
      for (let k = 0; k < n; k++) {
        busL[k] += ya * la + yb * lb + yc * lc + yd * ld; busR[k] += ya * ra + yb * rb + yc * rc + yd * rd;
        t = xa * ca - ya * sa; ya = xa * sa + ya * ca; xa = t; t = xb * cb - yb * sb; yb = xb * sb + yb * cb; xb = t;
        t = xc * cc - yc * sc; yc = xc * sc + yc * cc; xc = t; t = xd * cd - yd * sd; yd = xd * sd + yd * cd; xd = t;
      }
      X[i0] = xa; X[i1] = xb; X[i2] = xc; X[i3] = xd; Y[i0] = ya; Y[i1] = yb; Y[i2] = yc; Y[i3] = yd;
      E[p.band[i0]] += xa * xa + ya * ya; if (i1 < p.n) E[p.band[i1]] += xb * xb + yb * yb; if (i2 < p.n) E[p.band[i2]] += xc * xc + yc * yc; if (i3 < p.n) E[p.band[i3]] += xd * xd + yd * yd;
    }
  }

  /* ---------- Microphones ----------
     Every drum and cymbal has a seat in the room. Its close mic hears it at once. What it sends out goes into a short memory, and the
     overhead and room mics read that memory late, once for the straight path and once for each first bounce.
     The straight path from a cymbal to the overheads has a fader of its own: it is a cymbal's main microphone, so it stays when the room is turned down.
     The third output is what the whole kit pours into the room, for the page to turn into the later echoes. */
  function seat(ch) { let s = seats.get(ch); if (!s && ch !== undefined) seats.set(ch, s = { a: new Float32Array(LONG), b: new Float32Array(LONG), at: 0, paths: null, old: null, turn: 1, left: 1, right: 1, near: 1, carry: 1, air: 1, blend: 0, idle: LONG, loud: 1, loudTo: 1 }); return s; }
  function place(m) {
    const s = seat(m.ch), P = []; for (let i = 0; i < m.paths.length; i += 4) P.push({ from: m.paths[i], mic: m.paths[i + 1], late: Math.min(LONG - STEP, Math.round(m.paths[i + 2] * rate)), g: m.paths[i + 3] });
    if (s.paths && s.idle < LONG) { s.old = s.paths; s.turn = 0; }     // a mic has moved: slide from the old paths to the new ones
    s.paths = P; s.left = m.left; s.right = m.right; s.near = m.near; s.carry = m.carry; s.air = m.air; s.blend = m.blend;
  }
  function hear(s, d, n) {
    // The tap, the wires and the crowded top sit over the drum's own ring, and reach the room at a loudness of their own.
    if (d) { for (let k = 0; k < n; k++) { const q = (quickL[k] + quickR[k]) * .5 * s.air; above[k] += q; around[k] += q; } }
    for (let k = 0; k < n; k++) { busL[k] += quickL[k]; busR[k] += quickR[k]; }
    if (!d && s.blend > 0) { const own = Math.sqrt(1 - s.blend * s.blend); for (let k = 0; k < n; k++) { const l = busL[k], r = busR[k]; busL[k] = l * own + r * s.blend; busR[k] = r * own + l * s.blend; } }
    const A = d ? above : busL, B = d ? around : busR, l = s.left * s.near, r = s.right * s.near, c = s.carry, pos = s.at; let loud = 0;
    for (let k = 0; k < n; k++) { sumL[k] += busL[k] * l; sumR[k] += busR[k] * r; const x = s.a[pos + k] = A[k] * c, y = s.b[pos + k] = B[k] * c; loud += x * x + y * y; wash[k] += d ? y : (x + y) * .7071; }
    s.idle = loud > 1e-13 ? 0 : s.idle + n; s.at = (pos + STEP) & WRAP;
    if (!s.paths) return;
    if (s.old) { read(s, s.old, pos, n, 1 - s.turn, -1 / 8); read(s, s.paths, pos, n, s.turn, 1 / 8); s.turn += 1 / 8; if (s.turn > .999) s.old = null; } else read(s, s.paths, pos, n, 1, 0);
  }
  function read(s, P, pos, n, g0, slope) {
    for (const p of P) { const M = far[p.mic], B = p.from ? s.b : s.a, d = p.g * slope / STEP; let j = (pos - p.late) & WRAP, g = p.g * g0; for (let k = 0; k < n; k++) { M[k] += B[j] * g; g += d; j = (j + 1) & WRAP; } }
  }
  // Overheads miss most of the deepest bass: they are aimed mics hung well above the drums, and get a low cut besides.
  const cut = Array(8).fill(0), thin = 1 - Math.exp(-TAU * 49 / rate);
  function lowCut(x, i, n) { let a = cut[i], b = cut[i + 1]; for (let k = 0; k < n; k++) { a += (x[k] - a) * thin; const y = x[k] - a; b += (y - b) * thin; x[k] = y - b; } cut[i] = Math.abs(a) < 1e-15 ? 0 : a; cut[i + 1] = Math.abs(b) < 1e-15 ? 0 : b; }
  const sumL = block(), sumR = block(), clear = () => { busL.fill(0); busR.fill(0); quickL.fill(0); quickR.fill(0); };

  /* One drum or cymbal: everything ringing on it, then its microphones. */
  function play(s, p, n, h) {
    let any = false, skin = false; clear(); if (p && p.on) { stepPlate(p, n); any = true; }
    for (const v of taps) if (v.seat === s) { stepTap(v, n); any = true; }
    for (const v of voices) if (v.seat === s) { if (!skin) { skin = true; above.fill(0); around.fill(0); } stepHit(v, n); any = true; }
    if (h && h.on && (ring > 0 || ringWas > 0)) { if (!skin) { skin = true; above.fill(0); around.fill(0); } stepHum(h, n); any = true; }
    else if (h && h.on) { h.on = false; h.size = 0; h.aim.fill(0); h.mid.fill(0); h.g.fill(0); }
    if (skin) s.drum = true; else if (p) s.drum = false; else if (s.drum) { above.fill(0); around.fill(0); }
    if (s.drum) { s.loud += (s.loudTo - s.loud) * .2; if (Math.abs(s.loudTo - s.loud) < 1e-5) s.loud = s.loudTo; for (let k = 0; k < n; k++) { busL[k] *= s.loud; busR[k] *= s.loud; quickL[k] *= s.loud; quickR[k] *= s.loud; above[k] *= s.loud; around[k] *= s.loud; } }
    if (any || s.idle < LONG) hear(s, s.drum, n);
  }
  function step(L, R, at, n, T) {
    sumL.fill(0); sumR.fill(0); wash.fill(0); for (const m of far) m.fill(0);
    ringWas = ring; ring = Math.abs(ringTo - ring) < 1e-4 ? ringTo : ring + (ringTo - ring) * .12;
    tighten(); for (const [ch, s] of seats) play(s, plates.get(ch), n, hums.get(ch));
    if (leaving.length) { for (const s of leaving) play(s, null, n, s.hum); leaving = leaving.filter(s => s.idle < LONG || voices.some(v => v.seat === s) || taps.some(v => v.seat === s)); }      // taken out of the kit, but still ringing
    if (voices.some(v => v.dead)) voices = voices.filter(v => !v.dead); if (taps.some(v => v.dead)) taps = taps.filter(v => !v.dead);
    lowCut(far[0], 0, n); lowCut(far[1], 2, n); lowCut(far[4], 4, n); lowCut(far[5], 6, n);
    const g = fader, d = g.map((x, i) => { const to = x + (faderTo[i] - x) * .12; return (Math.abs(faderTo[i] - to) < 1e-5 ? faderTo[i] - x : to - x) / n; });
    for (let k = 0; k < n; k++) {
      L[at + k] = soft((sumL[k] * g[0] + far[0][k] * g[1] + far[2][k] * g[2] + far[4][k] * g[4]) * level); R[at + k] = soft((sumR[k] * g[0] + far[1][k] * g[1] + far[3][k] * g[2] + far[5][k] * g[4]) * level); if (T) T[at + k] = wash[k] * g[3] * level;
      g[0] += d[0]; g[1] += d[1]; g[2] += d[2]; g[3] += d[3]; g[4] += d[4];
    }
  }
  // Straight through until 0.7, then rounds off so that a pile-up of hits never clips harshly.
  const soft = x => { const a = Math.abs(x); return a < .7 ? x : Math.sign(x) * (.7 + .3 * Math.tanh((a - .7) / .3)); };

  return {
    // now: the audio clock, in seconds, at the first sample. Hits sent ahead with a time start on the nearest step (under 0.7 ms off).
    render(L, R, now, T) {
      for (let at = 0; at < L.length; at += STEP) {
        clock = (now || 0) + at / rate;
        if (waiting.length) { const due = clock + STEP / rate / 2; waiting = waiting.filter(m => m.at > due || (act(m), false)); }
        step(L, R, at, Math.min(STEP, L.length - at), T);
      }
    },
    message(m) {
      if (m.at > clock) waiting.push(m); else act(m);
    },
    levels() {
      const o = {}; let any = false; for (const [ch, p] of plates) if (p.on) { any = true; o[ch] = Float32Array.from(p.E, Math.sqrt); }
      for (const v of voices) { any = true; o[v.drum] = [Math.hypot(o[v.drum] ? o[v.drum][0] : 0, v.size)]; }
      for (const [ch, h] of hums) if (h.on && h.size > 0) { any = true; o[ch] = [Math.hypot(o[ch] ? o[ch][0] : 0, h.size)]; }
      for (const [ch, s] of seats) if (o[ch] && s.drum) o[ch][0] *= s.loud; return any ? o : null;
    },
    get count() { let n = 0; for (const p of plates.values()) if (p.on) for (let i = 0; i < p.n; i++) if (p.x[i]) n++; for (const v of voices) for (const q of v.P) if (q.live) n++; for (const v of taps) n += v.P.length; return n; }
  };
}
if (typeof module !== 'undefined' && module.exports) module.exports = sineBank;
