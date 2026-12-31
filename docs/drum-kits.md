# Playing Antinode with an electronic drum kit

*From version 0.1.3.*

Connect your kit to your computer, choose it as the MIDI input of the track Antinode is on, and play. The first time you press the hi-hat pedal, Antinode notices that it is being played by a drum kit. There is nothing to switch on, and it is kept with the song. Until then it plays as it does from a keyboard.

Version 0.1.3 also has a switch for this at the top of its window, **e-kit input**. Later versions do without it.

From then on:

- **Hi-hat pedal.** The hi-hat opens and closes with your foot, with seventeen steps in between, and what is already ringing follows. Close it on an open hit and it stops; press the pedal alone and you hear the foot; tap it and let go at once for a splash.
- **Grabbing a cymbal** stops it. While you hold it, hits on it are short.
- **Where you hit.** If your kit can tell, the snare, the toms and the ride sound as they do in that place. In the middle a drum sounds the way its hit position is set in Antinode, and further out from there to the edge.
- **Rims, edges and bells** play those parts of the same drum or cymbal.

## Settings on your kit

Most kits work as they leave the factory. If something doesn't, look for these in your kit's MIDI settings.

| What | Control change (CC) | On Roland kits it is called |
|---|---|---|
| Hi-hat pedal | 4 | HH Pedal CC |
| Where the snare is hit | 16 | Snare CC |
| Where the ride is hit | 17 | Ride CC |
| Where the toms are hit | 18 | TOMs/AUXs CC |

And these notes:

| Pad | Notes |
|---|---|
| Kick | 36, 35 |
| Snare: head, rimshot, cross stick | 38, 40, 37 |
| Toms from high to low: head | 48, 45, 43, 41 |
| Toms from high to low: rim | 50, 47, 58, 39 |
| Hi-hat: bow | 42, 46 |
| Hi-hat: edge | 22, 26 |
| Hi-hat: foot | 44 |
| Hi-hat: half open, foot splash | 23, 21 |
| Crash 1: bow, edge, bell | 49, 55, 54 |
| Crash 2: bow, edge, bell | 57, 52, 56 |
| Ride: bow, edge, bell | 51, 59, 53 |

If a drum or cymbal in your Antinode kit has one of these notes as its own, that is what plays, except that 55 and 52 always play a crash if there is one on 49 or 57. You can change the note of any pad in Antinode's window.

## If something is not right

- **It feels late.** Set a smaller buffer in the audio settings of your music program: 128 samples or fewer.
- **Grabbing a cymbal does nothing.** Kits send this as polyphonic key pressure (also called polyphonic aftertouch). Some music programs leave it out, or have a setting for it.
- **The hi-hat never opens or closes.** Check that the pedal sends CC 4, and that your music program lets CC messages through to the instrument.
- **Your kit has no hi-hat pedal, or doesn't send it.** Antinode waits for CC 4 to go above 0. Any controller or music program that can send that once will do.
- **Something else set it off**, such as a foot pedal that sends CC 4. Put a new Antinode on the track. Save your kit first, and you can choose it there.
- **A song you made with an older version** needs the switch turned on by hand in 0.1.3. In later versions it waits for the pedal like any other.

Antinode has been tried with over a thousand recordings of drummers playing a Roland kit, and with what Roland, Yamaha, EFNOTE and Alesis say their kits send. It hasn't been tried on every kit. If yours does something odd, please [say so](https://github.com/jackobailey/antinode/issues), with the name of the kit.

It does not use how deep a rimshot is, or where on the hi-hat you hit.
