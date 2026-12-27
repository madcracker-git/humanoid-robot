# The robot's program

**All rights reserved, not open source.** First version, 26 December 2026. Tested on the real iPad with a simulated robot, **not yet on a real ESP32 or real servos.**

| Part | Runs on | What it does |
|---|---|---|
| `esp32/humanoid/` | ESP32-S3 in the chest | Moves the 16 servos, walks, and keeps every safety rule |
| `ipad/` | iPad mini with Linux | Touch buttons, setup, clothes, STOP. Runs from memory, so it needs no PC |
| `test/` | PC | Tests, and a simulated robot that uses the same `core.h` |
| `first-link-test/` | iPad and PC | The first test of the cable link |

## 1. Put the program on the ESP32

1. Robot's battery **unplugged**. All servos unplugged.
2. Open `esp32/humanoid/humanoid.ino` in the Arduino IDE. Board: **ESP32S3 Dev Module**. USB CDC On Boot: **Disabled**.
3. Plug the PC into the port marked **UART** or **COM**, never the one marked USB. Upload.
4. Open the Serial Monitor: 115200, line ending **New Line**. It must say "Servos are off".
5. With the servo driver powered and no servo plugged in, measure its **OE pin**: 2.4 V or more while you hold the reset button, and also after it starts.
6. After switching on, the legs wait 10 seconds before the first stand, since the hips may still be warm.

## 2. Start the iPad

1. With Linux running on the iPad and its cable on the PC, run `ipad/robot-on.sh` in Git Bash.
2. The "Robot" page appears. Now move the cable to the robot and switch the robot on.
3. The page changes from "Robot not connected" to "Servos are off" by itself.
4. To get the iPad's desktop back: cable on the PC again, then press **Close**.

## 3. Set up all 16 joints, once

Hold the robot in the air, by the body. Press **Setup**. For each joint:

1. **Move to middle.** Use Trim - and + until it stands as the text says.
2. **Move to test.** It must move the way the text says. Wrong way? Press **flip** and start again with 1.
   Right way, but too far or not far enough? Use Size - and +. A phone's angle app helps.
3. Press **Both are right**. The robot remembers it, also without power.

The legs refuse to stand until all 8 leg joints are done.

## 4. Tests without the iPad (manual, steps 70 and 71)

In the Serial Monitor. Sending any line stops a test.

| Type | What happens |
|---|---|
| `HELP` | Shows the list |
| `JAM 4` | Joint 4 swings gently and must go limp after 2 seconds. Joints are numbered as in step 58 to 60 |
| `FUSE 4 7` | The same without that rule, up to 2 minutes. Only with a **spare servo** at a knee. It can ruin it |
| `HIPS` | Walks on the spot, up to 5 minutes. Send any line when a hip goes limp |
| `STAND` | Stands, up to 5 minutes |
| `LIMITS 60 90` | Saves your **shortest** walking and standing times in seconds. The program uses half of each |

Until you have saved your times, it may walk for 12 seconds and stand for 15.

`HIPS` and `STAND` run on even if the PC is unplugged. Hold the robot and keep a hand near its main switch.

## 5. Drive it

**Start**, then **Stand up**, **2, 4 or 6 steps**, **Turn left**, and so on. After walking it sits down by itself and rests.
**Sit down** is the gentle way to stop. **STOP** switches every servo off at once: the robot goes limp and falls if nobody holds it.

## 6. Dress it

Press **Clothes** and tap an outfit. It fills the iPad's screen.

- **Swipe** left or right for the next outfit. **Tap** it to get the buttons back. After 30 seconds without a touch the clothes return.
- While servos may be on, a red **STOP** bar stays over the clothes. It disappears when they are off.
- If something is wrong (robot not answering, fault, hot iPad), the buttons come back by themselves.

**Your own clothes**, on the PC, in the folder `ipad/`. Python with Pillow is needed.

| To add | Do this |
|---|---|
| A picture or photo | Put it into `my-clothes/`, then `python make_clothes.py`. Upright, 768 x 1024 or larger, is best. Edges are cut to fit |
| A jersey with a name and number | `python make_clothes.py --jersey ASHA 7` |
| Changed drawings | Edit `outfits.py`, then `python make_clothes.py --all` |

Then run `robot-on.sh` again. The iPad takes up to 48 outfits, about 1 MB each.
For robots that you sell, use only pictures that you made or may use: no brands, film heroes, club logos or strangers' photos.

## Rules inside the ESP32, whatever the iPad asks for

- Servos are off after switching on, a reset or a power cut, until someone presses Start.
- The iPad silent for 1 second, or this program stuck: all servos off.
- Arm servos: 2 seconds for each move, then limp. A grip: 5 seconds, then limp.
- Legs: a time limit, then it sits and rests at least as long.
- Joint limits, level soles and foot spacing are checked again before every single movement, 50 times a second.
- A hand closes only with the elbow bent 55 degrees or more and the arm not behind the body.

## What it can't do yet

- It has **no sense of balance** and can't feel a fall, a jam or a servo's real position. Hold it, always.
- It can't measure the robot's battery. Listen for the battery alarm, then press Sit down.
- The camera eye and distance eye have no program yet.
- A limp arm may sink. At the next move it goes back quickly, so keep fingers away.

## For developers

Tests: `g++ -std=c++17 -O2 -static test/core_test.cpp -o core_test && ./core_test`.
`core_test poses.txt` writes the walk's poses for the check against the 3D model.
iPad program: `g++ -std=c++17 -O2 -static -o brain brain.cpp` in Debian on the iPad.
