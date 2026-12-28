/* Dots, put down straight as pixels. Everything in the window is drawn with small dots, thousands of them, and having the browser trace each
   as a shape is what a slow computer spends most of its time on. So the parts of a picture that stay put are drawn once and kept, and each
   frame starts from a copy of that and has only its lit dots added, with the same smooth edges. */
window.Dots = (() => {
'use strict';
const scratch = document.createElement('canvas'), pen = scratch.getContext('2d', { willReadFrequently: true }), sheets = new WeakMap(); let work = null;
const inks = {}, ink = css => { if (inks[css]) return inks[css]; const [r, g, b] = [1, 3, 5].map(i => parseInt(css.substr(i, 2), 16)); return inks[css] = { r, g, b, full: (255 << 24 | b << 16 | g << 8 | r) >>> 0 }; };
/* A canvas w by h at a scale of s. key says what the part that stays put depends on, and draw paints it, only when that has changed. */
function sheet(cv, w, h, s, key, draw) {
  const W = Math.max(1, Math.round(w * s)), H = Math.max(1, Math.round(h * s)); let q = sheets.get(cv); if (!q) sheets.set(cv, q = { g: cv.getContext('2d', { willReadFrequently: true }), key: null }); if (cv.width !== W || cv.height !== H) { cv.width = W; cv.height = H; q.key = null; }
  if (q.key !== key || q.s !== s) {
    if (scratch.width < W || scratch.height < H) { scratch.width = Math.max(W, scratch.width); scratch.height = Math.max(H, scratch.height); }
    pen.setTransform(1, 0, 0, 1, 0, 0); pen.clearRect(0, 0, W, H); pen.save(); pen.setTransform(s, 0, 0, s, 0, 0); draw(pen); pen.restore(); q.kept = new Uint32Array(pen.getImageData(0, 0, W, H).data.buffer); q.key = key; q.s = s;
  }
  if (!work || work.length < W * H) work = new Uint32Array(W * H * 1.25 | 0); q.W = W; q.H = H; q.px = work.subarray(0, W * H); q.px.set(q.kept); return q;
}
/* One dot, in a colour from ink. Pixels wholly inside it are filled a row at a time, and only those on its edge are worked out one by one. */
function dot(q, x, y, r, c) {
  const { px, W, H, s } = q, full = c.full; x *= s; y *= s; r *= s; r = r > .5 ? Math.sqrt(r * r - 1 / 12) : r;
  const out = r + .5, far = out * out, near = r > .5 ? (r - .5) * (r - .5) : -1, y0 = Math.max(0, Math.ceil(y - out - .5)), y1 = Math.min(H - 1, Math.floor(y + out - .5));
  for (let j = y0; j <= y1; j++) {
    const dy = j + .5 - y, d2 = dy * dy, a = far - d2; if (a <= 0) continue; const wide = Math.sqrt(a), solid = near > d2 ? Math.sqrt(near - d2) : -1, x0 = Math.max(0, Math.ceil(x - wide - .5)), x1 = Math.min(W - 1, Math.floor(x + wide - .5)), row = j * W;
    for (let i = x0; i <= x1; i++) {
      const dx = i + .5 - x; if (dx <= solid && dx >= -solid) { px[row + i] = full; continue; }
      const k = out - Math.sqrt(dx * dx + d2); if (k <= 0) continue; const was = px[row + i], under = was >>> 24, m = k < 1 ? k : 1;
      if (under === 255) px[row + i] = (255 << 24 | (was >> 16 & 255) + ((c.b - (was >> 16 & 255)) * m + .5 | 0) << 16 | (was >> 8 & 255) + ((c.g - (was >> 8 & 255)) * m + .5 | 0) << 8 | (was & 255) + ((c.r - (was & 255)) * m + .5 | 0)) >>> 0;
      else { const b = under / 255 * (1 - m), t = m + b, mix = n => Math.round((c[n ? n < 2 ? 'g' : 'b' : 'r'] * m + (was >> n * 8 & 255) * b) / t); px[row + i] = (Math.round(t * 255) << 24 | mix(2) << 16 | mix(1) << 8 | mix(0)) >>> 0; }
    }
  }
}
/* Put the finished picture on the screen. What comes back draws over it in the usual way. */
function show(q) { q.g.setTransform(1, 0, 0, 1, 0, 0); q.g.putImageData(new ImageData(new Uint8ClampedArray(q.px.buffer, 0, q.W * q.H * 4), q.W, q.H), 0, 0); q.g.setTransform(q.s, 0, 0, q.s, 0, 0); return q.g; }
return { sheet, ink, dot, show };
})();
