/* Starter beats. Each row is a drum or a cymbal, a place to hit it and 16 steps.
   Steps: . rest, o soft, x normal, X loud. Places (optional): 0 centre to 9 edge, h hoop, - the row's own place. */
const BEATS = {
  rock: { name: 'Rock', bpm: 104, swing: 0, rows: [
    { drum: 'kick', r: .1, level: 1, steps: 'X.....x.x....o..' },
    { drum: 'snare', r: .15, level: .9, steps: '....X..o.o..X...', places: '-------7-8------' },
    { drum: 'tom', r: .13, level: .9, steps: '..............x.' },
    { drum: 'floor', r: .13, level: .95, steps: '...............X' },
    { cymbal: 'hat', r: .9, level: .42, steps: 'x.o.x...x.o.x...', places: '8-6-8---8-6-8---' },
    { cymbal: 'hat', r: .95, level: .5, sound: { open: .7 }, steps: '......x.........' },
    { cymbal: 'crash', r: .97, level: .55, steps: 'x...............' },
    { cymbal: 'ride', r: .6, level: .33, steps: '................' } ] },
  swing: { name: 'Swing', bpm: 84, swing: .5, rows: [
    { drum: 'kick', r: .1, level: .8, steps: 'o...o...o...o..x' },
    { drum: 'snare', r: .45, level: .8, steps: '...o.....x.o...o', places: '---7-----4-7---2' },
    { drum: 'tom', r: .17, level: .85, sound: { size: 27 }, steps: '................' },
    { drum: 'floor', r: .17, level: .9, steps: '.......o........' },
    { cymbal: 'ride', r: .62, level: .39, steps: 'x.Xxx.Xxx.Xxx.Xx', places: '6-576-576-576-57' },
    { cymbal: 'hat', r: .5, level: .25, steps: '..x...x...x...x.' },
    { cymbal: 'crash', r: .95, level: .34, sound: { size: 41, rivets: .6 }, steps: 'o...............' } ] },
  heavy: { name: 'Heavy', bpm: 76, swing: 0, rows: [
    { drum: 'kick', r: .05, level: 1.1, steps: 'X.xx..x..xX...x.' },
    { drum: 'snare', r: .12, level: 1, sound: { size: 38 }, steps: '........X......o' },
    { drum: 'floor', r: .13, level: .95, steps: '............o.x.' },
    { cymbal: 'china', r: .96, level: .8, steps: '....x...X...x...' },
    { cymbal: 'crash', r: .98, level: .6, sound: { size: 50 }, steps: 'X...............' },
    { cymbal: 'hat', r: .95, level: .45, sound: { open: .35 }, steps: '..x...x...x...x.' } ] },
  hands: { name: 'Hand drums', bpm: 106, swing: .12, rows: [
    { drum: 'conga', r: .55, level: .95, sound: { size: 25 }, steps: 'x.oX..xo.oX..xxo', places: '5-85--58-85--558' },
    { drum: 'conga', r: .45, level: 1, sound: { size: 34 }, steps: '....x..x....X...', places: '----4--2----4---' },
    { drum: 'frame', r: .35, level: .9, steps: 'X.....x...x.....', places: '2-----5---3-----' },
    { drum: 'frame', r: .9, level: 1.2, sound: { size: 26 }, steps: '..x.o.x.o.x.o.xx', places: '--9-8-9-8-9-8-97' },
    { cymbal: 'ride', r: .1, level: .8, steps: 'x..x..x...x.x...' },
    { cymbal: 'splash', r: .95, level: .7, steps: '..............x.' } ] },
  timpani: { name: 'Timpani', bpm: 92, swing: 0, rows: [
    { drum: 'timp', r: .74, level: .72, sound: { size: 74 }, steps: 'X.......x.......' },
    { drum: 'timp', r: .74, level: .72, sound: { size: 57 }, steps: '....x.......x.xX' },
    { drum: 'snare', r: .5, level: .75, steps: 'x.oox.oox.oooooX', places: '3-673-673-877543' },
    { drum: 'kick', r: .2, level: .8, sound: { size: 85, depth: 50 }, steps: 'X.........o.....' },
    { cymbal: 'crash', r: .98, level: .5, sound: { size: 53 }, steps: 'X.......o.......' },
    { cymbal: 'ride', r: .1, level: .8, steps: '......x.......x.' } ] }
};
const STEP_FORCE = { o: .38, x: .75, X: 1 };
function readBeat(row) {                                         // text to steps: null, or {f: force, r, a: where it lands}
  return [...row.steps].map((c, i) => { if (c === '.') return null; const p = row.places ? row.places[i] : '-'; return { f: STEP_FORCE[c], r: p === '-' ? row.r : p === 'h' ? 1.06 : +p / 10, a: .7 }; });
}
if (typeof module !== 'undefined' && module.exports) module.exports = { BEATS, readBeat };
