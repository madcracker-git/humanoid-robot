// USB host side of the iPad cable. The iPad shows up as a USB serial device (CDC-ACM) next to a network card.
#pragma once
#include <usb/usb_host.h>
#include <freertos/stream_buffer.h>

namespace ipad {
static StreamBufferHandle_t rx, tx;              // bytes from and to the iPad
static volatile bool connected = false;
static usb_host_client_handle_t client;
static usb_device_handle_t dev;
static usb_transfer_t *in, *outT, *ctrl;
static uint8_t newAddress = 0, comm = 0, data = 0, epIn = 0, epOut = 0;
static volatile bool gone = false, inBusy = false, outBusy = false, ctrlBusy = false, inBad = false, outBad = false;
static int tries = 0; static int64_t tryAt = 0;

static void onEvent(const usb_host_client_event_msg_t *m, void *) {
  if (m->event == USB_HOST_CLIENT_EVENT_NEW_DEV) { newAddress = m->new_dev.address; tries = 0; tryAt = 0; }
  else if (m->event == USB_HOST_CLIENT_EVENT_DEV_GONE) gone = true;
}
static bool broken(usb_transfer_status_t s) { return s != USB_TRANSFER_STATUS_COMPLETED && s != USB_TRANSFER_STATUS_CANCELED && s != USB_TRANSFER_STATUS_NO_DEVICE; }
static void onIn(usb_transfer_t *t) {
  inBusy = false; if (broken(t->status)) inBad = true;
  if (t->status == USB_TRANSFER_STATUS_COMPLETED && t->actual_num_bytes > 0) xStreamBufferSend(rx, t->data_buffer, t->actual_num_bytes, 0);
}
static void onOut(usb_transfer_t *t) { outBusy = false; if (broken(t->status)) outBad = true; }
// After a disturbance on the cable the direction stands still until it is cleared.
static void clearEnd(uint8_t ep) { usb_host_endpoint_flush(dev, ep); usb_host_endpoint_clear(dev, ep); }
static void onCtrl(usb_transfer_t *) { ctrlBusy = false; }

// Finds the serial port's two interfaces in the iPad's description of itself.
static bool findPort() {
  const usb_config_desc_t *c; if (usb_host_get_active_config_descriptor(dev, &c) != ESP_OK) return false;
  const uint8_t *p = (const uint8_t *)c, *end = p + c->wTotalLength; int acm = -1; uint8_t now = 255, cls = 0; epIn = epOut = 0;
  for (p += p[0]; p + 2 <= end && p[0] >= 2 && p + p[0] <= end; p += p[0]) {
    if (p[1] == USB_B_DESCRIPTOR_TYPE_INTERFACE && p[0] >= 9) { now = p[2]; cls = p[5]; if (cls == 2 && p[6] == 2) acm = now; }
    else if (p[1] == USB_B_DESCRIPTOR_TYPE_ENDPOINT && p[0] >= 7 && acm >= 0 && now == acm + 1 && cls == 10 && (p[3] & 3) == 2) (p[2] & 0x80 ? epIn : epOut) = p[2];
  }
  comm = acm; data = acm + 1; return acm >= 0 && epIn && epOut;
}
static bool control(uint8_t request, uint16_t value, const uint8_t *body, uint16_t len) {
  if (ctrlBusy) return false;
  usb_setup_packet_t *s = (usb_setup_packet_t *)ctrl->data_buffer;
  s->bmRequestType = 0x21; s->bRequest = request; s->wValue = value; s->wIndex = comm; s->wLength = len;
  if (len) memcpy(ctrl->data_buffer + 8, body, len);
  ctrl->device_handle = dev; ctrl->bEndpointAddress = 0; ctrl->callback = onCtrl; ctrl->num_bytes = 8 + len; ctrl->timeout_ms = 500;
  ctrlBusy = true; if (usb_host_transfer_submit_control(client, ctrl) != ESP_OK) { ctrlBusy = false; return false; }
  for (int i = 0; i < 50 && ctrlBusy; i++) usb_host_client_handle_events(client, pdMS_TO_TICKS(10));
  return !ctrlBusy;
}
static void closeDevice() {
  connected = false;
  if (epIn) { usb_host_endpoint_halt(dev, epIn); usb_host_endpoint_flush(dev, epIn); }
  if (epOut) { usb_host_endpoint_halt(dev, epOut); usb_host_endpoint_flush(dev, epOut); }
  while (inBusy || outBusy || ctrlBusy) usb_host_client_handle_events(client, pdMS_TO_TICKS(10));
  usb_host_interface_release(client, dev, data); usb_host_device_close(client, dev); dev = nullptr; gone = false; inBad = outBad = false; epIn = epOut = 0;
}
static bool openDevice(uint8_t address) {
  if (usb_host_device_open(client, address, &dev) != ESP_OK) { dev = nullptr; return false; }
  if (!findPort() || usb_host_interface_claim(client, dev, data, 0) != ESP_OK) { usb_host_device_close(client, dev); dev = nullptr; epIn = epOut = 0; return false; }
  static const uint8_t coding[7] = {0x00, 0xC2, 0x01, 0x00, 0, 0, 8};      // 115200 8N1, only a formality here
  control(0x20, 0, coding, 7); control(0x22, 3, nullptr, 0);
  inBad = outBad = false; connected = true; return true;
}
static void hostTask(void *) { for (;;) { uint32_t f; usb_host_lib_handle_events(portMAX_DELAY, &f); if (f & USB_HOST_LIB_EVENT_FLAGS_NO_CLIENTS) usb_host_device_free_all(); } }
static void clientTask(void *) {
  for (;;) {
    usb_host_client_handle_events(client, pdMS_TO_TICKS(5));
    if (gone && dev) closeDevice();
    gone = false;
    if (newAddress && !dev && esp_timer_get_time() >= tryAt) {              // a few tries, half a second apart
      uint8_t a = newAddress; if (openDevice(a) || ++tries >= 6) { if (newAddress == a) newAddress = 0; } else tryAt = esp_timer_get_time() + 500000;
    }
    if (!connected) continue;
    if (inBad && !inBusy) { clearEnd(epIn); inBad = false; }
    if (outBad && !outBusy) { clearEnd(epOut); outBad = false; }
    if (!inBusy) {
      in->device_handle = dev; in->bEndpointAddress = epIn; in->callback = onIn; in->num_bytes = 64; in->timeout_ms = 0;
      inBusy = true; if (usb_host_transfer_submit(in) != ESP_OK) inBusy = false;
    }
    if (!outBusy) {
      size_t n = xStreamBufferReceive(tx, outT->data_buffer, 63, 0);       // 63: never a full packet, so none needs an empty one after it
      if (n) { outT->device_handle = dev; outT->bEndpointAddress = epOut; outT->callback = onOut; outT->num_bytes = n; outT->timeout_ms = 0;
               outBusy = true; if (usb_host_transfer_submit(outT) != ESP_OK) outBusy = false; }
    }
  }
}
static bool begin() {
  rx = xStreamBufferCreate(1024, 1); tx = xStreamBufferCreate(2048, 1);
  usb_host_config_t h = {}; h.intr_flags = ESP_INTR_FLAG_LEVEL1;
  if (usb_host_install(&h) != ESP_OK) return false;
  usb_host_client_config_t c = {}; c.max_num_event_msg = 5; c.async.client_event_callback = onEvent;
  if (usb_host_client_register(&c, &client) != ESP_OK) return false;
  if (usb_host_transfer_alloc(64, 0, &in) != ESP_OK || usb_host_transfer_alloc(64, 0, &outT) != ESP_OK || usb_host_transfer_alloc(64, 0, &ctrl) != ESP_OK) return false;
  return xTaskCreatePinnedToCore(hostTask, "usb host", 4096, nullptr, 4, nullptr, 0) == pdPASS
      && xTaskCreatePinnedToCore(clientTask, "ipad", 4096, nullptr, 3, nullptr, 0) == pdPASS;
}
}  // namespace ipad
