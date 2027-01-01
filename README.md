# Shielded Dual-Band Conformal Helmet Antenna with Anti-Jamming Sector Switching

Team Signal Surfers, College of Engineering Guindy, Anna University.

An eight-element helmet antenna (4 at 433 MHz, 4 at 1.3 GHz) over a copper shield, with sector-switching control logic.

## Contents
| Path | What it is |
| --- | --- |
| `cst/DesignHacks_woHead.cst` | CST model without head |
| `cst/DesignHacks_withHead.cst` | CST model with head |
| `model/Human_Head_4layer.step` | Four-layer head model |
| `firmware/helmet_controller.c` | Sector switching, jamming response, tuning, fail-safe (C99) |
| `docs/Signal_Surfers_Final_12_Slides.pptx` | Presentation |

## Test the controller logic
    gcc -std=c99 -Wall -Wextra -DHOST_TEST firmware/helmet_controller.c -lm -o ctl_test && ./ctl_test

The 11 host tests pass. The code has not been run on hardware.

## Status
Simulation only; nothing has been fabricated or measured. The L-band match with the head model still needs retuning.

## Credits
Head model based on "Human head" by ADAMA (Sketchfab), CC Attribution, modified.
