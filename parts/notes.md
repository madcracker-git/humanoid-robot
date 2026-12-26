# Parts in India: notes (26 December 2026)

Full list: parts.csv. "Confirmed yes" means I read the price on the shop's own page that day.
"Search copy" means I saw it only in a search result. Prices and stock change, so check before paying.

## Rough cost, without what you own
| Group | Rupees |
|---|---|
| Robot parts, with the Hobbywing 6 V supply | 17,720 |
| Filament (4 spools; most is left over) | 5,541 |
| Charger, alarm, safety bag | 1,177 |
| Tools | 1,922 |
| **Total** | **about 26,400** |
| Same, with two cheap "300W 20A" converters instead | about 21,000 |

Delivery is extra. About Rs 1,350 of this is my own estimate: screws, pins, glue and elastic from local shops, and the 0.75 A resettable fuses.
Not counted: 16 servos, iPad, printers, Lightning cable.
Some listings do not say whether GST is included (The Engineer Store), so allow about 5 to 10% more.

## Power: change to a 3S battery
**Do not use the planned 2S battery with 6 V step-down converters.**
- A step-down converter needs a higher input than its output. A 2S pack falls to about 6.4-7.0 V in use, almost no room above 6 V.
- The "300W 20A" module accepts 6-40 V on paper, but its own shop pages suggest 10-40 V and 15 A.
- The "12A 300W" module needs 7 V or more. The XL4016 "8 A" module is listed at 4-40 V in its title but 8-36 V in its text.
- I found no Indian listing for a step-up/down converter that gives 6 V at 15 A from 2S.

| Choice | Verdict |
|---|---|
| **3S LiPo + Hobbywing UBEC 25A HV at 6.0 V** | **Best.** Made for 3S and for servos, 25 A continuous. Fits the present 60 x 40 x 18 tray |
| 3S LiPo + two 300W 20A modules | Works on paper, saves about Rs 5,300. 60 x 53 x 27 mm each, so new trays. Load-test first |
| 2S LiPo + buck-boost | No suitable part found in India |
| 2S LiPo straight to the servos | No. 8.4 V is above the MG996R's limit (sellers say 6.6 or 7.2 V) |
| 2S LiPo + 16 high-voltage servos | Works, but the servos you own would go unused. Consider for a later version |

### What it changes
- Battery: 3S 1500 mAh, up to 75 x 35 x 25 mm, about 116-120 g. It was 75 x 35 x 18 mm, 95 g.
- One 6 V supply feeds all 16 servos. The arm converter and its 10 A fuse go away.
- Battery current drops by a third. At 15 A of servo current: about 9-10 A from 3S, about 14 A from 2S (my sums, 90% efficiency).
- Main fuse 15 A instead of 20 A. The 5 V branch keeps its 5 A fuse.
- Low-battery cut-off at **9.9 V**, not 6.4 V. Alarm stays at 3.5 V a cell. The UBEC also drops its main input below 9 V.
- Order: battery, 15 A fuse, main switch, cut-off, then split to the UBEC and to the 5 A fuse and 5 V converter.
- 14 AWG wire stays. All 1000 uF capacitors stay on the 6 V side (16 V or 25 V type).
- Do not connect anything to the UBEC's backup battery input.
- Risk: if the 5 V converter fails, up to 12.6 V could reach the iPad. Test it for an hour with a load first. For the product, add an over-voltage clamp after its fuse.

## Low-battery cut-off
- **Common 2S protection boards are not suitable.** One cuts at 5.8 V, another at 5.4 V (2.7 V a cell). Both are too low for a LiPo, and they are rated 10-16 A.
- 3S 20 A boards (Rs 69) do not state their cut-off voltage. Treat them as last-resort protection only.
- **XY-CD60L** is adjustable. OUT mode, dn = 9.9 V, UP = 11.1 V. Set the forced start time (FOP) to a few seconds so that starting load does not trip it.
- Its amps are not confirmed. A clone's manual names a 20 A 14 V DC relay. Read the relay's print, and reject one marked 10 A. Then run it at 10 A for 15 minutes and feel it.
- When it cuts, the robot goes limp and falls. The alarm must come first, and the program should sit the robot down when the battery is low.

## Three other changes
1. **OE resistor: 2.2 k, not 10 k.** Adafruit says OE is already pulled low on this board. If that resistor is 10 k (I recall so, not confirmed), a 10 k pull-up gives only 1.65 V. The chip wants about 2.3 V for "off". With 2.2 k it gets 2.7 V. First measure OE to GND with the board unplugged.
2. **The 1.1 A resettable fuse may not protect a stalled hand servo.** It is only sure to trip at 2.2 A, and MG996R stall figures range from 1.4 A to 2.5 A. A 0.75 A type trips at 1.5 A and is a better start. Neither replaces a time limit in the program: relax the grip after a few seconds. Measure one servo's holding and stall current before buying.
3. **The capped 5 x 20 fuse holder is 28 x 9.7 x 18 mm.** The fuse board model has 22 x 8.6 x 10 mm, so 16 will not fit on 90 x 70 mm. Use a 120 x 80 mm board.

A 3 A fuse protects the wires against a short. It will not blow from a stalled servo at 2.5 A.

## ESP32-S3 boards
- Buy one with two USB-C ports that says ESP32-S3-WROOM-1. The second port is the chip's own USB, on GPIO19 (D-) and GPIO20 (D+).
- On Espressif's DevKitC-1 both pins are on the header. I could not see that on the copies' pages, so read the print on the board.
- Some copies do not join the "5V" pin to the USB until a small "IN-OUT" pad is soldered (from memory, not checked). Feeding 5 V into the 5V pin is what matters here: measure 3.3 V before joining anything.
- On N8R8 and N16R8 boards leave GPIO35, 36 and 37 free (from memory: the chip's extra memory uses them).

## Hard to get in India
- XIAO ESP32S3 Sense: robocraze and probots sold out, robu.in seen in stock.
- VL53L5CX board: one confirmed in stock, and it is probably 25.4 mm square, not 12.7 x 17.8 mm.
- 3S 1500 mAh LiPo: in stock at rees52, sold out at three others. Courier limits on LiPo can slow it.
- Hobbywing UBEC 25A HV: few sellers.
- Resettable fuses: DigiKey India or a big electronics market.
- A switch really rated 20-25 A at 12 V DC: car or auto-electric shop.
- Teal or cream PETG.

## Not confirmed
- Anything at robu.in or zbotic.in: their pages block automated reading. Price and stock are from search copies.
- Screw hole spacing of the converters, cut-off and VL53L5CX board. No shop gives it. Leave cable-tie trays.
- Real amps of the XY-CD60L, KCD4 switch, lever connectors and cheap converters.
- Hole for the KCD4 switch (drawn 28 x 22), pin pitch of the fuse holder, size of the ESP32 copies.
- Local prices for screws, pins, glue and elastic.
- Rules for selling: check BIS registration for the battery and charger, and transport rules for LiPo packs. I did not research this.

## Where key facts came from
- 300W 20A module: https://quartzcomponents.com/products/300w-20a-dc-dc-buck-converter-step-down-module
- UBEC: https://www.hobbywing.com/en/products/ubec-25a-hv95 (seen through search)
- 2S boards: https://quartzcomponents.com/products/2s-15a-7-4v-nmc-li-ion-battery-protection-board-bms-module and https://quartzcomponents.com/products/2s-16a-18650-lithium-battery-protection-bms-module
- Cut-off settings: https://cdn.shopify.com/s/files/1/1509/1638/files/CD60L_datasheet.pdf
- XH-M609: https://probots.co.in/xh-m609-dc-12v-36v-battery-over-voltage-discharge-protection-switch-module-charger-lead-acid-lithium-ion.html
- OE pin: https://learn.adafruit.com/16-channel-pwm-servo-driver/pinouts.md
- ESP32-S3 pins: https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html
- Sensor board, Pololu: https://www.pololu.com/product/3417
