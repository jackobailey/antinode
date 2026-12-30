"""Makes docs/images out of what tools/pictures.js took: python3 tools/pictures.py <folder>. Needs pillow, fonttools and brotli."""
import re, sys, pathlib
from PIL import Image, ImageChops, ImageDraw
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen
here = pathlib.Path(__file__).parent.parent; src = pathlib.Path(sys.argv[1]); out = here / 'docs/images'; out.mkdir(parents=True, exist_ok=True)
INK, PAPER, RED = '#161616', '#f4f4f2', '#e02b18'
def rounded(im, r):
    m = Image.new('L', (im.width * 4, im.height * 4), 0); ImageDraw.Draw(m).rounded_rectangle((0, 0, m.width - 1, m.height - 1), r * 4, fill=255); m = m.resize(im.size, Image.LANCZOS); im = im.convert('RGBA'); im.putalpha(m); return im
for name in ('sound', 'nodes', 'room'):
    for look in ('light', 'dark'):
        im = rounded(Image.open(src / f'{name}-{look}.png').convert('RGB'), 24); im.quantize(256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE).save(out / f'{name}-{look}.png', optimize=True)
d = re.search(r' d="([^"]+)"', (src / 'name.svg').read_text())[1]
# The name: black on white for a light page, white on a dark one. Some places show the light page's picture on a dark page, so that one brings its own white with it.
# PNGs, not SVGs: some browsers' own dark modes turn SVGs inside out, which made the white name the colour of the page.
UP = 7 / 36      # a little above the middle, which on GitHub's page leaves the same space over the letters as under them
def name(ink, paper, z=36, fine=4):
    big = z * fine; m, back = Image.new('L', (57 * big, 15 * big), 0), Image.new('L', (57 * big, 15 * big), 0); pen = ImageDraw.Draw(m)
    for x, y in re.findall(r'M([-\d.]+) ([-\d.]+)h', d): x, y = (float(x) + 5.005) * big, (float(y) + 4 - UP) * big; pen.ellipse((x - .41 * big, y - .41 * big, x + .41 * big, y + .41 * big), fill=255)
    if paper is not None: ImageDraw.Draw(back).rounded_rectangle((0, 0, back.width - 1, back.height - 1), 1.2 * big, fill=255)
    m, back = m.reduce(fine), back.reduce(fine); return Image.merge('LA', (Image.composite(Image.new('L', m.size, ink), Image.new('L', m.size, ink if paper is None else paper), m), ImageChops.lighter(m, back)))
name(255, None).save(out / 'antinode-dark.png', optimize=True); name(0, 255).save(out / 'antinode-light.png', optimize=True)
f = instantiateVariableFont(TTFont(here / 'plugin/window/HostGrotesk.woff2'), {'wght': 500}); glyphs, cmap, em = f.getGlyphSet(), f.getBestCmap(), f['head'].unitsPerEm
def words(text, x, y, size):
    z, pen = size / em, SVGPathPen(glyphs, lambda v: f'{v:.2f}'.rstrip('0').rstrip('.'))
    for c in text: g = cmap[ord(c)]; glyphs[g].draw(TransformPen(pen, (z, 0, 0, -z, x, y))); x += glyphs[g].width * z
    return pen.getCommands(), x
for os_, label in (('mac', 'Download for Mac'), ('windows', 'Download for Windows')):
    _, w = words(label, 0, 0, 17); W = round(w + 76)
    for look, back, ink in (('light', INK, '#ffffff'), ('dark', PAPER, INK)):
        p, _ = words(label, 48, 31, 17); (out / f'{os_}-{look}.svg').write_text(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} 50" width="{W}" height="50"><title>{label}</title><rect width="{W}" height="50" rx="8" fill="{back}"/><circle cx="29" cy="25" r="5" fill="{RED}"/><path d="{p}" fill="{ink}"/></svg>\n')
# the card that other sites show with a link to this page: 1280 by 640
im = Image.open(src / 'sound-light.png').convert('RGB'); h = 588; w = round(im.width * h / im.height); card = Image.new('RGB', (1280, 640), im.getpixel((960, 20))); card.paste(im.resize((w, h), Image.LANCZOS), ((1280 - w) // 2, 26), rounded(im.resize((w, h)), 12).getchannel('A')); card.quantize(256, dither=Image.Dither.NONE).save(out / 'card.png', optimize=True)
