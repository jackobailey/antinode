/* The video's cover: a drum just after a stick lands on it, worked out from how a skin really moves. node tools/cover.js out.png, for YouTube (3840 x 2160), or node tools/cover.js <folder>/cover.png play, at half the size and with a play button, for tools/pictures.py to put on the front page. */
const fs = require('fs'), zlib = require('zlib'), PLAY = process.argv[3] === 'play', S = PLAY ? 1.5 : 3, W = 1280 * S, H = 720 * S, px = new Float32Array(W * H * 3), RED = [255, 42, 20], WHITE = [255, 255, 255], BLACK = [0, 0, 0];
const clamp = (x, a = 0, b = 1) => Math.min(b, Math.max(a, x)), blend = (i, j, c, k) => { for (let n = 0, o = (j * W + i) * 3; n < 3; n++) px[o + n] += (c[n] - px[o + n]) * k; };
const around = (x, y, r, f) => { for (let j = Math.max(0, Math.floor(y - r - 1)); j <= Math.min(H - 1, y + r + 1); j++) for (let i = Math.max(0, Math.floor(x - r - 1)); i <= Math.min(W - 1, x + r + 1); i++) { const k = clamp(r + .5 - Math.hypot(i + .5 - x, j + .5 - y)); if (k > 0) f(i, j, k); } };
const dot = (x, y, r, c) => around(x * S, y * S, r * S, (i, j, k) => blend(i, j, c, k));
/* the skin: every way it can swing, set going by a hit at (r0, a0), a moment t later */
const J = (m, x) => { let s = 0; for (let i = 0; i < 400; i++) { const t = (i + .5) / 400 * Math.PI; s += Math.cos(m * t - x * Math.sin(t)); } return s / 400; }, tabs = {};
const bes = (m, x) => { const t = tabs[m] ||= Array.from({ length: 1602 }, (_, i) => J(m, i / 100)), k = Math.min(1600, x * 100), i = Math.floor(k); return t[i] + (t[i + 1] - t[i]) * (k - i); };
const Z = [[2.4048, 5.5201, 8.6537, 11.7915, 14.9309], [3.8317, 7.0156, 10.1735, 13.3237], [5.1356, 8.4172, 11.6198, 14.796], [6.3802, 9.761, 13.0152], [7.5883, 11.0647, 14.3725], [8.7715, 12.3386], [9.9361, 13.5893], [11.0864, 14.8213], [12.2251], [13.3543], [14.4755]];
const r0 = .28, a0 = 2.6, t = .36, soft = 9, modes = Z.flatMap((l, m) => l.map(z => [m, z, (m ? 2 : 1) * J(m, z * r0) / J(m + 1, z) ** 2 * Math.exp(-((z / soft) ** 2)) * Math.cos(z * t)]));
const f = (x, y) => { const r = Math.hypot(x, y), a = Math.atan2(y, x) - a0; return r >= 1 ? 0 : modes.reduce((s, [m, z, k]) => s + k * bes(m, z * r) * Math.cos(m * a), 0); };
/* where we stand */
const far = 3.4, ce = Math.cos(.72), se = Math.sin(.72), R = 540, cx = 640, cy = 545, pitch = .046, swing = .2, see = (x, y, z) => { const k = far / (far + y * ce - z * se); return [cx + x * R * k, cy - (y * se + z * ce) * R * k, k]; };
/* background dots, words */
const GLYPH = { A: '7E1111117E', E: '7F49494941', L: '7F40404040', M: '7F020C027F', N: '7F0408107F', O: '3E4141413E', P: '7F09090906', S: '4649494931' }, p = 21.6, rim = Array.from({ length: 6000 }, (_, i) => see(1.012 * Math.cos(i * Math.PI / 3000), 1.012 * Math.sin(i * Math.PI / 3000), 0));
const inside = (x, y) => { let c = false; for (let i = 0, j = 5980; i < 6000; j = i, i += 20) { const a = rim[i], b = rim[j]; if (a[1] > y !== b[1] > y && x < (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]) + a[0]) c = !c; } return c; };
for (let y = 10; y < 720; y += 20) for (let x = 10; x < 1280; x += 20) if (!(y > 28 && y < 214 && x > 28 && x < 1252) && !inside(x, y)) dot(x, y, 1.6, [30, 30, 30]);
[...'NO SAMPLES'].forEach((ch, i) => { if (GLYPH[ch]) for (let a = 0; a < 5; a++) for (let b = 0; b < 7; b++) if (parseInt(GLYPH[ch].substr(a * 2, 2), 16) >> b & 1) dot(57 + ((i > 2 ? i * 6 - 4 : i * 6) + a) * p, 58 + b * p, p * .455, WHITE); });
/* the skin's dots, bigger where it moves more, red where it is up */
const n = Math.ceil(1 / pitch), all = []; let top = 0; for (let j = n; j >= -n; j--) for (let i = -n; i <= n; i++) { const x = (i + .5) * pitch, y = (j + .5) * pitch; if (Math.hypot(x, y) > 1 - pitch * .75) continue; const v = f(x, y); top = Math.max(top, Math.abs(v)); all.push([x, y, v]); }
const [hx, hy] = see(r0 * Math.cos(a0), r0 * Math.sin(a0), 0), T = 25, B = 1.5 * T, ca = Math.cos(-.3), sa = Math.sin(-.3), wide = u => { const bead = u > 0 && u < 2 * B ? T * .66 * Math.sqrt(1 - ((u - B) / B) ** 2) : 0; return u < 1.55 * B ? bead : Math.max(bead, T * (.36 + .64 * Math.sin(clamp((u - 1.4 * B) / (T * 15)) * Math.PI / 2))); };
const under = (X, Y) => { const u = (X - hx) * ca + (Y - hy) * sa, v = Math.abs((Y - hy) * ca - (X - hx) * sa); return u > -6 && v < Math.max(wide(u), u < 30 ? wide(30 * clamp(u / 30, .25)) : 0) + 6; };      // mostly behind the stick
const at = (x, y) => see(x, y, f(x, y) / top * swing);
for (const [x, y, w] of all) {
  const v = w / top, [X, Y, k] = at(x, y); let hidden = under(X, Y);
  for (let s = .03; s < .7 && !hidden; s += .02) { const y2 = y - s, x2 = x * (far + y2 * ce) / (far + y * ce); if (Math.hypot(x2, y2) >= 1) break; hidden = at(x2, y2)[1] < Y - 1.5; }
  if (hidden) continue; const q = pitch / 2, gap = Math.min(...[[q, 0], [0, q]].map(([a, b]) => { const m = at(x + a, y + b), o = at(x - a, y - b); return Math.hypot(m[0] - o[0], m[1] - o[1]); })), h = clamp((v - .1) * 4.5); if (gap < 3.4) continue;
  dot(X, Y, Math.max(1.1, Math.min(pitch * R * k * (.13 + .33 * clamp(Math.abs(v)) ** .7), gap * .47)), WHITE.map((c, i) => c + (RED[i] - c) * h));
}
/* the rim, then the stick with a dark edge to stand it off */
const cover = new Float32Array(W * H); for (const [x, y] of rim) around(x * S, y * S, 3.5 * S, (i, j, k) => { cover[j * W + i] = Math.max(cover[j * W + i], k); }); cover.forEach((k, o) => { if (k) blend(o % W, Math.floor(o / W), WHITE, k); });
const edge = []; for (let u = 0; u < 900; u += .5) edge.push([u, wide(u)]);
const stick = (c, more) => { for (let j = 150 * S; j < 540 * S; j++) for (let i = 480 * S; i < W; i++) { { const x = (i + .5) / S - hx, y = (j + .5) / S - hy, u = x * ca + y * sa, v = Math.abs(y * ca - x * sa); if (u < -9 || v > T + more + 1) continue; if (u > 75) { const d = v - wide(u) - more; if (d > 1) continue; if (d < -1) { blend(i, j, c, 1); continue; } } } let k = 0; for (let a = 0; a < 4; a++) for (let b = 0; b < 4; b++) { const x = (i + (a + .5) / 4) / S - hx, y = (j + (b + .5) / 4) / S - hy, u = x * ca + y * sa, v = Math.abs(y * ca - x * sa); if (v > T + more + 1) break; if (more ? (u > 0 && v < wide(u) + more) || (u < 70 && u > -more && edge.some(([e, w], q) => q < 140 && Math.hypot(u - e, Math.max(0, v - w)) < more)) : v < wide(u)) k++; } if (k) blend(i, j, c, k / 16); } };
stick(BLACK, 6); stick(WHITE, 0);
if (PLAY) { const x = 1016, y = 574, r = 84, q = r * .2; dot(x, y, r + 11, BLACK); dot(x, y, r, WHITE); [7, 5, 3, 1].forEach((n, i) => { for (let k = 0; k < n; k++) dot(x + (i - 1.2) * q, y + (k - (n - 1) / 2) * q, q * .455, BLACK); }); }
/* out as a PNG */
const raw = Buffer.alloc(H * (W * 3 + 1)); for (let j = 0; j < H; j++) for (let i = 0; i < W * 3; i++) raw[j * (W * 3 + 1) + 1 + i] = Math.round(px[j * W * 3 + i]);
const crcs = Array.from({ length: 256 }, (_, n) => { for (let k = 0; k < 8; k++) n = n & 1 ? 0xEDB88320 ^ n >>> 1 : n >>> 1; return n; }), part = (name, d) => { const b = Buffer.concat([Buffer.from(name), d]), l = Buffer.alloc(4), e = Buffer.alloc(4); let c = -1; for (const v of b) c = crcs[(c ^ v) & 255] ^ c >>> 8; l.writeUInt32BE(d.length); e.writeUInt32BE((c ^ -1) >>> 0); return Buffer.concat([l, b, e]); }, head = Buffer.alloc(13); head.writeUInt32BE(W, 0); head.writeUInt32BE(H, 4); head[8] = 8; head[9] = 2;
fs.writeFileSync(process.argv[2], Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), part('IHDR', head), part('IDAT', zlib.deflateSync(raw, { level: 9 })), part('IEND', Buffer.alloc(0))]));
console.log(W, H, require('crypto').createHash('sha256').update(raw).digest('hex'));
