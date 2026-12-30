/* Takes the small moving pictures for the front page from the window itself, in both its looks, with the plugin's own engine behind it: node tools/gifs.js <host program from tests/run.sh> <folder> [scene ...]     Needs ffmpeg and gifsicle.
   Time in the window moves only a frame at a time, so every run gives the same film however slow the computer is. */
const { chromium } = require('playwright'), { spawn } = require('child_process'), fs = require('fs'), os = require('os'), path = require('path');
const FPS = 20, WIDE = 720, [, , program, out, ...only] = process.argv;
/* What each one shows: the part of the window, left, top, width and height, and what the hand does. */
const scenes = {
  hit: { part: [182, 226, 216, 144], go: async h => {
    const at = (r, a) => [290 + 47 * r * Math.cos(a), 304 + 47 * r * Math.sin(a)]; await h.jump(...at(1.5, .5)); await h.wait(.2);
    for (const [r, a] of [[.05, 0], [.5, .8], [.9, 2.5], [.62, 4.1]]) { await h.to(...at(r, a), .36); await h.tap(); await h.wait(.85); } await h.to(...at(1.5, .5), .4); await h.wait(.3);
  } },
  size: { part: [388, 34, 576, 480], go: async h => {
    const slider = await h.page.evaluate(() => { const e = document.querySelector('#sizer'), r = e.getBoundingClientRect(), k = (e.value - e.min) / (e.max - e.min); return [r.x + 7 + k * (r.width - 14), r.y + r.height / 2, r.x + 7, r.right - 7]; }), [x, y, a, b] = slider;
    await h.jump(x + 60, y - 70); await h.wait(.2); await h.to(x, y, .5); await h.down(); await h.to(a + (b - a) * .74, y, .9); await h.up(); await h.wait(1.9); await h.down(); await h.to(a + (b - a) * .24, y, 1.1); await h.up(); await h.wait(1.9); await h.down(); await h.to(x, y, .6); await h.up(); await h.wait(1);
  }, first: async h => { await h.page.mouse.click(482, 400); } },
  kits: { part: [0, 32, 580, 536], go: async h => {
    await h.jump(92, 548); const beat = [[36, 42], [], [42], [], [38, 42], [], [36, 42], [46]];
    for (const kit of ['rock', 'metal', 'funk', 'fusion', 'heavy', 'bigband']) { if (kit !== 'rock') { await h.kit(kit); } for (const l of beat) { for (const n of l) h.note(n, n === 42 ? .5 : .85); await h.wait(.15); } }
  } },
  nodes: { part: [388, 34, 576, 480], first: async h => { await h.page.mouse.click(482, 400); await h.page.locator('[data-tab=patterns]').click(); }, go: async h => {
    const knob = i => h.page.evaluate(i => { const r = document.querySelectorAll('#knobs .knob')[i].getBoundingClientRect(); return [r.x + r.width / 2, r.y + r.height / 2 + 8]; }, i); const [ax, ay] = await knob(0), [bx, by] = await knob(2);
    await h.jump(ax + 60, ay - 130); await h.wait(.2); await h.to(ax, ay, .6); await h.down(); await h.to(ax, ay + 70, .8); await h.up(); await h.wait(.6); await h.to(bx, by, .4); await h.down(); await h.to(bx, by - 60, .8); await h.up(); await h.wait(.8);
  } },
  room: { part: [62, 130, 456, 380], first: async h => { await h.page.locator('[data-tab=room]').click(); }, go: async h => {
    const mic = i => h.page.evaluate(i => { const r = document.querySelectorAll('.mic')[i].getBoundingClientRect(); return [r.x + r.width / 2, r.y + r.height / 2]; }, i); const [x, y] = await mic(3); h.beat = [[38], [], [], [], [], []];
    await h.jump(x + 70, y + 60); await h.wait(.4); await h.to(x, y, .5); await h.down(); await h.to(x + 60, y + 60, .9); await h.wait(.3); await h.to(x - 40, y + 130, 1); await h.wait(.4); await h.to(x, y, .9); await h.up(); await h.wait(.5);
  } },
  own: { part: [0, 226, 580, 342], first: h => h.choose('#kitpick', 'grunge'), go: async h => {
    const mid = q => h.page.evaluate(q => { const r = document.querySelector(q).getBoundingClientRect(); return [r.x + r.width / 2, r.y + r.height / 2 + 4]; }, q); await h.jump(330, 440); await h.wait(.4); await h.to(...await mid('#add'), .5); await h.press(); await h.add('drum:floor'); await h.wait(1);
    await h.to(...await mid('#save'), .4); await h.tap(); await h.wait(.4); for (const c of 'my kit') { await h.page.keyboard.type(c); await h.wait(.12); } await h.wait(.3); await h.to(...await mid('#keep'), .4); await h.tap(); await h.wait(1.4);
  } },
  outputs: { part: [386, 0, 578, 370], first: h => h.choose('#kitpick', 'grunge'), go: async h => { await h.jump(800, 110); await h.wait(.5); await h.to(938, 20, .6); await h.tap(); await h.wait(1.6); await h.tap(); await h.wait(.9); } },
};
/* The window's clock, and a pointer, since pictures of a page do not have one. */
const clock = `{ let now = 1000, id = 1, frames = []; const timers = new Map(); performance.now = () => now; Date.now = () => 1.7e12 + now; window.setTimeout = (f, d = 0, ...a) => { timers.set(id, { t: now + Math.max(0, +d || 0), f, a }); return id++; }; window.setInterval = (f, d, ...a) => { timers.set(id, { t: now + d, f, a, every: d }); return id++; }; window.clearTimeout = window.clearInterval = i => { timers.delete(i); };
  window.requestAnimationFrame = f => { frames.push([id, f]); return id++; }; window.cancelAnimationFrame = i => { frames = frames.filter(q => q[0] !== i); };
  window.__on = ms => { const t = now + ms; for (;;) { let best = null; for (const [i, q] of timers) if (q.t <= t && (!best || q.t < best[1].t)) best = [i, q]; if (!best) break; const [i, q] = best; now = Math.max(now, q.t); if (q.every) q.t += q.every; else timers.delete(i); q.f(...q.a); } now = t; const l = frames; frames = []; for (const [, f] of l) f(now); }; }
  window.__out = []; window.__plugin = { postMessage: s => __out.push(s) };`;
const pointer = `<svg id="hand" viewBox="0 0 14 21" style="position:fixed;left:0;top:0;width:14px;height:21px;z-index:99;pointer-events:none;overflow:visible;transform-origin:0 0"><path d="M1 1v15.2l3.6-3.4 2.3 5.5 2.7-1.1-2.3-5.4h5z" fill="#000" stroke="#fff" stroke-width="1.3" stroke-linejoin="round"/></svg>`;
async function film(browser, name, look) {
  const { part, go, first } = scenes[name], [x0, y0, w, hh] = part, dir = fs.mkdtempSync(path.join(os.tmpdir(), 'antinode-')), host = spawn(program, [dir]), waiting = []; let buf = ''; host.stdout.on('data', d => { buf += d; let i; while ((i = buf.indexOf('\n')) >= 0) { waiting.shift()(buf.slice(0, i)); buf = buf.slice(i + 1); } }); const ask = l => new Promise(y => { waiting.push(y); host.stdin.write(l + '\n'); });
  const html = JSON.parse(await ask('page')).replace(/<script>/, () => `<script>${clock}</script><script>`), page = await browser.newPage({ viewport: { width: 964, height: 568 }, deviceScaleFactor: w < 360 ? 4 : 2 });      // a whole number: the window makes its parts fit the screen's own dots
  page.on('pageerror', e => { console.error(name, e.message); process.exitCode = 1; }); await page.setContent(html); await page.waitForFunction(() => window.antinode?.state); await page.evaluate(() => document.fonts.ready.then(() => 1));
  let n = 0, x = 0, y = 0, small = 1, notes = [], rolling = false; const ease = k => k < .5 ? 4 * k ** 3 : 1 - (2 - 2 * k) ** 3 / 2;
  const step = async () => {
    for (const m of await page.evaluate(() => { const l = __out; __out = []; return l; })) await ask('hear ' + m);
    if (h.beat && rolling && n % 5 === 0) for (const k of h.beat[n / 5 % h.beat.length]) notes.push([k, .85]); const l = notes.length ? notes : [[0, 0]]; notes = []; for (const [i, [k, v]] of l.entries()) await ask(`play ${i === l.length - 1 ? 48000 / FPS - 256 * i : 256} ${k} ${v}`); const news = JSON.parse(await ask('news'));
    await page.evaluate(([m, ms, x, y, s]) => { if (m) antinode.told(m); __on(ms); const e = document.getElementById('hand'); if (e) e.style.transform = `translate(${x - 1}px,${y - 1}px) scale(${s})`; }, [news, 1000 / FPS, x, y, small]);
    if (rolling) await page.screenshot({ path: `${dir}/${String(n).padStart(4, '0')}.png`, clip: { x: x0, y: y0, width: w, height: hh } }); n++;
  };
  const h = { page, beat: null, wait: async s => { for (let i = Math.round(s * FPS); i > 0; i--) await step(); }, jump: async (a, b) => { x = a; y = b; await page.mouse.move(x, y); },
    to: async (a, b, s) => { const [c, d] = [x, y], k = Math.round(s * FPS); for (let i = 1; i <= k; i++) { const e = ease(i / k); x = c + (a - c) * e; y = d + (b - d) * e; await page.mouse.move(x, y); await step(); } }, down: async () => { small = .86; await page.mouse.down(); await step(); }, up: async () => { small = 1; await page.mouse.up(); await step(); }, tap: async () => { await h.down(); await step(); await h.up(); }, press: async () => { small = .86; await h.wait(.12); small = 1; },
    note: (k, v) => notes.push([k, v]), choose: (q, v) => page.evaluate(([q, v]) => { const e = document.querySelector(q); e.value = v; if (e.value !== v) throw new Error('no ' + v); e.dispatchEvent(new Event('change', { bubbles: true })); }, [q, v]), kit: async k => { await h.press(); await h.choose('#kitpick', k); }, add: v => h.choose('#add select', v) };
  if ((await page.evaluate(() => document.documentElement.dataset.look) === 'black') !== (look === 'dark')) await page.locator('#look').click(); if (first) await first(h); await page.mouse.move(480, 14); await page.evaluate(p => { document.activeElement?.blur(); document.body.insertAdjacentHTML('beforeend', p); }, pointer); await h.wait(4); n = 0; rolling = true; await go(h); host.stdin.end(); await page.close();
  const H = Math.round(WIDE * hh / w), r = 16, to = `${out}/${name}-${look}.gif`, run = (...a) => new Promise((yes, no) => spawn(a[0], a.slice(1).map(String), { stdio: 'inherit' }).on('close', c => c ? no(new Error(a[0] + ' ' + c)) : yes()));
  await run('ffmpeg', '-loglevel', 'error', '-y', '-f', 'lavfi', '-i', `color=black:s=${WIDE}x${H},format=gray,geq=lum='if(gt(hypot(max(0,max(${r}-X,X-${WIDE - 1 - r})),max(0,max(${r}-Y,Y-${H - 1 - r}))),${r}),0,255)'`, '-frames:v', 1, `${dir}/mask.png`);      // round corners
  await run('ffmpeg', '-loglevel', 'error', '-y', '-framerate', FPS, '-i', `${dir}/%04d.png`, '-loop', 1, '-i', `${dir}/mask.png`, '-filter_complex', `[0]scale=${WIDE}:${H}:flags=area,format=rgba[f];[1]format=gray[m];[f][m]alphamerge=shortest=1,split[a][b];[a]palettegen=max_colors=64:reserve_transparent=1[p];[b][p]paletteuse=dither=none:alpha_threshold=128`, `${dir}/big.gif`);
  await run('gifsicle', '-O3', '--no-warnings', '--logical-screen', `${WIDE}x${H + 48}`, `${dir}/big.gif`, '-o', to);      // clear space underneath: GitHub takes out every other way of keeping two pictures apart
  fs.rmSync(dir, { recursive: true }); console.log(`${name}-${look}: ${(n / FPS).toFixed(1)} s, ${WIDE} x ${H}, ${Math.round(fs.statSync(to).size / 1024)} KB`);
}
(async () => { const b = await chromium.launch(), todo = (only.length ? only : Object.keys(scenes)).flatMap(s => (process.env.LOOKS || 'light dark').split(' ').map(l => [s, l])); await Promise.all(Array.from({ length: 4 }, async () => { while (todo.length) await film(b, ...todo.shift()); })); await b.close(); })().catch(e => { console.error(e); process.exit(1); });
