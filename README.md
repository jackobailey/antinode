<div align="center">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/antinode-dark.png">
  <img src="docs/images/antinode-light.png" alt="Antinode" width="500">
</picture>

<br><br>

**A drum and cymbal synthesizer for Mac and Windows.**<br>
There are no samples in it. Every hit is worked out from how real skins and cymbals vibrate.

<a href="https://github.com/jackobailey/antinode/releases/latest/download/Antinode-Mac.pkg"><picture><source media="(prefers-color-scheme: dark)" srcset="docs/images/mac-dark.svg"><img src="docs/images/mac-light.svg" alt="Download for Mac"></picture></a>
&nbsp;
<a href="https://github.com/jackobailey/antinode/releases/latest/download/Antinode-Windows.zip"><picture><source media="(prefers-color-scheme: dark)" srcset="docs/images/windows-dark.svg"><img src="docs/images/windows-light.svg" alt="Download for Windows"></picture></a>

<sub>Mac: VST®3 and Audio Unit, macOS 11 or later (Apple or Intel)<br>Windows: VST3, Windows 10 or 11, 64-bit (Intel or AMD)</sub>

[![Downloads](https://img.shields.io/github/downloads/jackobailey/antinode/total?style=flat-square&label=downloads&color=e02b18&labelColor=161616)](https://github.com/jackobailey/antinode/releases)
[![Version](https://img.shields.io/github/v/release/jackobailey/antinode?style=flat-square&label=version&color=e02b18&labelColor=161616)](https://github.com/jackobailey/antinode/releases/latest)

<br>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/sound-dark.png">
  <img src="docs/images/sound-light.png" alt="Antinode's window: eight drums and cymbals on the left, a display and twelve knobs on the right, and one row of buttons along the bottom" width="964">
</picture>

</div>

<br>

## What you can do with it

- **Hit a drum anywhere.** The middle and the edge of a real drum sound different, and they do here too. Click where you want the stick to land.
- **Change its size.** The pitch follows, as it would if you built a bigger drum.
- **Start from twenty kits**, from rock, punk and metal to funk, reggae and bebop, most in a room of their own.
- **Move the microphones.** The kit stands in a room whose size, walls and ceiling you can change.
- **Make a kit your own.** Add and remove drums, turn almost any knob from your music program, and save kits under your own names.
- **Mix it yourself.** Switch on separate outputs, and every drum, every cymbal and the room microphones get [a channel of their own](#a-channel-for-each-drum) in your music program.
- **Keep your computer free.** It's made to be light: the sound of a busy beat takes about 1.5% of one core of a 2.1 GHz processor.

<br>

<table>
<tr>
<td width="50%"><picture><source media="(prefers-color-scheme: dark)" srcset="docs/images/nodes-dark.png"><img src="docs/images/nodes-light.png" alt="The nodes page: twelve small drumheads, each showing one way the skin vibrates and its pitch"></picture></td>
<td width="50%"><picture><source media="(prefers-color-scheme: dark)" srcset="docs/images/room-dark.png"><img src="docs/images/room-light.png" alt="The room page: a floor plan with the kit and four microphones"></picture></td>
</tr>
<tr>
<td><b>Nodes.</b> A skin rings in many patterns at once. See each one, and turn it up or down.</td>
<td><b>Room.</b> Drag the microphones around the floor, and make the room bigger or its walls harder.</td>
</tr>
</table>

## Install

### Mac

1. Download [Antinode-Mac.pkg](https://github.com/jackobailey/antinode/releases/latest/download/Antinode-Mac.pkg) and open it.
2. Your Mac will say it can't check it, because Antinode isn't registered with Apple. Open **System Settings > Privacy & Security**, scroll down, click **Open Anyway** and give your Mac password. The button is there for about an hour after you try to open the file.
3. Go through the installer, then start your music program again.

In GarageBand, make a software instrument track and pick Antinode from **AU Instruments** in the track's plug-ins.

### Windows

1. Download [Antinode-Windows.zip](https://github.com/jackobailey/antinode/releases/latest/download/Antinode-Windows.zip) and unpack it.
2. Copy the whole `Antinode.vst3` folder into `C:\Program Files\Common Files\VST3`. Windows asks for permission.
3. Start your music program and let it look for new plugins. In Ableton Live, turn on **Use VST3 Plug-In System Folders** in the Plug-Ins settings.

Antinode isn't signed, so Windows may warn you about it.

## Play it

Antinode follows the usual drum map, so drum pads and drum clips work as they are. A hit meant for a drum the kit doesn't have, such as a third tom or the rim of the snare, plays the nearest one it does. How hard you play is how hard it hits.

| Note | Drum | Note | Drum |
| :--- | :--- | :--- | :--- |
| C1 (36) | Bass drum | F♯1 (42) | Closed hi-hat |
| D1 (38) | Snare | A♯1 (46) | Open hi-hat |
| G1 (43) | Floor tom | C♯2 (49) | Crash |
| C2 (48) | Rack tom | D♯2 (51) | Ride |

These are the notes of the rock kit. The button with a note on it shows, and changes, the note of the drum you have picked. Some programs call note 36 C2 rather than C1.

## A channel for each drum

Antinode plays the whole kit through one stereo output, already mixed. To put your own EQ or effects on a single drum, turn on **separate outputs** at the top right of the window. Each drum and cymbal then has its own stereo output, and its pad shows which channels those are.

| Channels | What is on them | Channels | What is on them |
| :--- | :--- | :--- | :--- |
| 1–2 | The main output | 19–20 | Crash 1 |
| 3–4 | Bass drum | 21–22 | Crash 2 |
| 5–6 | Snare | 23–24 | Ride |
| 7–16 | Toms 1 to 5, two channels each | 25–26 | Other cymbals |
| 17–18 | Hi-hats | 27–28 | Room microphones and echo |

The snare is on the snare's channels in every kit, so your settings still fit when you change kits. The overhead microphones have no channel of their own: what they hear of a drum goes with that drum. Whatever your program doesn't pick up from its own output stays in the main one, so nothing goes missing.

Then your music program has to listen to those outputs:

- **Ableton Live:** make an audio track for each drum. Under **Audio From**, choose the track Antinode is on, and below that the output. Set **Monitor** to **In**.
- **Logic Pro:** choose the multi-output version when you add Antinode to a track. In the Mixer, press the **+** on its channel strip once for each extra output.
- **Cubase:** open **Studio > VST Instruments**, choose **Activate Outputs** and tick the ones you want.
- **Reaper:** use **Track > Insert virtual instrument on new track**, and say yes when it offers to make the extra tracks.
- **Studio One:** in the console, click Antinode in the list of instruments and tick the outputs you want.
- **GarageBand** takes only the main output of any plugin, so the switch changes nothing there.

These are the steps those programs or other plugin makers describe. If one doesn't match what you see, please [say so](https://github.com/jackobailey/antinode/issues).

## Where it works

It has been played in **GarageBand**, and it passes Steinberg's and Apple's own plugin checks. It should work in any 64-bit program that loads VST3 or Audio Units, such as Logic, Reaper, Cubase and Ableton Live 10.1 or later. If it doesn't work in yours, please [say so](https://github.com/jackobailey/antinode/issues).

## How it works

A drumhead can only vibrate in certain patterns. Some parts of it move the most, the *antinodes*, and some stay still, the *nodes*. Each pattern has its own pitch, which depends on the size and tension of the skin, the air inside the drum and the head on the other side. Where you hit decides how loud each one is.

Antinode works out those patterns for each drum and plays every one as a sine wave. The drums are made of nothing else. The cymbals, which ring in far too many ways to count, use a mix of methods. Then the whole kit is heard the way a studio would record it: with microphones close to the drums, over them, and out in the room.

## Good to know

<details>
<summary><b>Where are my kits?</b></summary>
<br>

Each one is a small file, so you can copy it to another computer or give it to a friend.

- Mac: `~/Library/Application Support/Antinode/Kits`
- Windows: `%APPDATA%\Antinode\Kits`

</details>

<details>
<summary><b>On Windows it plays, but the window asks for WebView2</b></summary>
<br>

The window needs Microsoft's WebView2, which comes with Windows 11 and is already on most Windows 10 computers. If yours doesn't have it, the window has a link to it. It's free.

</details>

<details>
<summary><b>How do I remove it?</b></summary>
<br>

Delete `Antinode.vst3`, and on a Mac `Antinode.component` too, from the folder it's in:

- Mac: `~/Library/Audio/Plug-Ins/VST3` and `~/Library/Audio/Plug-Ins/Components`. In Finder, choose **Go > Go to Folder** and paste one in.
- Windows: `C:\Program Files\Common Files\VST3`

Kits you saved are left alone. To remove those too, delete the `Antinode` folder they are kept in.

</details>

<details>
<summary><b>Can I build it myself?</b></summary>
<br>

Yes. See [how it is built and tested](docs/building.md).

</details>

## Credits

The plugin is built on Steinberg's VST 3 interfaces and, on Windows, Microsoft's WebView2. The Windows version also contains the MinGW-w64 runtime. The typeface is Host Grotesk. Their licences are in [LICENCES.txt](LICENCES.txt). VST is a registered trademark of Steinberg Media Technologies GmbH. Mac, macOS, GarageBand and Logic are trademarks of Apple Inc., registered in the U.S. and other countries and regions.
