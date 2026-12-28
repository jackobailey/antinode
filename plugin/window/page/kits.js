/* More kits, each built from the sizes of a real one that made its kind of music, and each in a room of its own. Named by the music.
   A piece is [type, across, deep or null, where it is hit, level, everything else about its sound, MIDI note], in inches as drummers count them.
   Cymbals have no depth. A room is what differs from the usual one: see HOUSE in engine.js. `room` in it is the reverb knob.
   The last list, where there is one, says which pad each piece sits on, so that toms step down from left to right. Without it the window seats them. */
(() => {
const cm = n => Math.round(n * 254) / 100, CYMBAL = ['hat', 'crash', 'ride', 'splash', 'china'];
const kit = (name, room, pieces, seats = []) => ({ name, room, rows: pieces.map(([t, d, deep, r, level, more, note], i) => { const c = CYMBAL.includes(t); return { [c ? 'cymbal' : 'drum']: t, r, level, note, seat: seats[i], sound: { size: cm(d), ...(c ? {} : { depth: cm(deep) }), ...more } }; }) });

Object.assign(BEATS, {
  /* Small drums with cloths laid over the skins and wool in the bass drum, close mics, a big soft studio. */
  sixties: kit('Sixties', { space: .62, walls: .4, close: 1.3, over: .9, away: .5, room: .12 }, [
    ['kick', 22, 14, .1, 1.05, { tight: .95, muffle: .5 }], ['snare', 14, 5, .2, .95, { tight: .92, muffle: .4, snares: .42 }],
    ['tom', 13, 9, .13, 1, { tight: .86, muffle: .5 }], ['floor', 16, 16, .13, 1.05, { tight: .84, muffle: .5 }],
    ['hat', 14, null, .9, .42, {}], ['hat', 14, null, .95, .5, { open: .6 }], ['crash', 18, null, .95, .5, { thick: .9, rivets: .25 }], ['ride', 20, null, .7, .40, { thick: .95 }] ]),
  /* A 26 inch bass drum with nothing in it, toms a third apart, in a tall hard hall with the far mics doing the work. */
  hardrock: kit('Hard rock', { space: .6, walls: .84, ceiling: .8, close: .85, over: 1, away: 1.6, roomAt: [1, 4.2], room: .27 }, [
    ['kick', 26, 14, .16, 1.2, { tight: 1.18, force: .9 }], ['snare', 14, 6.5, .15, .95, { tight: 1.02, snares: .45, force: .9 }],
    ['tom', 14, 10, .13, 1.05, { tight: 1.15, force: .85 }, 48], ['floor', 16, 16, .13, 1.1, { tight: 1.16, force: .85 }, 43], ['floor', 18, 16, .13, 1.1, { tight: 1.06, force: .85 }, 41],
    ['hat', 15, null, .92, .44, { thick: 1.15 }], ['hat', 15, null, .95, .48, { thick: 1.15, open: .7 }], ['crash', 16, null, .97, .5, {}], ['crash', 18, null, .97, .48, {}], ['ride', 24, null, .65, .34, { thick: 1.1 }] ]),
  /* Thick shells tuned tight and dry, a cracking snare, bright cymbals, everything close. */
  punk: kit('Punk', { space: .38, walls: .42, close: 1.1, over: 1, away: .55, room: .14 }, [
    ['kick', 20, 20, .05, 1.1, { tight: 1.02, muffle: .5, force: .85 }], ['snare', 14, 5.5, .12, .95, { tight: 1.5, snares: .3, force: .9 }],
    ['tom', 12, 8, .13, .95, { tight: 1.22, muffle: .14, force: .85 }, 48], ['floor', 14, 12, .13, 1, { tight: 1.16, muffle: .14, force: .85 }, 45], ['floor', 16, 14, .13, 1, { tight: 1.06, muffle: .14, force: .85 }, 41],
    ['hat', 14, null, .92, .42, {}], ['hat', 14, null, .95, .48, { open: .65 }], ['crash', 18, null, .97, .55, { thick: .9 }], ['crash', 19, null, .97, .55, { thick: .9 }], ['china', 18, null, .96, .6, {}], ['ride', 21, null, .6, .42, {}] ], [2, 8, 6, 9, 10, 4, 5, 0, 1, 7, 3]),
  /* A ringing, very tight snare, high toms that step down in pitch, small fast cymbals. */
  newwave: kit('New wave', { space: .5, walls: .7, close: 1, over: 1.1, away: 1, room: .2 }, [
    ['kick', 22, 18, .08, 1.1, { tight: 1.08, muffle: .35 }], ['snare', 14, 5, .2, .9, { tight: 1.58, snares: .28 }],
    ['tom', 10, 8, .13, .9, { tight: 1.28 }, 50], ['tom', 12, 8, .13, .92, { tight: 1.26 }, 48], ['tom', 13, 9, .13, .94, { tight: 1.2 }, 47], ['floor', 16, 16, .13, 1, { tight: 1.16 }, 43],
    ['hat', 13, null, .88, .40, { thick: 1.05 }], ['splash', 8, null, .95, .55, {}], ['crash', 16, null, .97, .5, { thick: .88 }], ['crash', 18, null, .97, .52, { thick: .88 }], ['ride', 22, null, .3, .41, { thick: 1.15, bell: 1.3 }] ], [2, 9, 5, 6, 7, 10, 8, 4, 0, 1, 3]),
  /* The big one. Two short single toms, two deep ones, everything tuned open and clear. */
  prog: kit('Prog', { space: .55, walls: .55, close: 1.1, over: 1.1, away: .9, room: .2 }, [
    ['kick', 24, 14, .08, 1.05, { tight: 1.12, muffle: .35 }], ['snare', 14, 5.5, .2, .92, { tight: 1.3, snares: .34 }],
    ['tom', 8, 5.5, .13, .9, { tight: 1.14, decay: .85 }, 60], ['tom', 10, 6.5, .13, .9, { tight: 1.12, decay: .9 }, 50], ['tom', 12, 8, .13, .92, { tight: 1.08 }, 48], ['tom', 15, 12, .13, .96, { tight: 1.06 }, 45], ['floor', 18, 16, .13, 1, { tight: 1.02 }, 41],
    ['hat', 13, null, .9, .42, {}], ['crash', 18, null, .97, .52, {}], ['crash', 20, null, .97, .62, {}], ['ride', 22, null, .55, .35, { thick: 1.2, bell: 1.2 }], ['china', 18, null, .96, .6, {}] ], [2, 9, 4, 5, 6, 7, 10, 8, 0, 1, 3, 11]),
  /* Four big drums, low and hit hard, with far mics five metres back in a room like a small gym. */
  grunge: kit('Grunge', { space: .74, walls: .62, ceiling: .52, close: .85, over: 1, away: 1.5, roomAt: [1.3, 5], room: .28 }, [
    ['kick', 24, 16, .06, 1.15, { tight: .98, muffle: .3, force: .95 }], ['snare', 14, 6.5, .12, 1, { tight: 1.06, snares: .36, force: .95 }],
    ['tom', 15, 12, .13, 1, { tight: .96, muffle: .1, force: .9 }], ['floor', 18, 16, .13, 1.05, { tight: .88, muffle: .1, force: .9 }],
    ['hat', 15, null, .92, .42, {}], ['hat', 15, null, .95, .5, { open: .75, force: .85 }], ['crash', 18, null, .98, .56, { force: .85 }], ['crash', 20, null, .98, .56, { force: .85 }], ['ride', 22, null, .65, .42, {}] ], [1, 7, 4, 8, 3, 6, 0, 2, 5]),
  /* Deep drums struck dead centre: a low clicking bass drum, a thick snare and four short racks. */
  metal: kit('Metal', { space: .6, walls: .58, close: 1.12, over: .9, away: .8, room: .18 }, [
    ['kick', 24, 16, .02, 1.2, { tight: .92, muffle: .62, force: .95 }], ['snare', 14, 8, .1, .92, { tight: .98, snares: .4, muffle: .08, force: .95 }],
    ['tom', 10, 10, .12, .95, { tight: 1.02, muffle: .2, force: .9 }, 50], ['tom', 12, 11, .12, .97, { tight: .98, muffle: .2, force: .9 }, 48], ['tom', 14, 13, .12, 1, { tight: .95, muffle: .2, force: .9 }, 47], ['tom', 16, 15, .12, .96, { tight: .92, muffle: .2, force: .9 }, 45], ['floor', 18, 16, .12, .95, { tight: .85, muffle: .2, force: .9 }, 41],
    ['hat', 14, null, .92, .42, { thick: 1.1 }], ['hat', 14, null, .95, .48, { thick: 1.1, open: .5 }, 46], ['crash', 16, null, .98, .55, { thick: 1.1 }], ['crash', 18, null, .98, .55, { thick: 1.1 }], ['china', 20, null, .96, .6, {}] ], [2, 9, 5, 6, 7, 10, 11, 4, 8, 0, 1, 3]),

  /* Odd drums from different makers in a low basement: blankets in the bass drum, tape on the wires, the floor tom on a G. */
  soul: kit('Soul', { space: .24, walls: .36, ceiling: .3, close: 1.22, over: .95, away: .8, room: .16 }, [
    ['kick', 20, 14, .12, 1.25, { tight: 1, muffle: .72 }], ['snare', 14, 5, .2, .98, { tight: 1.16, muffle: .34, snares: .22 }],
    ['tom', 12, 8, .14, 1, { tight: .98, muffle: .3 }], ['floor', 16, 16, .14, 1.05, { tight: .99, muffle: .3 }],
    ['hat', 14, null, .88, .42, {}], ['hat', 14, null, .95, .48, { open: .5 }, 46], ['crash', 16, null, .95, .5, { thick: .9 }], ['ride', 20, null, .65, .39, {}] ]),
  /* Snare and small bass drum both cranked up, a blanket over the bass drum, crisp heavy hats, a dry room. */
  funk: kit('Funk', { space: .3, walls: .34, close: 1.2, over: .9, away: .6, room: .12 }, [
    ['kick', 20, 14, .1, 1.08, { tight: 1.26, muffle: .5 }], ['snare', 14, 5, .18, .95, { tight: 1.46, muffle: .12, snares: .34 }],
    ['tom', 13, 9, .14, .95, { tight: 1.14, muffle: .15 }], ['floor', 16, 16, .14, 1, { tight: 1.1, muffle: .15 }],
    ['hat', 14, null, .86, .41, { thick: 1.2 }], ['hat', 14, null, .94, .5, { thick: 1.2, open: .5 }, 46], ['crash', 17, null, .96, .5, { thick: .92 }], ['ride', 20, null, .55, .41, { thick: 1.1, bell: 1.2 }] ]),
  /* Everything low, taped and dead in a curtained booth, so the hats do the talking. */
  disco: kit('Disco', { space: .2, walls: .06, close: 1.2, over: .75, away: .2, room: .06 }, [
    ['kick', 22, 16, .06, 1.3, { tight: .98, muffle: .74 }], ['snare', 14, 6.5, .15, 1.05, { tight: .82, muffle: .52, snares: .4 }],
    ['tom', 10, 7, .13, 1.05, { tight: .92, muffle: .44 }, 50], ['tom', 12, 8, .13, 1.05, { tight: .88, muffle: .44 }, 48], ['floor', 16, 15, .13, 1.1, { tight: .84, muffle: .44 }],
    ['hat', 14, null, .88, .46, {}], ['hat', 14, null, .95, .54, { open: .55 }, 46], ['crash', 16, null, .96, .5, { thick: .9 }], ['ride', 20, null, .6, .46, {}] ], [1, 7, 4, 5, 8, 3, 6, 0, 2]),
  /* The snare with its wires off and pulled as tight as it goes, so it rings like a timbale. Short dry toms, crashes, no ride. */
  reggae: kit('Reggae', { space: .3, walls: .25, close: 1.12, over: .8, away: .5, room: .14 }, [
    ['kick', 22, 14, .1, 1.3, { tight: .92, muffle: .62 }], ['snare', 14, 6.5, .22, 1, { tight: 1.66, snares: 0, decay: 2.6 }],
    ['tom', 12, 8, .14, 1, { tight: 1.24, muffle: .28 }, 48], ['tom', 13, 9, .14, 1, { tight: 1.18, muffle: .28 }, 47], ['floor', 16, 16, .14, 1.05, { tight: 1.12, muffle: .28 }],
    ['hat', 14, null, .86, .46, { thick: 1.05 }], ['hat', 14, null, .94, .5, { thick: 1.05, open: .4 }, 46], ['crash', 14, null, .96, .5, {}], ['crash', 16, null, .96, .5, {}], ['crash', 18, null, .96, .62, {}] ], [2, 8, 5, 6, 9, 4, 7, 0, 1, 3]),
  /* A pocket-sized kit tuned low: a 16 inch bass drum, a 13 inch floor tom and a crisp snare. */
  hiphop: kit('Hip-hop', { space: .26, walls: .5, close: 1.15, over: .8, away: .8, room: .14 }, [
    ['kick', 16, 14, .08, 1.2, { tight: .74, muffle: .4 }], ['snare', 14, 5, .16, 1, { tight: 1.22, muffle: .24, snares: .4 }],
    ['tom', 10, 7, .13, 1, { tight: .92, muffle: .24 }], ['floor', 13, 13, .13, 1.05, { tight: .82, muffle: .24 }],
    ['hat', 14, null, .88, .44, { thick: .95 }], ['hat', 14, null, .95, .5, { thick: .95, open: .5 }, 46], ['crash', 17, null, .96, .5, { thick: .88 }], ['ride', 20, null, .6, .37, { thick: .92, rivets: .15 }] ]),

  /* Small drums tuned high and left to ring, two big thin rides, one with rivets, heard mostly from above. */
  bebop: kit('Bebop', { space: .42, walls: .58, close: .85, over: 1.15, away: 1, room: .2 }, [
    ['kick', 20, 14, .2, 1.25, { tight: 1.4, force: .7 }], ['snare', 14, 5.5, .35, 1.2, { tight: 1.26, snares: .34, force: .7 }],
    ['tom', 12, 8, .15, 1.15, { tight: 1.36, force: .7 }], ['floor', 14, 14, .15, 1.2, { tight: 1.3, force: .7 }],
    ['ride', 20, null, .62, .38, { thick: .88 }], ['ride', 22, null, .7, .13, { thick: .84, rivets: .55 }], ['hat', 14, null, .5, .26, { thick: .9 }], ['crash', 18, null, .93, .5, { thick: .85 }] ], [3, 5, 4, 7, 6, 0, 2, 1]),
  /* A big shallow bass drum, two floor toms and a hard, tight snare that has to reach the back of the hall. */
  bigband: kit('Big band', { space: .78, walls: .52, close: 1, over: 1.1, away: 1.1, room: .24 }, [
    ['kick', 24, 14, .18, 1.08, { tight: 1.26, muffle: .16 }], ['snare', 14, 5, .25, .92, { tight: 1.46, snares: .36, force: .85 }],
    ['tom', 13, 9, .15, .92, { tight: 1.26 }], ['floor', 16, 16, .15, .96, { tight: 1.22 }, 43], ['floor', 16, 16, .15, .96, { tight: 1.04 }, 41],
    ['hat', 14, null, .86, .42, {}], ['ride', 20, null, .62, .37, {}], ['splash', 6, null, .95, .75, {}], ['crash', 18, null, .96, .52, { thick: .88 }], ['crash', 18, null, .96, .52, { thick: 1 }] ], [1, 8, 5, 6, 9, 7, 3, 4, 0, 2]),
  /* Four clean toms down in even steps, lightly taped, close and tidy. */
  fusion: kit('Fusion', { space: .36, walls: .4, close: 1.1, over: 1, away: .6, room: .14 }, [
    ['kick', 22, 14, .1, 1.05, { tight: 1.05, muffle: .55 }], ['snare', 14, 5.5, .25, .92, { tight: 1.22, muffle: .12, snares: .38 }],
    ['tom', 10, 7.5, .13, .95, { tight: 1.08, muffle: .2 }, 50], ['tom', 12, 8, .13, .97, { tight: 1.04, muffle: .2 }, 48], ['floor', 14, 12, .13, 1, { tight: 1.06, muffle: .2 }, 45], ['floor', 16, 14, .13, 1.02, { tight: .98, muffle: .2 }, 41],
    ['hat', 14, null, .88, .42, { thick: .95 }], ['hat', 14, null, .92, .48, { thick: .95, open: .4 }, 46], ['crash', 18, null, .95, .5, { thick: .85 }], ['ride', 20, null, .6, .32, { thick: .95 }] ], [5, 8, 1, 2, 6, 9, 4, 7, 0, 3])
});
})();
/* The order they are listed in, family by family. */
const KITS = [['Rock', ['rock', 'sixties', 'hardrock', 'punk', 'newwave', 'prog', 'grunge', 'heavy', 'metal']], ['Groove', ['soul', 'funk', 'disco', 'reggae', 'hiphop']], ['Jazz', ['swing', 'bebop', 'bigband', 'fusion']], ['Percussion', ['hands', 'timpani']]];
