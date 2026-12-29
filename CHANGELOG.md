# Changelog

## Desire 0.18.0

Every instrument shows the FM-1's battery inside its own picture, as a part of the scene rather than an icon:
REVERIE's route line, DEVOTION's candles burning down, TRANSMIT's signal bars, NOCTURNE's moon, WORMHOLE's
ring, LIBERTIES' string of bulbs, TELESHOP's stock bar, HOURGLASS's sand timer, SERAPH's solar cells,
UNDERTOW's tide, ETHER's hearts, a fine snow line under LETHE's peaks, CHROME's gold meter, AIRBORNE's fuel
gauge, the heart on TREMOR's kick, the liquid in ORACLE's ball, CASTAWAY's moon, KEEPSAKE's candle,
CALLEJERO's coins, CHRYSALIS's chrysalis and STAGEDIVE's amp lamps. On USB power a charge runs through it, and
a low battery blinks slowly. The browser emulator has no battery and shows none.

## Desire 0.17.0

The drums show what is being played. TREMOR draws a whole kit under the winged eye, with the red heart on the
kick: each of its twelve keys moves its own piece (the beater into the kick, a stick on the snare, the rim and
the three toms, the hats closing or opening, the metal hat swinging), and the synth hits shake the sky.
STAGEDIVE's STOMP puts a kit on the stage, with the crash, the cowbell and the clapping hands, and UNDERTOW's
EDGE, ALONE and STOMP show the kick, the snare and the hats as they are hit. The other algorithms look as
they did.

The site has a page of its own: the splash's orbit and lettering, the instrument playable on the page, all
twenty-one instruments with their colours, artists and records, and the controls and the three effects pages.

## Desire 0.16.0

The effects are now three pages grouped by role. FX opens COLOR (DRIVE, CRUSH, TONE, WIDTH), again MOTION
(CHORUS, PHASER, TREMOLO, PAN), again SPACE (ECHO, TIME, SPACE, DUCK), and once more goes home. Each page
shows its name, which of the three it is and where FX goes next; SELECT reaches all three.

Four effects are new, each off at 0. WIDTH spreads the sound in stereo and leaves the mono sum as it was.
TREMOLO dips the level every eighth note and PAN moves it from side to side every two beats, both at the
tempo. DUCK turns the echo and reverb down while notes are sounding and lets the tail back up after them.
FX ALL copies all three pages, and a reset clears them.

The saved state is version 11. A state from 0.15.0 or earlier loads with the new effects off.

LETHE's picture is back as it was before 0.15.0.

Desire has a site on GitHub Pages: its page plays the firmware in the browser (the same code, compiled with
Emscripten, with MIDI keyboards and the loop kept in the browser) and installs it from Chrome or Edge. It is
built from each release's attested package. The Firmware Hub's card (`fmhub.json`) is ready for the listing.

## Desire 0.15.0

LETHE has a new picture: an icy valley under falling snow with a far fire, a hunched shadow built of stacked
slabs that sways and leans on each note, and a horned mourner whose tears fall as beads of light. Both
figures are original designs. The fire's size, the sway, the snow and the light follow the four knobs. One
scene serves all eight algorithms now.

LIBERTIES' picture turns warm red and an original stag walks the footbridge, stopping to lift its head on
each note while the roofs and the sky warm with what is played. The per-algorithm signs in its sky are gone.
DRONE slows the stag and rings the moon, GRIT brings rain, TREM throbs the lamps and HAZE the fog. The
hidden thing is unchanged.

A slot rebuilt as another instrument now drops the old instrument's colour when the saved state loads, so
LIBERTIES and STAGEDIVE show their own colours on an FM-1 that ran an earlier version. A colour set by hand
is kept. The README's knob table had LIBERTIES' and STAGEDIVE's rows wrong; they are fixed.

## Desire 0.14.0

Two instruments are new. Slot 5 is **LIBERTIES**, after Fontaines D.C.: a picked post-punk bass, a jangly
twin guitar, a spring-reverb overdrive, a feedback guitar, a swarm drone, an accordion, tape strings and a
spoken-sung voice (COBBLE, JANGLE, TANK, HOWL, SWARM, BELLOWS, REELS, MUTTER; knobs DRONE, GRIT, TREM, HAZE),
over a Dublin night of terraces, a footbridge, lamps on the river and a ringed moon. Its hidden thing still
answers eight rising notes, now with a balloon. Slot 20 is **STAGEDIVE**, after Turnstile: down-tuned chugs,
a gang shout, a dream pad, a swelling organ synth, a driven bass, a kit across the keys with cowbell and
claps, a chorus lead and Rhodes-like keys (CHUG, GANG, HAZE, SWELL, BOUNCE, STOMP, GLINT, TINE; knobs DRIVE,
GLOW, PUNCH, CROWD), over a pit under a pink sky where someone dives from the stage on every note. They
replace MAINFRAME (Ninajirachi) and SIMMER (CA7RIEL & Paco Amoroso). The sources name the bands' gear and
records but no patch, so each file's header marks every setting as a rebuild. Both are as loud as the rest,
and the splash has their signs. Saved settings for those two slots keep their knobs and pages.

## Desire 0.13.0

The project is now called just Desire: the package title, the USB names and the docs say "Desire". The file names
and the package identity are unchanged, so it installs over 0.12.0 and keeps the saved state.

The start-up splash is new. The 21 instruments appear as small signs on an orbit, one after another: a subway car,
a sun, a boombox, fangs, a tunnel, a screen, a gem, a clock, a satellite, a wave, a theremin, a tear, a helmet, a
gull, a heartbeat, an 8-ball, a palm, an earring, organ pipes, a butterfly and horns. A light runs round them, and
DESIRE closes in letter by letter in the middle. It lasts 3.2 seconds, and any input still skips it.

Ready to publish: the release workflow builds and names Desire's packages (`desire-X.Y.Z.fwsc`, identity
`FM-1_214XXYYZZ`) and reads `## Desire X.Y.Z` headings; the simulator build is `dist/desire.rfm1` and names Desire,
its source taken from `app/fm1.toml`'s `repo`. The README shows Desire's 21 instruments instead of h1's sixteen,
and installs Desire from a terminal instead of sending people to h1's Hub listing. The docs name Desire's
identity and files. Source text is LF everywhere (`.gitattributes`).

The instruments and their algorithms have new names that point at the records instead of quoting them: PRETTY is
REVERIE, BELIEVE DEVOTION, FREQUENCY TRANSMIT, VAMPIRE NOCTURNE, TUNNEL WORMHOLE, COMPUTER MAINFRAME, IMAGE TELESHOP,
KILLING HOURGLASS, ANGEL SERAPH, CURRENTS UNDERTOW, LOVE ETHER, AMNESIAC LETHE, DISCOVERY CHROME, FLY AIRBORNE, FEAR
TREMOR, CHANGE ORACLE, ISLAND CASTAWAY, EARRINGS KEEPSAKE, ORGANILLO CALLEJERO, BUTTERFLY CHRYSALIS and DIABLO SIMMER.
Algorithms named after a song became a word for what it is about (MAINFRAME's LONDON is FOG, LETHE's KARMA is BADGE).
Slots, sounds, knobs and saved settings are unchanged. The screen reader says "Desire" at start instead of "h1".

The README is Desire's own guide now: every instrument with its inspiration, knobs and algorithms, install
and leave routes, USB audio and MIDI, hotkeys, the developer notes and the credits, with the pictures
rendered from the firmware by `tools/doc_images.c`. `docs/ARCHITECTURE.md`, the release checklist and the
research notes say what is Desire's and what is h1's. h1's leftover recordings data, their tools and their
documentation, unused since the first Desire release, are gone.

## Desire 0.12.0

COMPUTER is now a bass instrument built on Ninajirachi. Its eight algorithms are basses named after her tracks:
LONDON, START, GROWTH, CSIRAC, FMYPC, BATTERY, INFOHAZ and IPOD. Each sits over a clean sub. The sources name the
gear and describe the sound, but not the patches, so the file's header marks each patch as inference. The knobs and
the picture are unchanged.

The FX button now has a second page. Press FX on the FX page to open FX2, and press it again to go home. FX2 adds four
effects to every instrument: DRIVE, CRUSH, PHASER and CHORUS. CHORUS turns into a flanger toward the top. An effect at
0 costs nothing, and FX ALL copies them too. The saved state is now version 10. A state from an earlier version
loads with the new effects off.

A pass over the sound of every instrument:
- The 21 instruments are within 2 dB of each other, and every instrument's algorithms are within about 2.5 dB of
  each other. Before, COMPUTER was 10 dB under the rest and FEAR 8 dB over.
- Aliasing on high notes is gone from IMAGE, ANGEL, AMNESIAC and DIABLO. Their FM depth or fold now follows the
  pitch.
- No more clicks from TUNNEL's arpeggio pluck, IRIS's sync, KILLING's glass and re-pluck, FREQUENCY's attacks or
  CURRENTS's accent gate.
- These knobs now change the sound across their whole travel: PRETTY's VOICE, ANGEL's AIR, LOVE's WARMTH, KARMA's
  CUTOFF in AMNESIAC, FEAR's SNAP and BOUNCE, FLY's GLIDE, and the first quarter of EARRINGS's K1. DIABLO's K1 no
  longer closes the filter below the note.
- FEAR's hats were nearly silent and can be heard again.

## Desire 0.11.0

AMNESIAC replaces SPIRAL in slot 11 and is built on Radiohead. Its eight algorithms each rebuild a sound that a
source documents, from "Everything in Its Right Place" to "Bloom". The sources are Jonny Greenwood on BBC Radio 3,
Cycling '74, Wikipedia and FACT. The file's header marks what is inferred. Its knobs are CUTOFF, WOBBLE, DRIFT and
SPACE. The picture is a row of angular snow peaks with one band of colour, and each algorithm adds its own scene.

## Desire 0.10.0

A pass for speed and bugs. Six instruments cost less to play and to show: FREQUENCY, ORGANILLO, PRETTY, FLY, CHANGE
and ISLAND. Their sound and scenes are unchanged. The heaviest picture now sends at most 29 KB a frame on average,
down from 65 KB, and the heaviest instrument's audio costs 28% less.

Fixes:
- The engine's clock stalled after about four and a half hours on, which froze every LFO. It now wraps once an hour.
- IMAGE's SPARKLE modulator ran away on very high notes with a bend.
- FREQUENCY's ROOFTOP never played its first hit.
- ORGANILLO read before its pitch table on notes below C, and two of its phases lost precision over hours.
- FLY's shimmer could step past Nyquist on the highest notes.

## Desire 0.9.0

SPIRAL replaces TV in slot 11 and is built on Nine Inch Nails. It has eight algorithms, each rebuilt from a sound
the sources document, from "Closer" to The Social Network's "In Motion". The sources are Wikipedia, Sound On Sound
(Alan Moulder), MusicRadar and Soundtoys; the file's header marks what is inferred. Its knobs are CUTOFF, GRIT,
CRUSH and SQUASH. The picture is three see-through LED dot layers swept by a scan line, with a different scene for
each algorithm.

## Desire 0.8.0

DISCOVERY replaces FLOOR in slot 12 and is built on Daft Punk. It has eight algorithms, each rebuilt from a
documented sound, from "Da Funk" to "Get Lucky" and the TRON: Legacy score. The sources are Wikipedia, Sound On
Sound and MusicRadar, and the file's header marks what is inferred. Its knobs are CUTOFF, RESO, PUMP and VOCODE.
The picture is a pyramid of light bars above a scrolling LED strip, with a different scene for each algorithm.

## Desire 0.7.0

CURRENTS replaces DANGEROUS in slot 9 and is built on Tame Impala. Its nine algorithms each rebuild a documented
sound from Kevin Parker's records: the sources are Sound On Sound, MusicRadar, Premier Guitar and Wikipedia, and
the file's header marks what is inferred. Its knobs are CUTOFF, PHASER, TAPE and DRIVE. Its picture is flow lines
bending round a sphere, with an oscilloscope trace.

CHANGE's picture is now a detailed Magic 8 Ball, with no figure. Its die turns up an answer on every note.

FLY no longer reads past the end of its trail when its glow is high (found by the fuzzer).

Six pictures are cheaper to send to the screen and draw: BELIEVE, BUTTERFLY, IMAGE, LOVE, KILLING and ISLAND. Their
slow motion and cross-fades now step instead of changing every frame.

## Desire 0.6.0

DANGEROUS now spans Michael Jackson's solo albums, not only *Dangerous*: nine algorithms, each rebuilt from a
documented sound (Sound On Sound, MusicRadar, Wikipedia; the file's header marks what is inferred) from "Rock with
You" to "Scream", and a picture that changes scene with the algorithm. Its knobs are CUTOFF, DECAY, SWING and DRIVE.
KILLING's TICK knob now turns the clock click fully off at 0 (it used to keep a tenth of it).

## Desire 0.5.0

Five instruments now emulate the gear their albums were made with, from interviews and credits (each file's
header names its sources and how sure they are). FERRIS becomes FREQUENCY: Sylvan Esso's Phonogene, Ableton
vocoder and Hyve on *Free Love*, plus a RADIO knob for the radio-transmitter-to-boombox print on almost every
song, and a new picture of a transmitter and a boombox on a rooftop. COMPUTER plays Ninajirachi's Ableton
devices, Serum and a Synplant-style mutation; CHANGE the Diva, Repro, Prophet VS, Moog Rogue, D-50 and Juno-106
Adam Thein named for *DECIDE*; ORGANILLO the sources documented for LATIN MAFIA's album (no synths are); DIABLO
co-producer Federico Vindver's rig (none is documented for *BAÑO MARÍA* itself). CHANGE, DIABLO and ORGANILLO have
new knob names; a state saved by 0.4 keeps their knob positions.

## Desire 0.4.1

EARRINGS (Malcolm Todd, *Sweet Boy*) has no guitar strings any more: its eight algorithms are patches of a Roland
Juno-106 (the JU-06A shown in a breakdown of "Art House") and a Wurlitzer 120 electric piano, the gear community
sources tie to his records. Knobs CUTOFF, CHORUS, LFO and DRIVE; the picture swaps the strings for the two keyboards.

## Desire 0.4.0

Seven instruments are replaced in their slots by instruments built from seven more albums: FERRIS (Sylvan Esso,
*Free Love*; KOI's egg), COMPUTER (Ninajirachi, *I Love My Computer*; PIP's egg), DANGEROUS (Michael Jackson,
*Dangerous*; nine algorithms, DANGER the ninth), CHANGE (Djo, *DECIDE*), EARRINGS (Malcolm Todd, *Sweet Boy*),
ORGANILLO (LATIN MAFIA, *TODOS LOS DÍAS TODO EL DÍA*) and DIABLO (CA7RIEL & Paco Amoroso, *BAÑO MARÍA*), in
place of ROMANCE, BUNNY, SMOKE, DISK, SUNSET, BLOOD and BILLIONS. Their algorithms are named after the albums'
tracks, and their pictures send 3-17 KB a frame on average. A state saved by 0.3.0 loads, but the seven replaced
slots keep its knob settings and colours until they are reset.

## Desire 0.3.0

The eleven h1 instruments desire still had are replaced in their slots by instruments from Magdalena Bay's
*Imaginal Disk*: ROMANCE (KOI's egg), VAMPIRE (HAUNT's egg), TUNNEL, IMAGE, KILLING, ANGEL, LOVE, TV, FLOOR,
FEAR (TILT's egg and BOUNCE knob) and DISK. Every instrument is synthesized now: h1's recorded samples and
BARD's drone are gone. The pictures of PRETTY, BELIEVE, BUNNY, FLY, ISLAND, BLOOD and BUTTERFLY send far less to
the panel (PRETTY 82 to 30 KB a frame, BUNNY 70 to 7 KB). A state saved by 0.2.0 loads, but the eleven replaced
slots keep its knob settings and colours until they are reset.

## Desire 0.2.0

Five album instruments in place of h1's COZY, ORBIT, PIP, LAVA and TURBO: PRETTY, BELIEVE, BUNNY, SMOKE (nine
algorithms) and FLY, each keeping its slot's easter egg. BLOOD has a new picture. The splash is a subway car with a
cave-painting map, and the name flash shows the instruments as a subway line. Fixes BILLIONS drawing past its
particles on SILK, HARP, BASS and CHOIR (0.1.0). A state saved by 0.1.0 loads, but the five replaced slots keep
0.1.0's knob settings and colours until they are reset.

## Desire 0.1.0 (unreleased)

Identity `FM-1_214...`. A fork of h1 0.4.0 themed on *Desire, I Want to Turn Into You*: five new instruments
(ISLAND, SUNSET, BLOOD, BUTTERFLY, BILLIONS), the album's palette on the sixteen, and a butterfly splash at start.
The saved state holds 21 instruments (3656 bytes), so h1 0.3/0.4 states are not loaded.

## 0.4.0

Identity `FM-1_481000400`. What the GitHub issues and Reddit asked for most, USB audio stems, and the
fixes since 0.3.2 (0.3.3 was never released: it is all here). Saved states and loops from 0.3.x load as
they were; every new setting starts as before.

**Loops**
- A take can be shorter or longer than the loop (#69). With LAYERS on and a loop recorded, BARS on the SEQ page
  is the next take's length. Longer than the loop: the loop repeats itself out to it first, so a 2-bar drum
  take is under the 8-bar chords you record next. Shorter: the take closes itself once it is that long and
  repeats over the whole loop, so a 2-bar drum pattern goes under a 16-bar melody without playing it eight
  times.
- **SONG**: parts made of the layers, played one after another. In the layer view (PLAY held), mute the layers
  a part should leave out and press OCT+: that is a part. Make as many as 16, then press EDIT to turn the song
  on. The loop plays one part a pass, the next as it comes round, and the last goes back to the first. OCT-
  takes the last part off. The view's title says `SONG 2/4` while it plays. With the song on, the part says
  what is heard (a solo still wins); a layer recorded after the parts were made plays in all of them. The
  parts are saved with the loop, and CLEAR ALL clears them. In STEP the same, a part a time round the pattern.

**A new PLAY page** (after SETUP, with SELECT)
- **FX**: EACH (as before) or ALL. ALL gives every instrument the FX of the one in hand, and a change on the FX
  page goes to all of them, so a change of instrument (or a layer on another) no longer changes the echo or the
  space.
- **MAX VOL**: a cap on MASTER, from 100% down to 20%. MASTER all the way up then gives what it gave at that
  place, so the FM-1 can be handed to someone without it getting loud.
- **KEY VEL**: the velocity the FM-1's own keys play at: 127 as before, or down to 32, so they sit with an
  external keyboard's softer notes.
- **TRANSP**: the panel's keys up or down to 12 semitones. Scale and root stay on the keys you play, so a shape
  you know (C minor, say) plays in another key.

**Lights**
- SETUP's LEDS has a third setting, **SCALE**: the keys in the KEYS page's scale are lit (the roots, on
  CHROM), a played one goes dark, and the sequencer's steps stay off the keys.

**Fixes to loops and layers**
- A deleted loop no longer comes back (#71). The loop h1 kept before 0.3.0 was never emptied, and came back
  whenever the loop's own space held none (another firmware had it, say). It is emptied now, once the loop
  is safely in its new place.
- CLEAR ALL clears the layers too (#55, #71): the layer view shows only what is recorded, and a solo left on a
  cleared layer no longer silences the takes after it.
- The steps and the layers are saved with the loop, while it plays (#39, #71). They were saved only once
  nothing sounded, so a pattern written, or a layer recorded, while the loop or the steps played could be gone
  after a power-off, and the layer view could miss layers that still played. A loop saved by 0.3.2 whose
  layers were lost gets them back, at full and heard.
- With SNAP on, the arpeggiator's notes go into the loop on its own RATE (#49). They were snapped to 1/16,
  which broke triplets and 1/32s.

**USB audio stems**
- The USB audio input has ten channels: the mix on 1 and 2 as before, and four stereo stems on 3 to 10. The
  instruments of the loop's layers, in the layer view's order, get a stem each (the instrument in hand the
  next free one), and the fourth carries the rest. Stems are dry: ECHO, SPACE and TONE are on the mix only.
  A DAW sees one track per channel; `tools/h1_stems.py` splits a ten-channel recording into stereo files.

## 0.3.2

Identity `FM-1_481000302`.

**Screen**
- The frame rate is back on FM-1s with the newer flash chip. 0.3.1 sent the picture to the screen at 12 MHz
  on those units, against 60 on the others, and a busy picture took three times as long to send. SCREEN's
  AUTO is now the fast clock on every unit. If a screen shows noise or wrong colours, set SCREEN to SAFE on
  the SETUP page.

## 0.3.1

Identity `FM-1_481000301`. Fixes from the GitHub issues and Discord since 0.3.0, the layer view, MIDI extras
and a loop you can take out as a MIDI file. Saved states and loops from 0.3.0 load as they were; every new
setting starts off, so nothing changes until you turn it on.

**Screen**
- FM-1s from the newer production run have a different screen, and h1 showed it in the wrong colours. h1 now
  sends the screen the same setup the stock firmware does, at start, and runs the newer screen at a slower,
  safe clock. Older units look as before. **SCREEN** on the SETUP page picks the clock: AUTO (the default,
  by unit), FAST, or SAFE if a screen still shows noise. (0.3.2 makes AUTO the fast clock on every unit.)

**Crackles and dropouts**
- No more crackle at the start (#64), and no more dropouts with the key lights flickering (#58). Both came
  from flash erases, which stall the sound while they run. The loop's space is now erased a sector at a time,
  and only while nothing sounds, and the instrument in hand and its knobs save once nothing sounds (or
  after half a minute at most, or at once on SAVE).
- No more loud crackle after three or four looped instruments (#66). That was the sound taking longer than it
  has. When the sound runs out of time for a while, h1 now plays fewer voices at once, lets go of releasing
  notes faster, and gives the voices back once there is room. Nothing changes until the load is high.

**Fixes**
- A note no longer sticks after turning the arpeggiator off with keys held (#56).
- Layers of the same instrument are independent (#55, #52): a layer's note starts on that layer's own
  knobs, so turning TILT's BOUNCE (or any instrument's knobs) after a take no longer changes the drums
  already recorded. LAYERS on or off, the take keeps what it was recorded with.
- A USB-MIDI keyboard on USB host no longer says NOT MIDI when it is one (#54). fm1-base's host now waits for
  slow keyboards and reads every MIDI endpoint.
- USB audio: the FM-1 now gives the computer a serial number of its own (from its chip). Without one, a
  computer (macOS in particular) can go on treating it as whatever firmware was last on that USB port, and
  not see its audio input.
- EDIT on a settings page goes back to the home screen with the knob strip up (#49). The step lights show
  the pattern only on the SEQ page or while writing steps, unless LEDS on the SETUP page says SEQ.
- ORBIT's UFO now needs a key held for twenty seconds, and comes once in ten minutes at most (#62).

**Layer view**
- With LAYERS on, hold PLAY: the sixteen white keys are the sixteen layers, lit where a layer is heard (a soloed one
  blinks). Tap a
  key to mute or unmute that layer. Hold a key to hear only that layer (solo); hold it again for all of
  them. Hold a key and turn SELECT for that layer's volume. Hold a key and press REC to clear that layer.
  Mutes, solo and volumes are saved with the loop.
- With LAYERS on and the sequencer running, PLAY stops it on a quick tap with nothing else touched, so
  holding it for the layer view never stops the loop.

**MIDI**
- A new MIDI page (after SEQ, with SELECT): **CHAN** (ALL, or 1 to 16, in and out), **BEND** (OFF, 2 or 12
  semitones), **WHEEL** (the mod wheel deepens the live modulation) and **PEDAL** (a sustain pedal on
  CC 64). All off by default.
- KEYS' HOLD has a third setting, **ARP**: the keys latch only while the arpeggiator is on.
- MIDI out goes on CHAN's channel (channel 1 when it is ALL).
- The loop can be taken out as a MIDI file: a computer asks for it over USB-MIDI with a SysEx message and h1
  sends the loop back, one layer a track. `tools/h1_loop_mid.py` turns what comes back into a `.mid` file.
  SysEx, because it needs nothing new on the device (no USB storage) and works on any computer that talks
  MIDI.

**Sound**
- URCHIN, COZY's TINE and REED, and TURBO are brighter the harder they are played, as the other FM
  instruments are.
- LAVA's high notes fold less, so they no longer turn harsh and gritty.
- ORBIT's pulse and HAUNT's choir no longer jump at the end of each swell; HAUNT's bells and KNOT no
  longer alias on high notes.

**Setup**
- A new SETUP page (after MIDI): **ANIM** (OFF shows the instrument's name and algorithm instead of its
  picture), **EGGS** (OFF turns off everything hidden in the pictures), **SCREEN** (see above) and
  **LEDS**.
- Holding REC for three seconds to clear everything now asks first: the screen says `TAP REC: CLEAR ALL`,
  and only a tap of REC within three seconds clears it. Any other button keeps everything.

## 0.3.0

Identity `FM-1_481000300`. Two drum machines, and the fixes from the GitHub issues so far.

**Instruments**
- **TILT** (the fifteenth): electronic drum kits, 8-bit first, on a pinball table that is a drum kit. The
  kick is the flippers, the snare and toms the bumpers, the crash fires the plunger. Knobs TUNE, DECAY,
  BOUNCE, BITS.
- **PLUNK** (the sixteenth): drum kits of recorded hits (gong, bells, darbuka, congas, timpani, anvil) on a
  steel tongue drum in a garden in the rain. Knobs TUNE, DECAY, WIND, STORM.
- A few of the pictures hide something for whoever plays them a certain way, some with a sound of their own.

**USB**
- Hold OCT− and OCT+ for a second: the USB port plays host to a USB-MIDI keyboard (#23), which needs its own
  power or a powered hub. The screen and the screen reader name it when it connects. Hold again to go back
  to the computer. Never saved: every start is a USB device.

**Room**
- fm1-base's system fonts (the update, crash and safe-mode screens) are stored trimmed and compressed:
  the same pixels in far less flash, which makes room for new instruments. Text on those screens draws a
  little slower.

**Loop**
- Takes layered on the loop no longer go missing. The loop held 384 events (a press and a release a note),
  across every layer, and quietly dropped whatever came after: three light layers on eight bars filled it
  and the fourth was lost. It now holds 2,048 (1,024 notes), a note never goes in without room for its
  release, and when the loop is full the screen says **LOOP FULL** instead of dropping notes in silence.
- BARS goes up to **128** (1, 2, 4, 8, 16, 32, 64, 128). The bound on a loop is now its notes, not its bars:
  1,024 notes across all layers, so 128 bars holds eight notes a bar.
- A loop that is still playing is kept through a power-off (#39). It used to be saved only once it had been
  stopped with PLAY, because a save erases flash and that stalls the sound; a loop left playing was lost.
  It now goes into flash erased ahead of time (at start, or while nothing sounds), a little at a time while it
  plays, so nothing is heard. A power-off in the middle of a save leaves the loop before it.
  Saves go one after another into the space set aside, so a loop left playing has room for dozens of
  takes before it next stops; a big loop (over about 600 notes) has room for three. Once it stops, the
  space is cleared again.
  The instrument in hand and its knobs are saved once nothing sounds, as before.

**Sound**
- LAVA has a ninth algorithm, **HOOVER** (#24): two PWM saws (a saw plus a copy of it swept along, the old
  Juno trick) a little apart, a swoop up into every note, and a light fold. FOLD sets how far the sweep goes
  and LEAN how far apart the two saws are. Its lamp turns into a whirl that twists harder the further it
  sweeps. Every other instrument keeps eight.
- The saved state is version 9 and a saved loop version 2, so a recorded note can name a ninth algorithm.
  Version 9 has room for sixteen instruments and says how many it was saved with, so instruments added
  later come up as new without another change of format.
  States and loops saved by 0.2.2 load as they were; an older firmware refuses a version 9 state and
  starts fresh.
- EDIT + MASTER no longer turns everything else up (#38). While MASTER was the instrument's volume,
  everything's volume was held at a level worked out on a different curve from the knob's, so the other
  instruments and the loop's layers jumped louder (at half way, by about 12 dB) until the knob came back
  through it. The held volume is now the knob's own, and it is held from the moment EDIT goes down, so a
  nudge too small to count does not move it either.
- BARD's drone no longer cuts out when the playing stops. It went within about a tenth of a second of the
  last note dying away; it now holds for a little over a second (a rest between phrases keeps it going)
  and then dies away over a few seconds, the way a wheel runs down or a bag empties.
- ECHO no longer turns grainy the longer the unit is on (#31). Its read position was worked out in a
  float from a counter that never stops, so after about 13 minutes it lost the fraction of a sample,
  then whole samples, and only a restart brought it back. It now sounds the same after hours as at
  start.

**Name**
- h1 is also called handy-1. Listings read handy-1 (h1): `firmware.json` takes its name from a new
  `title` in `app/fm1.toml`. The id, the package's file names and the USB name stay `h1`.

## 0.2.2

Identity `FM-1_481000202`. From the first round of feedback after the launch.

**Sound**
- No more crackle or fuzz on loud chords. Six keys at once on most instruments came to two to five
  times full scale, and the soft clip at the end bent every peak. A limiter with 0.7 ms of look-ahead
  now holds the mix under that point and lets go over about 100 ms; a note or two at an ordinary level
  goes through untouched. Loud chords are a little quieter than before, and clean.
- A voice taken over while it still sounds (fast runs on eight voices) no longer jumps: the new note
  starts where the old one was.
- COZY's DUST pops are half as loud. They were the loudest thing in the mix.

**Velocity**
- Notes from a MIDI keyboard (USB or TRS) play at their velocity: about 20 dB from the softest to the
  hardest, and darker the softer they are. The FM-1's own keys play at full, as before.
- The loop and the step sequencer record the velocity and play it back.

**Layers**
- LAYERS is on by default, and comes on with the update. Record a loop, change instrument, press REC
  and play over it: that is a new layer. SEQ + REC still turns it off.
- Each layer keeps its own settings: the instrument, the algorithm, the four knobs, ENV and LFO, as
  they were when its take ended. Record a bass on COZY, turn the same COZY into a pad and record over
  it: the bass stays a bass. (The effects are still one chain, following the instrument in hand.)
- The screen says so: changing instrument over a loop shows `REC: NEW LAYER`, a take shows
  `LAYER 2`, `LAYER 3`, and a dot for each layer sits by the loop's progress line.

**The loop survives a power-off**
- The loop and its layers are saved to flash once the loop is stopped and nothing sounds (stop it with
  PLAY), and come back after a restart. They go in a sector pair of their own (0xDE000) through the
  platform's storage, which knows both flash chips (P25Q80 and UC25HQ80); the boot loader and the
  panel's calibration are not touched.

**USB audio and MIDI out**
- The FM-1 is a USB audio input beside its USB MIDI: a computer or a phone records it straight off the
  cable, at MASTER.
- MIDI out over USB: the keys, the arpeggiator and the sequencer's notes on channel 1, and CC 20-23 as
  the four knobs turn. Notes and an all-notes-off (CC 123) that came in over MIDI are not sent back.
  (The FM-1's TRS jack is an input only, so there is no MIDI out there.)

**Under the hood**
- Saved state version 8. A 0.2.0 or 0.2.1 state (version 6) loads as it was, with LAYERS turned on. A
  0.2.1 or older firmware does not read a version 8 state: going back loses the settings.

## 0.2.1

EDIT held and MASTER: the instrument's volume, and MASTER waits for the knob to come back. The CC0
recordings named in fmhub.json.

## 0.2.0

The graphics pass, BARD and TWANG on CC0 recordings, and each instrument's own volume (EDIT held and
SELECT).

## 0.1.0

The first release: fourteen instruments, the loop recorder and step sequencer, LAYERS, the
arpeggiator and the metronome.
