<div align="center">

<p><picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/antinode-dark.png">
  <img src="docs/images/antinode-light.png" alt="Antinode" width="500">
</picture></p>

**A drum and cymbal synth for Mac and Windows.**<br>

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

## How it works

When you hit a drum, some parts of the drum skin move, the *antinodes*, and some of them stay still, the *nodes*. Each has its own pitch, which depends on the size of the drum, the tension of its skin, and the air inside it. Real drums are so expressive because hitting them in different places affects how loud each pitch will be.

Antinode brings the same logic to a drum machine. The software uses the drum's dimensions and settings to compute the pitches for each hit, then uses additive synthesis to build each sound up, bit by bit. The result is an infinitely customisable drum kit that can sound as real or synthetic as you like.


## Features

<picture><source media="(prefers-color-scheme: dark)" srcset="docs/images/hit-dark.gif"><img src="docs/images/hit-light.gif" align="right" width="360" vspace="12" alt="The pointer hits a rack tom in the middle, halfway out and near the edge, and the skin ripples in a different pattern each time"></picture>

### Hit a drum anywhere

The middle and the edge of a real drum sound different, and they do here too. Click where you want the stick to land.

<br clear="all">

<picture><source media="(prefers-color-scheme: dark)" srcset="docs/images/size-dark.gif"><img src="docs/images/size-light.gif" align="right" width="360" vspace="12" alt="The size slider moves from 41 to 65 cm and the floor tom grows and drops to 39 Hz, then moves to 24 cm and the drum shrinks and rises to 121 Hz"></picture>

### Change its size

The pitch follows, as it would if you built a bigger drum.

<br clear="all">

<picture><source media="(prefers-color-scheme: dark)" srcset="docs/images/kits-dark.gif"><img src="docs/images/kits-light.gif" align="right" width="360" vspace="12" alt="The kit changes from rock to metal, funk, fusion, heavy and big band while a beat plays, with different drums and cymbals in each"></picture>

### Start from twenty kits

They run from rock, punk and metal to funk, reggae and bebop, most in a room of their own.

<br clear="all">

<picture><source media="(prefers-color-scheme: dark)" srcset="docs/images/nodes-dark.gif"><img src="docs/images/nodes-light.gif" align="right" width="360" vspace="12" alt="On the nodes page, one node is turned down and another up, and the floor tom shows the pattern of each"></picture>

### See the nodes

A drum skin rings out in many ways at once. See each one, and tweak until it's perfect.

<br clear="all">

<picture><source media="(prefers-color-scheme: dark)" srcset="docs/images/room-dark.gif"><img src="docs/images/room-light.gif" align="right" width="360" vspace="12" alt="On the room page, a pair of microphones is dragged towards the kit and back while sound spreads out from the snare and bounces off the walls"></picture>

### Move the microphones

The kit stands in a room. Drag microphones around the floor, make the room bigger, or make the walls harder to perfect your sound.

<br clear="all">

<picture><source media="(prefers-color-scheme: dark)" srcset="docs/images/own-dark.gif"><img src="docs/images/own-light.gif" align="right" width="360" vspace="12" alt="A floor tom is added to the grunge kit, which is then saved as my kit"></picture>

### Make a kit your own

Add and remove drums, turn almost any knob from your music program, and save kits under your own names.

<br clear="all">

<picture><source media="(prefers-color-scheme: dark)" srcset="docs/images/outputs-dark.gif"><img src="docs/images/outputs-light.gif" align="right" width="360" vspace="12" alt="The separate outputs switch is turned on, and channel numbers appear on the crash and the ride"></picture>

### Mix it yourself

Switch on separate outputs, and every drum, every cymbal and the room microphones get a channel of their own in your music program.

<br clear="all">

### Keep your computer free

It's made to be light: the sound of a busy beat takes about 1.5% of one core of a 2.1 GHz processor.

## Install

### Mac

1. Download [Antinode-Mac.pkg](https://github.com/jackobailey/antinode/releases/latest/download/Antinode-Mac.pkg) and open it.
2. Your Mac will say it can't check it, because Antinode isn't registered with Apple. Open **System Settings > Privacy & Security**, scroll down, click **Open Anyway** and give your Mac password. The button is there for about an hour after you try to open the file.
3. Go through the installer, then start your music program again.


### Windows

1. Download [Antinode-Windows.zip](https://github.com/jackobailey/antinode/releases/latest/download/Antinode-Windows.zip) and unpack it.
2. Copy the whole `Antinode.vst3` folder into `C:\Program Files\Common Files\VST3`. Windows asks for permission.
3. Start your music program and let it look for new plugins.


## Good to know

<details>
<summary><b>Where are my kits?</b></summary>
<br>

When you save a kit, it gets saved as a small file that you can back up or share.

- Mac: `~/Library/Application Support/Antinode/Kits`
- Windows: `%APPDATA%\Antinode\Kits`

</details>

<details>
<summary><b>On Windows it plays, but the window asks for WebView2</b></summary>
<br>

The window needs Microsoft's WebView2, which comes with Windows 11 and is already on most Windows 10 computers. If yours doesn't have it, the window has a link to install it. It's free.

</details>

<details>
<summary><b>How do I remove it?</b></summary>
<br>

Delete `Antinode.vst3`, and on a Mac `Antinode.component` too, from the folder it's in:

- Mac: `~/Library/Audio/Plug-Ins/VST3` and `~/Library/Audio/Plug-Ins/Components`. In Finder, choose **Go > Go to Folder** and paste one in.
- Windows: `C:\Program Files\Common Files\VST3`

Kits you saved are left alone. To remove those too, delete the `Antinode` folder they are kept in.

</details>


## Credits

Antinode is built on Steinberg's VST 3 interfaces and, on Windows, Microsoft's WebView2. The Windows version also contains the MinGW-w64 runtime. The typeface is Host Grotesk. Their licences are in [LICENCES.txt](LICENCES.txt). VST is a registered trademark of Steinberg Media Technologies GmbH. Mac and macOS are trademarks of Apple Inc., registered in the U.S. and other countries and regions.
