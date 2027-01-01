# Shielded Dual-Band Conformal Helmet Antenna

**With anti-jamming sector switching** · Team Signal Surfers · College of Engineering Guindy, Anna University
DesignHacks, Hardware track: NSG, Ministry of Home Affairs

## The problem
Indoors, a vest radio's whip antenna snags on doors, sits low and is blocked by walls and the wearer's body.

## Our answer
Move the antenna to the helmet: four UHF (433 MHz) and four L-band (1.3 GHz) shorted patches over a copper shield, with under 10 mm added height.

| Need | Response |
| --- | --- |
| No snagging | Flat patches replace the whip |
| Voice and video | Separate UHF and L-band elements |
| Head exposure | 0.2 mm copper shield under the patches |
| Jamming or blockage | Switch to another sector (proposed logic) |
| Power loss | Front UHF antenna stays connected (proposed) |

```mermaid
flowchart LR
  U[4 UHF patches] --> S1[UHF 4-way switch] --> F[Low-pass filter] --> R[UHF radio]
  L[4 L-band patches] --> S2[L-band 4-way switch] --> V[Camera video link]
  C[STM32 controller] --> S1
  C --> S2
  G[Motion sensor] --> C
  M[UHF monitor receiver] --> C
```

## Simulation results (straight-patch baseline, CST, with head)

| Result | UHF (port 1) | L band (port 8) |
| --- | --- | --- |
| Directivity | 2.81 dBi | 2.96 dBi |
| Gain, excluding mismatch | 0.3 dBi | 2.6 dBi |
| Total efficiency | 53% | 43% |
| Peak 1 g SAR, scaled to 5 W (limit 1.6 W/kg) | 0.56 W/kg | 0.058 W/kg |

A stepped-width UHF patch (shorted half narrowed from 60 mm to 20 mm) moves the unwanted 1.33 GHz mode to 1.83 GHz without the head.

## Controller logic

    gcc -std=c99 -Wall -Wextra -DHOST_TEST firmware/helmet_controller.c -lm -o ctl_test && ./ctl_test

11 host tests cover switching, jamming response, retuning, fault detection, head turns and alarms.

## Where we stand
| Done | Next |
| --- | --- |
| CST design, SAR for one port per band | Retune L band with head (about -3 dB at 1.3 GHz now) |
| Controller logic tested on a PC | SAR on all ports, including the stepped patch |
| Component selection | Fabrication, measurement, hardware and ballistic tests |

Nothing has been fabricated or measured yet. UHF gain is below the 2.04 to 3.84 dBi of our reference paper, which covers 433 MHz only.

CST models, the head STEP file, figures and slides are being added.
