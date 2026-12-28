/* The player's own kits: what one is, and where they are kept. Nothing here knows about the screen.

   A saved kit is one plain JSON object that needs nothing else to play:
     { format: 'antinode-kit', version: 1, name, spill, room: {...}, rows: [ {...} ] }      (the very first ones say 'nodal-drum-kit', and are the same)
   room is every setting of the room and its mics, with `room` as the reverb knob. rows is every piece in full: kind, sound, spot, level, mute, note, seat.
   It is written by preset() and read by loadOwn() in engine.js. Anything that can make this sound can open the same kit, a plugin included; a plugin would only swap the store below for files.

   Here they are kept twice: in this browser, so they are there at once and without a connection, and in the player's own private part of the page's
   database, one document each, so they follow the player to other devices. The browser's copy marks what the database has not taken yet. */
window.Library = (() => {
'use strict';
const KEY = 'nodal-drum-kits', LONGEST = 15, copy = v => JSON.parse(JSON.stringify(v));      // fifteen letters is what the display holds
/* A name as it is kept: one line, no invisible characters, and empty unless there is something in it to see. */
const clean = s => { s = [...String(s ?? '').replace(/[\u200b\u200e\u200f\u202a-\u202e\u2060-\u2069\ufeff]/g, '').replace(/[\u0000-\u001f\u007f-\u009f\s]+/g, ' ').trimStart()].slice(0, LONGEST).join('').trimEnd(); return /[\p{L}\p{N}\p{P}\p{S}]/u.test(s) ? s : ''; }, same = (a, b) => a.toLowerCase() === b.toLowerCase();
const good = r => r && typeof r.id === 'string' && /^[\w-]{1,60}$/.test(r.id) && clean(r.name) && Array.isArray(r.kit?.rows) && r.kit.rows.length ? { id: r.id, name: clean(r.name), at: +r.at || 0, sent: !!r.sent, kit: r.kit } : null;
let kits = [], gone = [], shelf = null, told = () => {};               // gone: deleted here, but not yet in the database. shelf: the player's part of the database, once it answers

function look() { let d = null; try { d = JSON.parse(localStorage.getItem(KEY) || 'null'); } catch {} kits = (Array.isArray(d?.kits) ? d.kits : []).map(good).filter(Boolean); gone = Array.isArray(d?.gone) ? d.gone.filter(i => typeof i === 'string') : []; }
function keep() { try { localStorage.setItem(KEY, JSON.stringify({ kits, gone })); return true; } catch { return false; } }
look();
addEventListener('storage', e => { if (e.key === KEY) { look(); told(); } });      // the same page in another tab

const soon = (p, ms) => Promise.race([p, new Promise(r => setTimeout(r, ms, false))]), busy = new Map();
/* One write at a time for each kit, always of its newest state. */
function send(id) {
  const turn = (busy.get(id) || Promise.resolve()).then(async () => {
    if (!shelf) return false; const r = kits.find(k => k.id === id), at = r?.at;
    try {
      if (r) { if (!r.sent) await shelf.doc(id).set(copy({ name: r.name, at, kit: r.kit })); const now = kits.find(k => k.id === id); if (now && now.at === at) now.sent = true; }
      else if (gone.includes(id)) { await shelf.doc(id).delete(); gone = gone.filter(i => i !== id); }
      keep(); if (r) told(); return true;
    } catch { return false; }
  }); busy.set(id, turn); return turn;
}
/* What the database holds is the truth, except for what this browser has not managed to send yet. */
function merge(docs) {
  const there = docs.map(d => good({ ...d.data(), id: d.id, sent: true })).filter(r => r && !gone.includes(r.id)), has = new Map(there.map(r => [r.id, r]));
  for (const r of kits) if (!r.sent && !(has.get(r.id)?.at > r.at)) has.set(r.id, r);
  const next = [...has.values()], sign = l => l.map(r => [r.id, r.name, r.at, r.sent].join()).sort().join('|'); if (sign(next) === sign(kits)) return; kits = next; keep(); told();
}
const ready = (async () => {
  if (!window.claude?.use) return false;
  const [db, user] = await Promise.all([claude.use('db'), claude.use('user')]), me = db && await user?.id(); if (!me) return false;
  shelf = db.collection('data/users/' + me); let first = true;
  shelf.onSnapshot(s => { if (s.metadata.fromCache) return; merge(s.docs); if (first) { first = false; for (const r of kits) if (!r.sent) send(r.id); for (const id of gone) send(id); } }, () => { shelf = null; });
  return true;
})().catch(() => false);

const list = () => [...kits].sort((a, b) => a.name.localeCompare(b.name, undefined, { numeric: true, sensitivity: 'base' }));
const get = id => kits.find(r => r.id === id), named = name => { name = clean(name); return kits.find(r => same(r.name, name)); };
/* Save a kit under a name, over the one with this id if there is one. Says where it ended up: 'account', 'browser' or, if neither would take it, 'nowhere', and then nothing has changed. */
function save(name, kit, id) {
  const old = id && get(id), r = { id: old ? id : 'k' + Date.now().toString(36) + Math.random().toString(36).slice(2, 8), name: clean(name), at: Math.max(Date.now(), (old?.at || 0) + 1), sent: false, kit: { ...copy(kit), name: clean(name) } };
  kits = [...kits.filter(k => k.id !== r.id), r]; const here = keep(); told();
  const done = soon(ready.then(() => send(r.id)), here ? 5000 : 15000).then(there => {
    if (there || here) return there ? 'account' : 'browser';
    if (get(r.id)?.at === r.at) { kits = kits.filter(k => k.id !== r.id); if (old) kits.push(old); told(); } return 'nowhere';
  }); return { id: r.id, name: r.name, done };
}
const rename = (id, name) => { const r = get(id); return r && save(name, r.kit, id); };
function remove(id) { if (!get(id)) return; kits = kits.filter(r => r.id !== id); gone = [...gone, id].slice(-500); keep(); told(); send(id); }

return { LONGEST, clean, same, list, get, named, save, rename, remove, ready, set onchange(f) { told = f; } };
})();
