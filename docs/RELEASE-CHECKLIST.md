# Release checklist

What has to be true before a `vX.Y.Z` tag is pushed. Tick a box only after doing it on hardware.

Desire inherits this list from h1, whose own releases went through it. For Desire, so far: its versions
have been installed with `base/tools/fm1_install.py` over earlier ones on one FM-1, up to 0.13.0, with the
test suite and the crash hunt passing. None of the boxes below has been ticked for Desire
yet: do them before a release is called tested on more than that one unit.

Desire is not listed on [The Firmware Hub](https://thefirmwarehub.com) yet. Section 7 has what listing it
takes.

## 0. Before touching an FM-1

- [ ] The design is signed off in the simulator.
- [ ] CI is green on the commit to be released: the host tests, and the firmware job's build with
      JieLi's toolchain. Read the firmware job's log for the sizes: the app has to fit its flash
      slot, and the pool and `.data`/`.bss` have to fit RAM (see "RAM and flash on the device" in
      [ARCHITECTURE.md](ARCHITECTURE.md)). The build refuses when they don't.
- [ ] Get the package to test: Actions, **Build and attest firmware**, **Run workflow** on that
      commit, then download the run's `packages` artifact. That is `desire.fwsc`, a development build
      with identity `FM-1_21400`.
- [ ] Type `FM-1_214` into the identity checker on the
      [Hub's submit page](https://thefirmwarehub.com/submit/) and confirm no other firmware uses
      it (h1 is `FM-1_481`). If it is taken, change `id_prefix` in `app/fm1.toml` and build again.
- [ ] Back up the test FM-1 with whatever it runs now. On Windows,
      [MvaveFM1Unbricker](https://github.com/Quixotic7/MvaveFM1Unbricker) can save the whole flash.
- [ ] Know the way out before going in: read the Hub's
      [rescue page](https://thefirmwarehub.com/tools/rescue/) once.

## 1. Install from stock V15

- [ ] Start from official V15 (the Hub's **Back to official V15** puts it there).
- [ ] Install `desire.fwsc`: `python3 base/tools/fm1_install.py desire.fwsc`. It finishes without an error
      and the FM-1 restarts into Desire (the splash, then REVERIE).
- [ ] `python3 base/tools/fm1_install.py --info` answers `FM-1_21400`.
- [ ] The computer shows the USB device as `Desire`.

## 2. It works

- [ ] Every one of the 27 keys sounds, and the right key lights.
- [ ] All seven encoders and fourteen buttons do what the README's hotkeys table says.
- [ ] PRESETS goes through all twenty-one instruments. Each one draws, animates smoothly and
      sounds. Note any that stutter.
- [ ] No crackle or dropouts with eight notes held on each instrument, with ECHO and SPACE turned
      up and every FX2 effect at 100.
- [ ] FX on the FX page opens FX2 (DRIVE, CHORUS, PHASER, CRUSH); FX again goes home. Each effect
      is silent at 0 and kept after a restart.
- [ ] MASTER goes from silent to full without clicks. Headphones and the speaker both play. The
      ring in the middle of the screen, marked GLOBAL, follows the knob and is gone a second after
      it stops; it does not come up by itself with the knob at rest.
- [ ] Hold EDIT: the ring comes up marked INSTRUMENT and stays while EDIT is down. Turn SELECT
      with it held: that instrument gets quieter without clicks, down to silence, and MASTER
      still works on top. Let go: the knob strip is not pinned. A quick tap of EDIT still pins
      it. With LAYERS on, a loop recorded on one instrument follows that instrument's volume
      while another is in hand. The volume is still there after a restart, and hold SAVE for two
      seconds puts it back to full.
- [ ] Hold EDIT and turn MASTER: the ring is marked INSTRUMENT, the instrument follows the knob
      from silence to full, and everything else stays as loud as it was. Let go and turn MASTER
      away from where it was: nothing gets louder or quieter, and the ring shows the held volume
      with a dot for the knob. Turn it back through that volume: it follows the knob again,
      without a jump.
- [ ] Loop: REC, play a take, REC again, it loops, overdub, hold REC clears. The white keys show
      the pattern and the place runs across.
- [ ] Step: hold SEQ, REC, enter notes and a rest, PLAY. The white keys show the steps.
- [ ] LAYERS: SEQ and REC together says LAYERS ON. Record a loop, turn PRESETS, play over it and
      record again: both instruments play. Turn ALGORITHM: the recorded part does not change.
      Hold REC clears only the instrument in hand; held three seconds, everything. The same in
      STEP. SEQ and REC again: LAYERS OFF, and it all plays on the instrument in hand.
- [ ] The SEQ page's top line scrolls through HOLD SEQ, SEQ + REC and HOLD REC, and reads still
      for a moment when the page opens.
- [ ] Metronome: hold GLO cycles CLICK REC, CLICK ON, CLICK OFF, and holding never opens the page.
- [ ] MIDI in over USB plays notes, and CC 20 to 23 move the four knobs.
- [ ] Change the instrument, an algorithm and a knob, wait ten seconds, switch off and on: they
      are kept.
- [ ] Turn a knob, turn ALGORITHM and back: each algorithm has its knobs where they were left.
      Hold SAVE says the algorithm's name and RESET, and its four knobs are as new. Held two
      seconds it says the instrument's name and RESET. Held four seconds, ALL RESET.
- [ ] Writing steps, eight keys held together land on one step, and it plays all eight.
- [ ] Leave it running for thirty minutes. No freeze, no SAFE MODE.

## 3. Leave Desire again

- [ ] From Desire, install official V15 (the Hub's **Back to official V15**). The FM-1 runs stock
      again and still works.
- [ ] From Desire, install another custom firmware from the Hub. It starts.

## 4. Install from another firmware

- [ ] From that other custom firmware, install `desire.fwsc` again. It starts, and `--info` answers
      `FM-1_21400`.
- [ ] Install `desire.fwsc` over Desire itself (an update, `--port Desire`). Settings are kept.
- [ ] Install `desire.fwsc` over h1: it starts fresh (an h1 save is not loaded), with no crash.

## 5. A newer-flash unit

The FM-1s sold since autumn 2026 carry a UC25HQ80 flash (JEDEC `0xB36014`) in place of the Puya
P25Q80 (`0x856014`). A firmware that only knows the Puya can't save or update on them.

- [ ] Do sections 1, 3 and 4 on a newer unit. Desire doesn't report the flash ID over USB, so the test
      is the next line: on a chip a firmware doesn't know, settings are gone after a power cycle.
- [ ] On that unit, settings survive a power cycle (this is the part that fails on a firmware that
      doesn't know the chip).
- [ ] If only one kind of unit is at hand, find a tester with the other kind before submitting,
      and say in the release notes which kind was tested by whom.

## 6. Recovery

- [ ] Hold REC while switching on: the FM-1 enters the chip's update mode, and switching off and
      on again starts Desire normally.

## 7. Release

- [ ] Add the repository topics: `m-vave`, `fm-1`, `firmware`, `synthesizer`.
- [ ] Before the tag, on the commit to be tagged: `tools/build_rfm1.sh X.Y.Z` (the browser simulator's
      `dist/desire.rfm1`), and the README's pictures when an instrument's picture changed (see "For
      developers" in the README). Commit them.
      The release workflow refuses a tag whose version differs from `CHANGELOG.md`'s top section or
      from `dist/desire.rfm1`'s (0.2.2 went out with the simulator still on 0.2.1, #46).
- [ ] Merge to `main`.
- [ ] Tag: `git tag vX.Y.Z && git push origin vX.Y.Z` (the `v` and three numbers: `v0.3.0`). The workflow builds `desire-X.Y.Z.fwsc`
      (identity `FM-1_214XXYYZZ`: v0.2.0 is `FM-1_214000200`), tests, attests and publishes the
      release.
- [ ] Install the released `desire-X.Y.Z.fwsc` once on the FM-1, as a last check of the exact file.
- [ ] The site: the **Site** workflow runs after the release workflow and publishes GitHub Pages from the
      release's attested package (Settings, Pages, source **GitHub Actions**, once). Open
      <https://yugendev.github.io/desire/>: the emulator switches on and plays, and the installer offers
      `desire-X.Y.Z.fwsc`.
- [ ] To list Desire on The Firmware Hub: sections 1 to 5 done, a published release with its attested
      `desire-X.Y.Z.fwsc`, `fmhub.json` in the root of the default branch, then submit at
      [thefirmwarehub.com/submit](https://thefirmwarehub.com/submit/) (repository, name, your name, an
      address for news, one line, how it was tested). Confirm the e-mail, then add the status page's code to
      `fmhub.json` as `"verify": "hub-..."` and push. A maintainer reviews it before it goes live.
