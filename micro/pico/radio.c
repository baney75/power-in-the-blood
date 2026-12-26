/* Bluetooth, with the usual "serial port" service. Send "john 3:16" and the answer comes back as text.
 * A line that starts with "<" is answered in HTML and ends with a zero, for the page at /bluetooth/. */
#include "radio.h"
#include "power.h"
#include "bible.h"
#include "btstack.h"
#include "pico/time.h"
#include <string.h>
#include <strings.h>

#define TO_US ATT_CHARACTERISTIC_6E400002_B5A3_F393_E0A9_E50E24DCCA9E_01_VALUE_HANDLE
#define FROM_US ATT_CHARACTERISTIC_6E400003_B5A3_F393_E0A9_E50E24DCCA9E_01_VALUE_HANDLE
#define FROM_US_SWITCH ATT_CHARACTERISTIC_6E400003_B5A3_F393_E0A9_E50E24DCCA9E_01_CLIENT_CONFIGURATION_HANDLE

static const uint8_t advert[] = { 2, 1, 6, 11, 9, 'F', 'R', 'E', 'E', ' ', 'B', 'I', 'B', 'L', 'E' };
static const uint8_t more[] = { 17, 7, 0x9E, 0xCA, 0xDC, 0x24, 0x0E, 0xE5, 0xA9, 0xE0, 0x93, 0xF3, 0xA3, 0xB5, 1, 0, 0x40, 0x6E };

static hci_con_handle_t who = HCI_CON_HANDLE_INVALID;
static int listening, waiting;          /* they want answers; the last piece hasn't been confirmed */
static char question[128];
static unsigned asked;
static int ready;                       /* a whole question is in */
static absolute_time_t last;
static char answer[40000];              /* longer than any chapter */
static unsigned size, sent;

static void gather(void *me, const char *s, unsigned n) {
  (void)me;
  if (n > sizeof answer - 1 - size) n = sizeof answer - 1 - size; /* the last one is for the zero */
  memcpy(answer + size, s, n);
  size += n;
}

static int written(hci_con_handle_t c, uint16_t handle, uint16_t mode, uint16_t offset, uint8_t *b, uint16_t n) {
  uint16_t i;
  (void)offset;
  if (mode != ATT_TRANSACTION_MODE_NONE) return 0;
  if (handle == FROM_US_SWITCH && n >= 2) { listening = little_endian_read_16(b, 0) != 0; who = c; }
  if (handle != TO_US || ready) return 0;
  who = c;
  last = get_absolute_time();
  for (i = 0; i < n && !ready; i++) {
    if (b[i] == '\r' || b[i] == '\n') ready = asked > 0;
    else if (b[i] >= ' ' && asked < sizeof question - 1) question[asked++] = (char)b[i];
  }
  return 0;
}

static void event(uint8_t type, uint16_t channel, uint8_t *p, uint16_t n) {
  (void)channel; (void)n;
  if (type != HCI_EVENT_PACKET) return;
  switch (hci_event_packet_get_type(p)) {
  case HCI_EVENT_DISCONNECTION_COMPLETE:
    who = HCI_CON_HANDLE_INVALID;
    listening = waiting = ready = 0;
    asked = size = sent = 0;
    break;
  case ATT_EVENT_HANDLE_VALUE_INDICATION_COMPLETE: waiting = 0; break;
  }
}

void radio_serve(void) {
  if (who == HCI_CON_HANDLE_INVALID || !listening) return;
  if (sent < size) {
    unsigned most = att_server_get_mtu(who) - 3, n = size - sent;
    if (waiting) return;
    if (n > most) n = most;
    waiting = 1; /* before sending, since the answer to it can come at once */
    if (att_server_indicate(who, FROM_US, (uint8_t *)answer + sent, (uint16_t)n)) waiting = 0;
    else sent += n;
    return;
  }
  /* Phones often send a line with nothing at the end, so a pause ends it too. */
  if (!ready && asked && absolute_time_diff_us(last, get_absolute_time()) > 400000) ready = 1;
  if (!ready) return;
  question[asked] = 0;
  size = sent = 0;
  if (*question == '<') { pw_command(question + 1, PW_HTML, 0, gather, 0); answer[size++] = 0; }
  else pw_command(question, PW_PLAIN, 0, gather, 0);
  asked = 0;
  ready = 0;
}

void radio_start(void) {
  static btstack_packet_callback_registration_t hci;
  bd_addr_t none = { 0 };
  l2cap_init();
  sm_init();
  att_server_init(profile_data, 0, written);
  hci.callback = event;
  hci_add_event_handler(&hci);
  att_server_register_packet_handler(event);
  gap_advertisements_set_params(160, 160, 0, 0, none, 7, 0);
  gap_advertisements_set_data(sizeof advert, (uint8_t *)advert);
  gap_scan_response_set_data(sizeof more, (uint8_t *)more);
  gap_advertisements_enable(1);
  hci_power_control(HCI_POWER_ON);
}
