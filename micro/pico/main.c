/* The Bible on a Raspberry Pi Pico, or any board with the same chip.
 *
 * Plugged into a computer, tablet or phone, it's a USB drive with the whole Bible on it, and a serial
 * port that answers lines such as "john 3:16". A board with the Pico W's wireless chip also makes an
 * open Wi-Fi network called "FREE BIBLE", which works from any charger, and answers over Bluetooth. */
#include "air.h"
#include "radio.h"
#include "power.h"
#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"
#include "tusb.h"

static int wireless;

void breathe(void) {
  tud_task();
  if (wireless) cyw43_arch_poll();
}

/* ---- The cable ---- */

static void out(void *me, const char *s, unsigned n) {
  absolute_time_t end = make_timeout_time_ms(500);
  (void)me;
  while (n && tud_cdc_connected()) {
    unsigned k = tud_cdc_write(s, n);
    s += k; n -= k;
    if (k) { end = make_timeout_time_ms(500); continue; }
    tud_cdc_write_flush();
    breathe();
    if (time_reached(end)) return; /* nobody's reading */
  }
}
static void say(const char *s) { out(0, s, strlen(s)); tud_cdc_write_flush(); }

static void cable(void) {
  static char line[128];
  static unsigned n;
  static int greeted;
  if (!tud_cdc_connected()) { greeted = 0; n = 0; return; }
  if (!greeted) {
    greeted = 1;
    say("\r\nPower in the Blood. Type a place such as john 3:16.\r\n> ");
  }
  while (tud_cdc_available()) {
    int c = tud_cdc_read_char();
    if (c == '\r' || c == '\n') {
      if (!n) continue;
      line[n] = 0;
      n = 0;
      say("\r\n");
      pw_command(line, PW_COLOR, 80, out, 0);
      say("\r\n> ");
    } else if (c == 8 || c == 127) {
      if (n) { n--; say("\b \b"); }
    } else if (c >= ' ' && n < sizeof line - 1) {
      line[n++] = (char)c;
      out(0, line + n - 1, 1);
      tud_cdc_write_flush();
    }
  }
}

int main(void) {
  absolute_time_t end;
  tusb_init();
  /* Let a computer finish meeting the drive before starting the radio, which takes a second. */
  end = make_timeout_time_ms(1500);
  while (!time_reached(end)) tud_task();
  if (!cyw43_arch_init()) {
    /* Lighting the light is the first thing that needs the wireless chip. A board without one fails
     * here, and the drive and the cable carry on. */
    if (!cyw43_gpio_set(&cyw43_state, CYW43_WL_GPIO_LED_PIN, true)) {
      wireless = 1;
      cyw43_arch_enable_ap_mode("FREE BIBLE", 0, CYW43_AUTH_OPEN);
      air_start();
      radio_start();
    } else cyw43_arch_deinit();
  }
  for (;;) {
    breathe();
    cable();
    if (wireless) { air_serve(); radio_serve(); }
  }
}
