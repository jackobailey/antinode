/* Takes the pictures for the front page from the window itself, in both its looks: node tools/pictures.js <host program from tests/run.sh> <folder>     Then tools/pictures.py makes them ready. */
const { chromium } = require('playwright'), { execFileSync } = require('child_process'), fs = require('fs'), os = require('os'), path = require('path');
(async () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'antinode-')), html = JSON.parse(execFileSync(process.argv[2], [dir], { input: 'page\n', maxBuffer: 1e8 }).toString().split('\n')[0]), out = process.argv[3] + '/', b = await chromium.launch();
  for (const look of ['light', 'dark']) {
    const p = await b.newPage({ viewport: { width: 964, height: 568 }, deviceScaleFactor: 2 }); await p.goto('about:blank'); await p.setContent(html); await p.waitForFunction(() => window.antinode?.state); if ((await p.evaluate(() => document.documentElement.dataset.look) === 'black') !== (look === 'dark')) await p.locator('#look').click();
    fs.writeFileSync(out + 'name.svg', await p.evaluate(() => document.querySelector('#name').innerHTML));
    for (const [tab, name] of [['sound', 'sound'], ['patterns', 'nodes'], ['room', 'room']]) { await p.locator(`[data-tab=${tab}]`).click(); await p.mouse.move(480, 14); await p.evaluate(() => document.activeElement?.blur()); await p.waitForTimeout(3200); await p.screenshot({ path: `${out}${name}-${look}.png` }); } await p.close();
  }
  await b.close(); fs.rmSync(dir, { recursive: true });
})();
