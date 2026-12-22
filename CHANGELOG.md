# Changelog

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
