/* ---------- In the plugin ----------
   Runs at the end of window.js, inside it. The kit here is a picture of the plugin's kit: every change made here is sent there, and every change made there, by the host or by automation, is put in here. */
{
  const P = window.antinode, picture = E.hit, glow = new Map(), copyOf = v => JSON.parse(JSON.stringify(v)), kinds = new WeakMap(); let known = P.boot.state, letter = P.boot.letter, posts = 0, size = '', kept = '', fitted = () => {};
  /* Each piece has a number that both sides know it by. One that has been turned into something else is a new piece. */
  const number = (rows, l) => rows.forEach((w, i) => { w.id = l[i].ch; E.sawId(w.id); kinds.set(w, type(w)); }), renumber = () => { for (const w of Q.rows) { if (kinds.has(w) && kinds.get(w) !== type(w)) w.id = E.newId(); kinds.set(w, type(w)); } };
  number(Q.rows, known.rows); E.reseat();
  P.state = () => {
    renumber(); const s = copyOf(all()); s.rows.forEach((r, i) => { r.ch = Q.rows[i].id; }); known = s; P.post({ t: 'state', state: s, letter, post: ++posts });
    const v = JSON.stringify({ look: view.look, zoom: view.zoom, fold: view.fold }); if (v !== kept) { if (kept) P.post({ t: 'look', view: JSON.parse(v) }); fitted(); } kept = v;      // the next new Antinode opens looking like this one
  };
  const flush = () => { if (saving) keep(); };
  E.hit = (w, r, a, o = {}) => { flush(); if (!kinds.has(w) || kinds.get(w) !== type(w)) P.state(); const from = w.spot, h = picture(w, r, a, { ...o, hold: true }); if (!h) return h; P.post({ t: 'hit', ch: w.id, r, a, f: o.force || w.sound.force, id: h.id }); if (r !== from.r || a !== from.a) setTimeout(flush);      // somewhere else than last time: the host is told at once, as it may be writing it down
    if (!o.hold) setTimeout(() => E.letGo(h.id), 90); return h; };
  E.letGo = id => P.post({ t: 'up', id }); E.wake = () => {}; E.start = async () => {}; E.ringing = w => glow.get(w.id) || 0;
  /* While a hand is on something the host is told that the touch goes on, however still the hand is. Otherwise a host that is writing down what the knob does takes it back too soon. */
  let gripped = false; const grip = on => { if (on === gripped) return; gripped = on; flush(); P.post({ t: 'hold', on }); };
  addEventListener('pointerdown', e => { if (!e.button && e.target.closest?.('.knob, .mic, input[type=range]')) grip(true); }, true); for (const ev of ['pointerup', 'pointercancel', 'blur']) addEventListener(ev, () => grip(false)); addEventListener('pointermove', e => { if (gripped && !e.buttons) grip(false); });
  const same = (a, b) => JSON.stringify(a) === JSON.stringify(b);
  /* Only what is different from what this side last knew is taken over, so a knob in hand does not jump. */
  function adopt(s) {
    const was = known; known = s; const alike = s.rows.length === Q.rows.length && s.rows.every((r, i) => r.ch === Q.rows[i].id && r.sound[r.kind] === type(Q.rows[i]));
    if (!alike) { E.restore(s); number(Q.rows, s.rows); E.reseat(); mend(); past = []; future = []; turnedByHost.clear(); letHeld(); draw(); return; }
    s.rows.forEach((r, i) => {
      const w = Q.rows[i], k = was.rows.find(q => q.ch === r.ch) || {}, keys = Object.keys(r.sound).filter(f => !same(r.sound[f], k.sound?.[f])); for (const f of keys) w.sound[f] = copyOf(r.sound[f]);
      const byHost = (f, put) => turnedByHost.set(w.id + ' ' + f, { n: ++hostTurns, put: o => { const q = o.rows.find(q => q.id === w.id && q.sound[q.kind] === r.sound[r.kind]); if (q) put(q); } }); for (const f of keys) byHost(f, q => { q.sound[f] = copyOf(r.sound[f]); });
      const built = keys.filter(f => f !== 'force'); if (built.length) { const f = ['size', 'thick'].find(q => built.includes(q)) || built[0]; E.set(w, f, w.sound[f]); visOf(w).dirty = true; } for (const f of ['level', 'mute', 'note']) if (r[f] !== k[f]) { w[f] = r[f]; byHost(f, q => { q[f] = r[f]; }); }
      const moved = !same(r.spot, k.spot); if (moved) { w.spot = copyOf(r.spot); byHost('spot', q => { q.spot = copyOf(r.spot); }); const v = visOf(w); if (!v.top) { v.fig = figure(w, w.spot.r); v.a = w.spot.a; } } if (keys.length || moved || r.mute !== k.mute) syncPad(i);
    });
    let room = false; for (const k of ['volume', 'ring', 'room', 'close', 'over', 'away', 'space', 'walls', 'ceiling']) if (s[k] !== was[k]) { E.setKit(k, s[k]); room = true; turnedByHost.set(k, { n: ++hostTurns, put: o => { o[k] = s[k]; } }); } for (const [k, i] of [['overAt', 1], ['roomAt', 3]]) if (!same(s[k], was[k])) { E.moveMic(i, E.RM.MIDDLE + s[k][0], s[k][1]); room = true; for (const h of [0, 1]) if (s[k][h] !== was[k][h]) turnedByHost.set(k + h, { n: ++hostTurns, put: o => { o[k][h] = s[k][h]; } }); }
    if (s.apart !== was.apart) { S.apart = !!s.apart; outsOn(); }
    if (s.macros) { Q.macros = copyOf(s.macros); Q.maps = copyOf(s.maps || []); if (s.lfos) Q.lfos = copyOf(s.lfos); if (s.adsrs) Q.adsrs = copyOf(s.adsrs); drawMacroBar(); if (mapsOn()) drawMacros(); }
    Q.edited = s.edited; if (JSON.stringify(E.spots) && room) plan(); sync(); wake();
  }
  P.onnews = m => {
    if (m.state) { flush(); if (m.heard === posts) { letter = m.letter; adopt(m.state); } }      // written before what this side last said was read: it is out of date, and another is on its way
    if (m.hits && !document.hidden) for (const [ch, r, a, f] of m.hits) { const w = Q.rows.find(q => q.id === ch); if (!w) continue; const spot = w.spot, h = picture(w, r, a, { hold: true, force: f }); w.spot = spot; if (h) { excite(w, r, a, f, h.hit); if (view.tab === 'room') ring(w, f); wake(); } }
    if (m.glow) { glow.clear(); for (const [ch, v] of m.glow) glow.set(ch, v); E.onsound?.(); }
    if (m.macros) { liveMacros = m.macros; sync(); for (const w of Q.rows) visOf(w).dirty = true; wake(); if (mapsOn()) { onLcd = ''; paintLcd(performance.now()); if (sourcesOpen) drawSources(); } }
    if (m.learned && (m.learned.kind === 'cc' || m.learned.kind === 'at' || m.learned.kind === 'bend')) { const inn = m.learned, o = Q.maps[learnAt]; learnAt = -1; if (!o) return; remember(); o.src = { kind: inn.kind, id: inn.id | 0 }; if (mapsOn()) drawMacros(); save(); showHeld({ name: 'learn', text: () => srcName(o.src) }); }
  };
  /* The plugin's window is as big as this one, and changes with it. A web view that thinks it cannot be seen may keep the observer waiting, so P.state looks too. */
  fitted = () => { const w = $('win'), key = Math.ceil(w.offsetWidth - .01) + 'x' + Math.ceil(w.offsetHeight - .01); if (key === size) return; size = key; const [a, b] = key.split('x').map(Number); P.post({ t: 'size', w: a, h: b }); };
  new ResizeObserver(fitted).observe($('win')); fitted(); keepNow = () => { if (saving) keep(); };
  kept = JSON.stringify({ look: view.look, zoom: view.zoom, fold: view.fold });
}
