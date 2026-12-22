# Changelog

## 0.2.0 — tested in Logic 2026-12-22

- 13 presets, on the panel and in Logic's preset menu. They leave Key, Scale, Lowest Note, Velocity and Start alone.
- Randomize Pitches: new values for the 16 step knobs only.
- The 28 scales of the other particledots plugins.
- Reset (a ratio, or Reset Now) and Clock Chance for each axis, with a seed. Neither is on the module.
- Six new controls, all at the end of the list (60 in all). Projects saved with 0.1.0 open and play as before: checked
  on 500 random projects saved by the 0.1.0 plugin, identical MIDI.
- Panel: the two axis boxes are a little tighter, the grid sits a little higher, and Gates no longer has its own note
  (the knobs show the drum notes). Same window size.
- Tested in Logic by Bryn on 2026-12-22, commit 1a3a69a, all passed in one round. M4 Mac mini: a 0.1.0 project
  opening unchanged, presets, Randomize Pitches, a new scale, Reset, Chance and seed, saving and reopening.
  Intel Mac: install, a preset and playing.

## 0.1.0 — first build (milestone 1 of 1)

- A 16-step, 4 x 4, two-clock sequencer as an AU MIDI effect and VST3, modelled on the Nonlinear Circuits Bindubba from its
  published build guide, schematic and circuit board artwork. Not an NLC product.
- /1 and all 14 Divide & Conquer ratios for both clocks, directions and jumps; short and held jumps; Jump Now; two jump
  rules (As wired, As described).
- Notes with key, scale, range and inversion, or Gates (one drum note for each step); note length, velocity, same step.
- Follow song or Restart. Incoming MIDI passes through.
- The complete control list (54 controls). Panel as approved in GUI draft 1; Zoom 75 to 200 %.
- Tested in Logic by Bryn on 2026-12-21 on both Macs (M4 Mac mini and Intel), commit e2cd953, all passed in one round:
  install and panel; steps 1 to 16 with a
  melody; the /3 and /7 jump example; starting from bar 3; Jump Now; Gates and stopping; saving and reopening a project.
