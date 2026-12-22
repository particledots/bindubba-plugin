# SWITCHYARD

A 16-step sequencer with two clocks, as a MIDI effect for Logic Pro (AU, with a VST3 alongside). The steps form a 4 x 4
grid: one clock moves along the rows, the other down the columns.

It is modelled on the **Nonlinear Circuits Bindubba Sequencer**, a Eurorack module. **SWITCHYARD is not an
NLC product and is not affiliated with Nonlinear Circuits.** It has no NLC code (the module has no firmware), panel art or
logos. It was written from NLC's published build guide, BOM, schematic and circuit board artwork.

For Bryn's own use. Built plugins are not distributed.

Status: **version 0.2.0, tested in Logic by Bryn on 2026-12-22: all passed, first build.** The tested build is
commit 1a3a69a. On the M4 Mac mini: a project saved with 0.1.0 opened with the same knobs, scale and notes;
presets; Randomize Pitches (only the 16 step knobs moved); a new scale; Reset; Chance and Chance Seed; saving
and reopening. On the Intel Mac: install, a preset and playing. 0.1.0 passed on both Macs on 2026-12-21.

## Install

Unzip the build and double-click `Install-Unofficial-Plugin.command` (installs the Audio Unit). In Logic, on a Software
Instrument track: MIDI FX slot > Audio Units > particledots > Switchyard, then press play. Apple Silicon and Intel,
macOS 11 or newer.

The package of the newest green build is in a private draft release of this repo. It is not on the Actions page, because
the repo is public.

## The controls

**Horizontal** (which column) and **Vertical** (which row), each:

| Control | What it does | Default |
|---|---|---|
| Clock | how often this axis moves: /1 or one of the 14 Divide & Conquer ratios | /1 and /4 |
| Direction | Forward, Reverse, or a ratio: forward for the first half of it, back for the second | Forward |
| Jump | Off, or a ratio: this axis jumps on each one | Off |
| Jump Length | Short: one jump. Hold: the jump lasts half the ratio; meanwhile the axis ignores its clock and follows the other one | Short |
| Jump Now | the same by hand, while Logic plays. With Hold it lasts as long as you press | |
| Chance | how many of this axis's clock ticks get through; the rest are missed | 100 % |

Ratios: /1, /1.5, /2, /2.5, /3, /3.5, /4, /5, /7, /8, /16, /32, /64, /128, /256.

**Reset and seed** (neither is on the module):

| Control | What it does | Default |
|---|---|---|
| Reset | Off, or a ratio: both axes go back to step 1 on each one | Off |
| Reset Now | the same by hand, while Logic plays | |
| Chance Seed | 1 to 999: which ticks Chance misses. It does nothing with both at 100 % | 1 |

**Presets and Randomize** (under the grid): 13 presets, also in Logic's own preset menu. A preset sets the pattern and
never changes Key, Scale, Lowest Note, Velocity or Start. "(edited)" shows after the name once something a preset sets
is different; choose the preset again to load it again. **Randomize Pitches** turns the 16 step knobs to new places and
changes nothing else.

| Preset | What it is |
|---|---|
| Init | every control a preset sets, at its default |
| Thirds Drift | the rows move every third clock |
| Jumping Sevens | the jump example below |
| There and Back | the columns go forward, then back |
| Backwards Rows | the columns run in reverse against /5 rows |
| Uneven Gait | /1.5 against /5, with a jump |
| Holding Pattern | a held jump |
| Home Every Bar | a long pattern cut short by Reset |
| Loose Couplings | clocks that miss |
| Slow Shunting | slow clocks over three octaves |
| Sparse Signals | short notes and many rests |
| Night Freight | a low line in 1/8 notes |
| Drum Yard | Gates, for a drum instrument |

**The yard**: a pitch knob for each step, with the note it will send, and a lamp to click: lit sounds, unlit is a rest.
Double-click a knob to put its default back. The lit row and column cross at the step that is playing. The small diamonds
are the only steps a jump can land on with Jump Rule "As wired".

| Output | What it does | Default |
|---|---|---|
| Send | Notes: the step's pitch. Gates: a drum note for each step, C1 (step 1) to D#2 (step 16) | Notes |
| CV | Out, or Inverted: high knobs play low notes | Out |
| Lowest Note, Range | the note at the bottom of the knobs, and how far they reach | A1, 2 octaves |
| Key, Scale | the pitch goes to the nearest note of the scale, one of 28 (below) | A minor pentatonic |
| Note Length | the full step, or part of a /1 clock | Full step |
| Velocity | drag, or double-click and type | 100 |
| Same Step | if a clock or jump lands on the step already playing: Tie carries on, Repeat plays it again | Tie |

| Timing | What it does | Default |
|---|---|---|
| /1 Equals | 1/4, 1/8, 1/16 or 1/32 | 1/16 |
| Start | Follow song: the position is worked out from bar 1. Restart: step 1 wherever you press Play, jump or cycle | Follow song |
| Jump Rule | see below | As wired |

**The 28 scales** are the list in the other particledots plugins: Major (Ionian), Dorian, Phrygian, Lydian,
Mixolydian, Aeolian, Locrian, Harmonic Minor, Melodic Minor, Harmonic Major, Hungarian Minor, Phrygian Dominant, Double
Harmonic (Byzantine), Neapolitan Minor, Neapolitan Major, Enigmatic, Major Pentatonic, Minor Pentatonic, Blues,
Hirajoshi, In Sen, Kumoi, Iwato, Whole Tone, both Octatonics, Prometheus and Chromatic.
In Logic's automation lists there are two: **Scale 28** is what the panel's menu writes. **Scale** is the 12-scale control
of 0.1.0, kept so old projects and automation still work; it counts only while Scale 28 says "Old Scale menu".

Zoom (75 to 200 %) is saved with the project. Every control can be automated; Randomize is a button, not a control.

## Behaviour

- Step 1 sounds at bar 1; the first tick of a clock is one whole clock later. With /1 and /4 it counts 1 to 16.
- When several things happen together, the clocks go first, then the jumps (horizontal before vertical), then Reset.
- Reset moves the position only. The clocks keep their own timing.
- Chance misses the same ticks every time for the same seed, so a pattern comes back the same.
- **Follow song** gives the same steps wherever you press Play, as long as the settings are the same. A control changed
  while playing acts from the next tick on; the position is worked out again only at the next start, jump or cycle.
- One note at a time, on MIDI channel 1. Stop, a jump, bypass and All Notes Off end it.
- Incoming MIDI, including keys you play, passes through unchanged.
- During a count-in before bar 1 it is silent.

Example: horizontal /1, vertical /3, horizontal jump /7, As wired:
1 2 3 8 5 6 11 10 11 16 13 14 3 4 1 6 7 8 9 10 11 16 13 14 3

## What is known about the Bindubba, and what is a best reading

**Verified** (traced on the schematic, build guide page 3, and on the circuit board artwork, pages 4 and 5):

- Two 4-bit up/down counters (CD4029). The upper jack of each pair is horizontal and picks the column; the lower is
  vertical and picks the row. Only the 1st and 2nd bits pick the step. The counters are not chained.
- Clocks count on the rising edge. A high Direction input counts backwards. There is no reset input.
- A gate output stays high while its step is selected. The step voltages are not scaled or quantised.
- A Jump input loads its counter for as long as it is high. Bits 3 and 4 load from bits 1 and 2 of the other counter;
  bits 1 and 2 load from its own bits 4 and 3. (The schematic has the vertical counter's last two the other way round.
  SWITCHYARD follows the circuit board.)

**Best reading** (inferred; Bryn does not own a Bindubba):

- **As wired**: because the load is see-through while the jump is high, it ripples until it settles. The axis then has the
  other axis's position with its two bits swapped (1, 2, 3, 4 become 1, 3, 2, 4), so every jump lands on step 1, 7, 10
  or 16.
- **As described**: NLC's text says a jump depends on "the 3rd and 4th bits of the count of the other clock". The traced
  wiring does not show that, so it is offered as a second rule. A jump can then land on any step.
- Both jumps at once have no stable answer on the hardware. Here the horizontal one goes first, so the row decides.
- /1.5, /2.5 and /3.5 are evenly spaced.

**Not from the module**: /1 Equals, Start, scales and ranges, Note Length, Same Step, velocity, choosing Direction and
Jump from a ratio (on the module you patch a divider output in), Reset, Chance and Seed, presets and Randomize.

**Not built yet**: the two slewed outputs (as pitch bend or CC), and MIDI notes triggering Jump and Direction
(planned as 0.3.0).

## How it is checked

- **Engine tests**: the grid against a bit-by-bit model of the two counter chips as wired on the board; a published
  Bindubba 3 counting example; every ratio's timing; the same steps from any start point, block size and sample rate;
  scales, lengths, jumps, cycles, count-in, Reset, Chance, presets; a stuck-note fuzz; and 300 settings that must play
  exactly as 0.1.0 played them. The step orders are printed in the log.
- **SwitchyardCheck**: the plugin layer and panel without a host: control list and saved projects against stored copies,
  the plugin against the engine, every control by mouse, texts and overlaps, what the panel lights against what plays.
- On macOS: universal binary, auval, pluginval level 5.

The engine is plain C++ in `engine/`, the plugin in `plugin/`, the check program in `check/`. Third-party licences:
`THIRD-PARTY-LICENSES.txt`.
