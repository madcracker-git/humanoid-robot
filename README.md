# Humanoid robot

**© 2026 madcracker-git. All rights reserved. This is not open source:** you are welcome to look, but no licence is given to copy, change, make or sell the robot or its files. Please ask first.

> **Warning: this is an untested prototype design.** It has not been built. It uses a lithium battery, strong servos and a two-legged body that can fall without warning. The strength figures are calculated, and some parts are not checked at all. Someone qualified in electronics and batteries should check it before anyone builds or powers it.

![The robot](pictures/robot.jpg)

A two-legged robot, about 49 cm tall and 3.4 kg, with an iPad mini 1 in its chest as the brain. State: **first prototype design, 26 December 2026. Not yet built or tested.**

| Folder | What is in it |
|---|---|
| `manual/` | Assembly manual to print, 80 steps |
| `video/` | Assembly video (in this folder on the PC; on GitHub under Releases) |
| `electronics/` | Circuit diagram |
| `parts/` | Full parts list with shops in India, and the notes behind it |
| `print/` | 10 print plates (7 PETG, 1 PLA, 2 TPU) for a 220 x 220 mm bed |
| `design/` | The 3D design's source files |
| `robot-code/` | The robot's program: ESP32 part, iPad part with clothes, tests and instructions |
| `pictures/` | Pictures |

## Order of work

1. Have the circuit checked by someone qualified in electronics and batteries.
2. Buy the parts and measure the switch, sensor, servo horns and cable plug. Enter the sizes in the design.
3. Print one shin and one finger and try them with a real servo and pin.
4. Print the rest, then build by the manual.
5. Put the program on the ESP32 and the iPad, and set up the 16 joints: see `robot-code/README.md`. It is tested with a simulated robot, not yet on a real one.

## Known limits

- The MG996R hips work at about 80% of their limit. Expect a few steps at a time, always held or on a tether. It can fall without warning.
- Each hand should lift about 100 to 150 g. This is calculated, not tested.
- The arms, body shells and iPad lock are not strength tested. The hip part is a rough estimate.
- A standing leg that jams has only a slow fuse as protection, up to 2 minutes.

## Before selling

- Stronger hip servos (same size, about 20 kgf cm), and long tests of a real robot.
- Advice from a professional on battery, charger, toy and radio rules in the countries where it is sold.
- No Apple names or logos in the product's name, and no iPad sold with the Linux setup on it. An iPhone version is planned.
