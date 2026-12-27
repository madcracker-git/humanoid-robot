// Humanoid robot: program of the ESP32-S3 in the chest. All rights reserved, not open source.
//
// Arduino IDE: board "ESP32S3 Dev Module", USB CDC On Boot "Disabled". Program through the port marked UART or COM,
// with the robot's battery unplugged. The port marked USB stays empty: the iPad's cable uses its two pins.
// Tests from a PC: Serial Monitor at 115200, line ending "New Line", then type HELP.
#include <Wire.h>
#include <Preferences.h>
#include <esp_task_wdt.h>
#include <esp_timer.h>
#include <esp_random.h>
#include <driver/gpio.h>
#include <soc/gpio_struct.h>
#include "core.h"
#include "usb_ipad.h"

// Pins, as in the circuit diagram
const int PIN_SDA = 8, PIN_SCL = 9, PIN_OFF = 10;        // PIN_OFF high = all servos off
const uint8_t DRIVER = 0x40;                             // the PCA9685 servo driver
const float DRIVER_CLOCK = 25.0e6;                       // most boards are within a few percent; the trim takes up the rest

static robot::Core core;
static robot::Reader fromIpad, fromPc;
static robot::Store toSave;
static volatile bool savePending = false;

// Arduino runs this very early, before setup().
void initVariant() { gpio_set_level((gpio_num_t)PIN_OFF, 1); pinMode(PIN_OFF, OUTPUT); digitalWrite(PIN_OFF, HIGH); }

// The first thing in any crash or hang: servos off. A restart alone would leave the pin as it was.
static void IRAM_ATTR panicOff(arduino_panic_info_t *, void *) { GPIO.out_w1ts = 1UL << PIN_OFF; }

static bool put(uint8_t reg, uint8_t v) { Wire.beginTransmission(DRIVER); Wire.write(reg); Wire.write(v); return Wire.endTransmission() == 0; }
static int get(uint8_t reg) {
  Wire.beginTransmission(DRIVER); Wire.write(reg); if (Wire.endTransmission() != 0) return -1;
  return Wire.requestFrom(DRIVER, (uint8_t)1) == 1 ? Wire.read() : -1;
}
static uint8_t prescale() { return (uint8_t)lroundf(DRIVER_CLOCK / (4096 * 50.0f)) - 1; }
static bool driverOk() { return (get(0x00) & 0xFF7F) == 0x20 && get(0xFE) == prescale(); }
static bool driverStart() {
  bool ok = put(0x00, 0x30) && put(0xFE, prescale()) && put(0x00, 0x20); delay(2);
  return ok && put(0x01, 0x04) && put(0xFD, 0x10) && driverOk();          // all channels off
}
static bool writePulses(const float *us) {
  Wire.beginTransmission(DRIVER); Wire.write(0x06);
  for (int i = 0; i < robot::JOINTS; i++) {
    int n = us[i] > 0 ? (int)lroundf(us[i] * 4096 * 50 / 1e6f) : 0;
    Wire.write(0); Wire.write(0); Wire.write(n & 255); Wire.write(n ? n >> 8 : 0x10);
  }
  return Wire.endTransmission() == 0;
}

static void sendLines() {
  char b[1024]; int n = core.takeOut(b, sizeof b); if (!n) return;
  if (ipad::connected) xStreamBufferSend(ipad::tx, b, n, 0);
  for (char *p = b, *e = b + n; p < e;) {                                 // the PC gets the messages, without their checksum
    char *nl = (char *)memchr(p, '\n', e - p); if (!nl) break;
    if (*p == 'T' && Serial.availableForWrite() > nl - p) { Serial.write((uint8_t *)p + 2, nl - p > 5 ? nl - p - 5 : 0); Serial.write('\n'); }
    p = nl + 1;
  }
}

static void motionTask(void *) {
  esp_task_wdt_add(nullptr);
  bool driver = driverStart(); int misses = 0, n = 0; int64_t before = esp_timer_get_time(); TickType_t wake = xTaskGetTickCount();
  for (;;) {
    vTaskDelayUntil(&wake, pdMS_TO_TICKS(20)); esp_task_wdt_reset(); n++;
    uint8_t b[64]; size_t k;
    while ((k = xStreamBufferReceive(ipad::rx, b, sizeof b, 0)) > 0) for (size_t i = 0; i < k; i++) if (const char *l = fromIpad.feed((char)b[i])) core.command(l, false);
    for (int i = 0; i < 128 && Serial.available(); i++) if (const char *l = fromPc.feed((char)Serial.read())) core.command(l, true);
    int64_t now = esp_timer_get_time(); core.tick((now - before) / 1e6f); before = now;

    if (!core.enable) digitalWrite(PIN_OFF, HIGH);                        // off comes first, before anything that can fail
    bool ok = driver && writePulses(core.pulse);
    if (ok && (n % 25 == 0 || misses)) ok = driverOk();
    if (ok) { misses = 0; if (core.enable) digitalWrite(PIN_OFF, LOW); }
    else if (core.enable && (!driver || ++misses >= 2)) { digitalWrite(PIN_OFF, HIGH); core.fault("the servo driver doesn't answer"); driver = false; }
    else if (!core.enable && n % 50 == 0) driver = driverStart();

    if (core.saveNeeded && !savePending) { toSave = core.store; core.saveNeeded = false; savePending = true; }
    if (n % 10 == 0 && ipad::connected) core.status();
    sendLines();
  }
}

void setup() {
  gpio_set_level((gpio_num_t)PIN_OFF, 1); pinMode(PIN_OFF, OUTPUT); digitalWrite(PIN_OFF, HIGH);
  set_arduino_panic_handler(panicOff, nullptr);
  Serial.setTxBufferSize(2048); Serial.begin(115200); fromPc.plain = true;
  Wire.begin(PIN_SDA, PIN_SCL, 400000); Wire.setTimeOut(10);
  Preferences p; memset(&core.store, 0, sizeof core.store);
  if (p.begin("robot", true)) { if (p.getBytesLength("cal") == sizeof core.store) p.getBytes("cal", &core.store, sizeof core.store); p.end(); }
  core.begin(esp_random());
  core.work = .5f; core.rest = 10;                                        // the hips may still be warm from before a power cut
  bool usb = ipad::begin();
  esp_task_wdt_config_t w = {.timeout_ms = 1000, .idle_core_mask = 0, .trigger_panic = true};      // a hung program restarts, and PIN_OFF goes high
  if (esp_task_wdt_reconfigure(&w) != ESP_OK) esp_task_wdt_init(&w);
  Serial.printf("\nHumanoid robot. Servos are off. Type HELP.%s\n", usb ? "" : " The iPad's USB port didn't start!");
  xTaskCreatePinnedToCore(motionTask, "motion", 8192, nullptr, 10, nullptr, 1);
}

void loop() {                                                              // saves settings, which only change while no leg carries the robot
  if (savePending) { Preferences p; if (p.begin("robot", false)) { p.putBytes("cal", &toSave, sizeof toSave); p.end(); } savePending = false; }
  delay(50);
}
