# desire — DIWTTIY-inspired fork of h1 for the M-VAVE FM-1
Branch: `feat/desire-theme`. Delivery: `ask-on-risk`. Test runner: `tests/run_tests.sh` inside the `h1dev` Docker image
(`MSYS_NO_PATHCONV=1 docker run --rm -v "$(pwd -W):/w" -w /w h1dev sh tests/run_tests.sh`).

## Specs
- S1 (user request, L1): "quiero que le hagas un firmware personalizado basado en el H1 ... inspirado en el album Desire, I Want To Turn Into You de coraline polachek, tanto en sonidos como en estetica". (Album is by Caroline Polachek, 2023.)
- S2 (phase 2, chosen by user L2): theme + selection: album palette, names and splash across the whole firmware, plus 5 new instruments built from scratch, one per key song. The existing 16 instruments stay, recoloured.
- S3 (phase 1, after S2, L2): full reskin: the 16 instruments reworked, each inspired by an album track, with new sounds and pictures.
- S4 (assumption): the fork has its own identity (name `desire`, own package id prefix, own save magic) so it never loads h1's saved state with h1's inks, and is not presented as h1 or as an official Caroline Polachek product (unofficial fan tribute).
- S5 (assumption): all existing tests stay green; size/golden asserts are updated only where the instrument count changes.

- S6 (L7): "quiero que te inspires especificamente en las canciones: Pretty In Possible, Bunny Is A Rider, I Believe, Fly To You, Smoke, Blood And Butter, haz todas las mejoras visuables posibles inspirandote en el arte conceptual del album"
- S7 (L8, L9): replace five h1 instruments in place (same slot index): COZY→PRETTY (0), ORBIT→BELIEVE (1), PIP→BUNNY (5), LAVA→SMOKE (9, keeps the ninth algorithm), TURBO→FLY (13). Each keeps its slot's easter egg (cue + detection ported from the old file) so tests/eggs.c holds with renamed instruments. BLOOD gets a richer picture. "al terminar tu mismo corre los comandos para instalarlo en el disposotivo".
- S8 (from research L10): verified concept art: cover = Polachek on all fours in a subway car, headphones, coffee-stained dress; "the subway maps look like cave paintings"; wall ads that "make no sense" (Russh). Subway map by Yuma Burgess. Bunny Is a Rider video = dim labyrinth of boxes with taped labels ("storage facility of my mind"). Smoke video = volcanic stage imagery, rising smoke, glowing red symbols, exorcism-like dance. No videos found for Pretty in Possible, I Believe, Fly to You, Blood and Butter (pictures for those are interpretation of sound and lyrics).

New instruments (S2), appended after PLUNK:
| Name | Song | Sound | Picture |
|---|---|---|---|
| ISLAND | Welcome to My Island | bratty formant "vocal" lead with yodel-style octave flips and pitch-bend scoops | an island, palm, sea rising/falling |
| SUNSET | Sunset | Spanish/Morricone nylon guitar (Karplus-Strong), strum and rasgueado | sun sinking over a horizon, heat shimmer |
| BLOOD | Blood and Butter | bagpipe: reedy chanter over a constant drone | rolling hills/field, drone pipes, pulsing heart |
| BUTTERFLY | Butterfly Net | choir pad ("aah" formants, detuned ensemble) | butterflies fluttering, a sweeping net |
| BILLIONS | Billions | glassy sky-blue pluck/bell arp with shimmer | billions of particles/stars rising |

## Tasks
- T1 [S4,S5] inline: identity (fm1.toml, firmware.json/fmhub.json, magic/version), register 5 slots (NINST/NSLOT 21, tables, asserts, tests, loop-mid tool), stub instruments — status: done (suite green)
- T2 [S2] inline: DIWTTIY palette for the 16 existing instruments + splash/boot screen — status: done, be65f36
- T3..T7 [S2] delegated (writer trigger a: 5 independent units, disjoint files `core/inst_<name>.c`): ISLAND, SUNSET, BLOOD, BUTTERFLY, BILLIONS — status: done, 17fdead eb820ce c82e0cd c73fef6 2285d18
- T8 [S2,S5] inline: algo_gain rows, docs (README, CHANGELOG), full suite, renders — status: done (suite + fuzz green, 0 warnings), 6440f4b; device .fwsc build pending
- T9 [S7] inline: stubs for PRETTY/BELIEVE/BUNNY/SMOKE/FLY in place of COZY/ORBIT/PIP/LAVA/TURBO; tests retargeted (eggs.c names, ninth.c SMOKE, knobs.c shared list) — status: done (uncommitted until writers land)
- T10..T14 [S6,S7,S8] delegated (writer trigger a, disjoint `core/inst_<name>.c`): PRETTY, BELIEVE, BUNNY, SMOKE, FLY — status: done, 6e77b0b 41ef2e1 6dfffc3 07bd84f bdb76f4 75fb5bc
- T15 [S6,S8] delegated: BLOOD picture upgrade (`core/inst_blood.c`) — status: done, 9654ae4
- T16 [S8] inline: splash as a subway car with a cave-painting subway map; subway-map motif in UI — status: done, 99bb972
- T17 [S5,S7] inline: gains, docs, suite, device build, install on the FM-1 — status: built (desire-0.2.0.fwsc, image 561840 B, SRAM free 16872 B); installed on the FM-1 2026-12-03, device reports FM-1_214000200
- T18.. [S3] remaining reskins of h1 instruments — status: not started

## Log
- L1 (2026-12-02, user): "Me he comprado un M-VAVE FM-1, quiero que le hagas un firmware personalizado basado en el H1 (https://thefirmwarehub.com/firmware/h1/), la idea es que sea inspirado en el album Desire, I Want To Turn Into You    de coraline polachek, tanto en sonidos como en estetica"
- L2 (2026-12-02, user): "Dale, arranca primero por la 2 y luego por la 1"
- L3: h1 v0.4.0 (MIT, commit d239dbf) cloned to `h1/`. Device `.fwsc` needs JieLi toolchain + AC79 SDK (not available locally); host build + tests run in Docker image `h1dev` (python:3.12-bookworm + clang/gcc + pillow). Album facts from Wikipedia: bagpipes (Blood and Butter), Trinity Choir (Butterfly Net, Billions), Morricone-style guitar (Sunset), "sky-blue synths" (AllMusic).
- L4: T1 done. Files were checked out CRLF by Git for Windows; repo set to `core.autocrlf false` and re-checked out (scripts must be LF for the container). NSLOT 16→21 makes the v9 state 3656 bytes, so an h1 v9 save (3344) is refused and desire starts fresh with its own inks; h1 v4-v8 states are still read (same magic, kept so the old-state tests hold). Build name `desire`, id prefix `FM-1_214`. The JieLi Linux toolchain and AC79 SDK are public downloads (see `.github/workflows/ci.yml`), so the `.fwsc` can be built in Docker. tests/knobs.c "it hears its own" requires every instrument's sound to move with its knobs.
- L5: Writers delivered all five (previews in build/preview/<name>/). SUNSET gain 0.45→0.32 (tests/volume.c "at 50 it is a quarter as loud" failed: soft clip at full); BILLIONS gain 0.4→0.5. BUTTERFLY sends ~62 KB/frame to the panel (KNOT ~33 KB): trim its light beams if the device frame rate drops. Nothing was listened to by ear; levels are RMS-matched to KNOT. Engram unavailable this session: mirror `odd/desire-theme/tasks` pending.
- L6: Device build in Docker image `h1fw` (JieLi Linux toolchain + AC79 SDK v1.2.1). First build failed: image 612520 B > app slot 581564 B, SRAM headroom 6484 < 8192. Fixed in 7ba01ca: SMALL on the remaining draw functions, `unity_opt = "z"`, four sustained sample zones dropped (SHAWM 67, FIDDLE 74, CELLO 57 and 72: neighbours transpose up to ~5 semitones further), BILLIONS NPT 160→96. Result: image 577708 B, SRAM free 8548 B; `desire-0.1.0.fwsc` sha256 34e0dc39…b0f1. Not yet tried on a device. Next: phase 1 (S3).
- L7 (2026-12-02, user): "Okay, quiero que hagamos algunas modificaciones, quiero que te inspires especificamente en las canciones: Pretty In Possible, Bunny Is A Rider, I Believe, Fly To You, Smoke, Blood And Butter, haz todas las mejoras visuables posibles inspirandote en el arte conceptual del album"
- L8 (user): "Sacrifico instrumentos"
- L9 (user): "Si, usa ese mapeo y al terminar tu mismo corre los comandos para instalarlo en el disposotivo"
- L10: research (Wikipedia, Russh, Dazed, Uproxx, TWNTYTHREE) summarised in S8. Memory: image margin ~3.8 KB, so new songs replace h1 instruments.
- L11: Fixes found by the suite: BILLIONS SILK/HARP/BASS/CHOIR drew past NPT after the 160→96 cut (fuzz, ASan; also in 0.1.0); PRETTY release 78→50 (SAVE waits for silence; tests/basic.txt); stems residual 26%→6% by giving BUNNY PIP's envelope/FX and SMOKE/PRETTY their predecessors' FX (stems exclude ECHO/SPACE). Suite, fuzz and 0 warnings green.
