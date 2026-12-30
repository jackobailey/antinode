/* Draws the two badges at the top of the front page: node tools/badges.js <downloads> <version>
   .github/workflows/badges.yml runs this by itself, with the numbers from the releases. */
const fs = require('fs'), path = require('path'), out = path.join(__dirname, '../docs/images'), [, , downloads, version] = process.argv;
if (!/^\d+$/.test(downloads) || !/^\d+(\.\d+)+$/.test(version)) { console.error(`not a count and a version: ${downloads} ${version}`); process.exit(1); }
const wide = s => [...s].reduce((w, c) => w + (c === '.' ? 4 : c === ',' ? 4 : 7), 0);      // digits, a full stop and a comma in 11 px Verdana
const badge = (label, l, value) => {      // l: how wide the label's letters are
  const a = l + 10, b = wide(value) + 10, text = (x, w, s) => `<text x="${x}" y="14" textLength="${w}">${s}</text>`;
  return `<svg xmlns="http://www.w3.org/2000/svg" width="${a + b}" height="20" role="img" aria-label="${label}: ${value}"><title>${label}: ${value}</title><g shape-rendering="crispEdges"><rect width="${a}" height="20" fill="#161616"/><rect x="${a}" width="${b}" height="20" fill="#e02b18"/></g><g fill="#fff" font-family="Verdana,Geneva,DejaVu Sans,sans-serif" font-size="11">${text(5, l, label)}${text(a + 5, wide(value), value)}</g></svg>\n`;
};
fs.writeFileSync(path.join(out, 'downloads.svg'), badge('downloads', 59, (+downloads).toLocaleString('en-GB'))); fs.writeFileSync(path.join(out, 'version.svg'), badge('version', 41, version));
