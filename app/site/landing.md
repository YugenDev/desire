# Desire

Desire is a firmware for the M-VAVE FM-1: twenty-one instruments, each a full-screen animated picture you play.
PRESETS changes the instrument, ALGORITHM its character, and the four knobs shape the sound and the picture
together. A loop recorder, a step sequencer, an arpeggiator, a metronome and three pages of effects are built in.
It's a fork of [h1](https://github.com/jakehandy/h1) by Jake Handy, with instruments after Caroline Polachek,
Magdalena Bay and nine more artists and records.

![REVERIE, the first instrument, on the FM-1's screen](https://raw.githubusercontent.com/YugenDev/desire/main/docs/img/desire/reverie.png "REVERIE")
![LIBERTIES](https://raw.githubusercontent.com/YugenDev/desire/main/docs/img/desire/liberties.png "LIBERTIES")
![LETHE](https://raw.githubusercontent.com/YugenDev/desire/main/docs/img/desire/lethe.png "LETHE")
![STAGEDIVE](https://raw.githubusercontent.com/YugenDev/desire/main/docs/img/desire/stagedive.png "STAGEDIVE")

This is version {{VERSION}}. You install it at your own risk, and the installer can put M-VAVE's own firmware back.

- [Play it in the browser](emu/). It runs the same code as the FM-1, with sound, so you don't need one. Click
  the page once to start the sound; a MIDI keyboard works in Chrome and Edge.
- [Install](install/) it from Chrome or Edge, with the FM-1 connected by USB.
- The [guide](https://github.com/YugenDev/desire#readme) has every instrument, the controls and the hotkeys.
- [Download {{PKG}}](firmware/{{PKG}}) to use the command-line installer: `python3 base/tools/fm1_install.py {{PKG}}`.
- The [source](https://github.com/YugenDev/desire) is under the MIT licence. It's built on fm1-base and
  felucca-bsp, which come from Felucca by Leo Kuroshita, Hügelton Instruments.

Desire is an unofficial fan project, not affiliated with any of the artists it draws on. M-VAVE and FM-1 are
trademarks of their owners; Desire is not affiliated with M-VAVE.
