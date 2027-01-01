# Shielded Dual-Band Conformal Helmet Antenna

**With anti-jamming sector switching**
Team Signal Surfers · College of Engineering Guindy, Anna University
DesignHacks · Hardware track · NSG, Ministry of Home Affairs

<p align="center"><img src="docs/images/cad.png" width="300" alt="CST model of the helmet antenna on a head"><br><em>Our CST model: eight patches on a shielded helmet</em></p>

## Our team
| Name | Register number |
| --- | --- |
| Sudarshan V | 2023105063 |
| Kishore V | 2023105061 |
| Sham Sundar S | 2023105554 |
| Manoj Prasanna R | 2023105553 |

This project is the joint work of all four of us.

## Why we built this
A commando clearing a narrow corridor should not have to worry about a radio antenna catching on a door frame. The whip on a vest radio snags, sits low and is easily blocked by walls and by the wearer. We moved the antenna to the highest practical point, the helmet, and kept it flat.

## What we designed
- Four UHF patches (433 MHz) and four L-band patches (1.3 GHz), each band with its own sectors.
- A 0.2 mm copper shield between the antennas and the head.
- Control logic that changes sector when a link is blocked or appears jammed, and falls back to the front UHF antenna if power fails (proposed).

```mermaid
flowchart LR
  U[4 UHF patches] --> S1[UHF 4-way switch] --> F[Low-pass filter] --> R[UHF radio]
  L[4 L-band patches] --> S2[L-band 4-way switch] --> V[Camera video link]
  C[STM32 controller] --> S1
  C --> S2
  G[Motion sensor] --> C
  M[UHF monitor receiver] --> C
```

## Simulation outputs
These results are for our straight-patch baseline in CST Studio Suite.

### Return loss (S11)
| UHF, without head | UHF, with head |
| :---: | :---: |
| ![S11 UHF without head](docs/images/uhf_nohead.png) | ![S11 UHF with head](docs/images/uhf_head.png) |
| **L band, without head (port 5)** | **L band, with head (port 8)** |
| ![S11 L band without head](docs/images/l_nohead.png) | ![S11 L band with head](docs/images/l_head.png) |

The UHF patch holds its resonance near 435 MHz with the head in place. The L-band patch shifts to about 1.385 GHz and is only about -3 dB at 1.3 GHz, so retuning it is our next task.

### Radiation pattern and SAR (with head)
| UHF pattern | L-band pattern | SAR, 433 MHz | SAR, 1.3 GHz |
| :---: | :---: | :---: | :---: |
| ![UHF pattern](docs/images/ff_uhf.png) | ![L band pattern](docs/images/ff_l.png) | ![SAR 433 MHz](docs/images/sar_uhf.png) | ![SAR 1.3 GHz](docs/images/sar_l.png) |

| Measure | UHF (port 1) | L band (port 8) |
| --- | --- | --- |
| Directivity | 2.81 dBi | 2.96 dBi |
| Gain, excluding mismatch | 0.3 dBi | 2.6 dBi |
| Total efficiency | 53% | 43% |
| Peak 1 g SAR at 5 W (limit 1.6 W/kg) | 0.56 W/kg | 0.058 W/kg |

### Refining the UHF patch
The straight patch also resonated near 1.33 GHz. We narrowed its shorted half from 60 mm to 20 mm, which moved that mode to 1.83 GHz (simulated without the head).

![S11 of stepped UHF patch](docs/images/stepped_s11.png)

## Try it yourself
Open the models in `cst/` with CST Studio Suite. The four-layer head is in `model/`. To test the controller logic:

    gcc -std=c99 -Wall -Wextra -DHOST_TEST firmware/helmet_controller.c -lm -o ctl_test && ./ctl_test

It runs 11 tests covering switching, jamming response, retuning, faults, head turns and alarms.

## Where the project stands
Everything here is simulation and PC-tested code; we have not built or measured hardware yet. Our UHF gain is below the 2.04 to 3.84 dBi of the 433 MHz reference paper. Next come L-band retuning, SAR on all ports, fabrication and testing.

## Repository
`cst/` models · `model/` head STEP file · `firmware/` controller · `docs/` slides and figures

## Credits
Head model based on "Human head" by ADAMA (Sketchfab), CC Attribution, modified.
