/* Power in the Blood for ESP32 and ESP8266 boards: a Bible in the air.
 *
 * Plug the board into any USB charger. It makes an open Wi-Fi network called "FREE BIBLE". A phone
 * that joins is shown the whole Bible, and can save it to keep, with no internet, app or account.
 * Boards with Bluetooth answer over that as well, ones with their own USB show up as a drive with the
 * Bible on it, and all of them answer lines such as "john 3:16" over the cable, at 115200 baud.
 *
 * The easy way to put this on a board is https://baney75.github.io/power-in-the-blood/boards/, which
 * needs no Arduino. To build it yourself, use firmware.sh, or for an ESP32 choose Tools > Partition
 * Scheme > "Huge APP (3MB No OTA/1MB SPIFFS)" in the Arduino IDE. An ESP8266 needs firmware.sh. */
#if defined(ESP8266)
#include <ESP8266WiFi.h>
#include <DNSServer.h>
typedef WiFiServer Server_;
typedef WiFiClient Client_;
#define HAS_WIFI 1
#else
#include <soc/soc_caps.h>
#include <sdkconfig.h>
#if SOC_WIFI_SUPPORTED && !defined(PW_CABLE_ONLY)
#include <WiFi.h>
#include <NetworkClient.h>
#include <NetworkServer.h>
#include <DNSServer.h>
typedef NetworkServer Server_;
typedef NetworkClient Client_;
#define HAS_WIFI 1
#endif
#if SOC_BLE_SUPPORTED && !defined(PW_CABLE_ONLY)
#include <BLEDevice.h>
#include <BLE2902.h>
#define HAS_BLUETOOTH 1
#endif
#if SOC_USB_OTG_SUPPORTED && !ARDUINO_USB_MODE
#include <USB.h>
#include <USBCDC.h>
#include <USBMSC.h>
#define HAS_DRIVE 1
#endif
#endif
#include "power.h"
#include "book.h"
#include "store.h"

static const char NETWORK[] = "FREE BIBLE";

/* ---- Lines of text, from a cable or from Bluetooth ---- */

/* Gathers a line. Phones often send one with nothing at the end, so a pause ends it too. */
struct Line {
  char text[128];
  unsigned n = 0;
  uint32_t last = 0;
  /* Whether `c` finished a line, which is then in `text`. */
  bool take(char c) {
    last = millis();
    if (c == '\r' || c == '\n') return end();
    if (c == 8 || c == 127) { if (n) n--; }
    else if (n < sizeof text - 1 && (unsigned char)c >= ' ') text[n++] = c;
    return false;
  }
  bool paused() { return n && millis() - last > 400 && end(); }
  bool end() { text[n] = 0; bool any = n; n = 0; return any; }
};

/* Searching uses one list, so only one search can go on at a time. */
#if HAS_BLUETOOTH
static SemaphoreHandle_t searching;
struct Turn {
  Turn() { xSemaphoreTake(searching, portMAX_DELAY); }
  ~Turn() { xSemaphoreGive(searching); }
};
#else
struct Turn { Turn() {} };
#endif

/* ---- The packed text, on a chip that can't see all its flash ---- */

#ifdef PW_DATA_ELSEWHERE
#define PACKED_AT 0x100000 /* firmware.sh puts it here */
extern "C" unsigned pw_data_u16(unsigned long at) {
  static uint32_t kept[129];
  static unsigned long from = 1;
  if (at < from || at + 2 > from + sizeof kept || from & 3) {
    from = at & ~3ul;
    ESP.flashRead(PACKED_AT + from, kept, sizeof kept);
    yield(); /* A search takes a few seconds, and the Wi-Fi can't wait that long. */
  }
  const uint8_t *b = (const uint8_t *)kept + (at - from);
  return b[0] | b[1] << 8;
}
#endif

/* ---- Wi-Fi ---- */

#if HAS_WIFI
static Server_ server(80);
static DNSServer dns;
static char address[16];

/* Gathers a page into packets, so that it isn't sent a word at a time. */
struct Packets {
  Client_ &to;
  bool lost = false;
  unsigned n = 0;
  static char b[1400];
  explicit Packets(Client_ &c) : to(c) {}
  void send() { if (n && !lost && to.write((const uint8_t *)b, n) != n) lost = true; n = 0; }
  static void out(void *me, const char *s, unsigned k) {
    Packets *p = (Packets *)me;
    while (k && !p->lost) {
      unsigned m = sizeof b - p->n < k ? sizeof b - p->n : k;
      memcpy(b + p->n, s, m);
      p->n += m; s += m; k -= m;
      if (p->n == sizeof b) p->send();
    }
  }
};
char Packets::b[1400];

/* Everyone being answered. Each gets a part at a time, so a long download doesn't hold up the rest. */
struct Guest {
  Client_ c;
  enum { GONE, ASKING, HEARING } now = GONE;
  uint32_t since;
  bool first, blank;
  unsigned n;
  char line[160];
  pw_visit visit;

  void meet(Client_ &from) {
    c = from;
    c.setNoDelay(true);
    now = ASKING; since = millis(); first = blank = true; n = 0;
  }
  void serve() {
    if (now == GONE) return;
    if (now == ASKING) {
      /* Keep the first line; read past the rest to the blank line that ends them. */
      while (c.available()) {
        char ch = c.read();
        if (ch == '\r') continue;
        if (ch != '\n') { blank = false; if (first && n < sizeof line - 1) line[n++] = ch; continue; }
        if (blank && !first) {
          line[n] = 0;
          pw_ask(&visit, line, address);
          now = HEARING;
          return;
        }
        first = false; blank = true;
      }
      /* Browsers open connections they may never use. */
      if (!c.connected() || millis() - since > 5000) leave();
      return;
    }
    Packets p(c);
    bool more;
    if (visit.words[0]) { Turn mine; more = pw_answer(&visit, Packets::out, &p); }
    else more = pw_answer(&visit, Packets::out, &p);
    p.send();
    if (!more || p.lost) leave();
  }
  void leave() { c.stop(); c = Client_(); now = GONE; }
};
#if defined(ESP8266)
static Guest guests[3]; /* it has little memory */
#else
static Guest guests[6];
#endif

static void wifi() {
  dns.processNextRequest();
  for (Guest &g : guests) {
    if (g.now == Guest::GONE) {
      Client_ c = server.accept();
      if (c) g.meet(c);
    }
    g.serve();
  }
}
static void start_wifi() {
  WiFi.persistent(false); /* don't wear out the flash */
  WiFi.mode(WIFI_AP);
#if defined(ESP8266)
  WiFi.softAP(NETWORK, "", 1, false, 8);
#else
  WiFi.softAP(NETWORK, "", 1, 0, 8);
#endif
  strncpy(address, WiFi.softAPIP().toString().c_str(), sizeof address - 1);
  dns.setErrorReplyCode(DNSReplyCode::NoError);
  dns.start(53, "*", WiFi.softAPIP());
  server.begin();
}
#endif

/* ---- Bluetooth ----
 * The usual "serial port" service, which many phone apps know, and the web page at /bluetooth/ too.
 * Send "john 3:16" and the answer comes back as text. A line that starts with "<" is answered in HTML
 * and ends with a zero, for the page. */

#if HAS_BLUETOOTH
#define SERVICE "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define TO_US "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
#define FROM_US "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"
static BLEServer *radio;
static BLECharacteristic *voice;
static QueueHandle_t heard;

struct Ear : BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c) override {
    String s = c->getValue();
    for (unsigned i = 0; i < s.length(); i++) { char ch = s[i]; xQueueSend(heard, &ch, 0); }
  }
};
struct Door : BLEServerCallbacks {
  void onDisconnect(BLEServer *) override { BLEDevice::startAdvertising(); }
};

/* Each piece waits for the phone to say it has the last one, so none are lost. */
struct Voice {
  uint8_t b[240];
  unsigned n = 0, most;
  String *hold = nullptr;
  Voice() {
    int mtu = radio->getPeerMTU(radio->getConnId());
    most = mtu > 23 ? min((unsigned)mtu - 3, (unsigned)sizeof b) : 20;
  }
  void send() { if (n && radio->getConnectedCount()) { voice->setValue(b, n); voice->indicate(); } n = 0; }
  static void out(void *me, const char *s, unsigned k) {
    Voice *v = (Voice *)me;
    if (v->hold) { v->hold->concat(s, k); return; }
    while (k--) { v->b[v->n++] = *s++; if (v->n == v->most) v->send(); }
  }
};
static void answer_by_radio(const char *line) {
  bool web = *line == '<';
  if (web) line++;
  int style = web ? PW_HTML : PW_PLAIN;
  Voice v;
  if (!strncasecmp(line, "find ", 5)) {
    /* Search first and send after, so that nobody else waits on a slow radio. */
    String all;
    v.hold = &all;
    { Turn mine; pw_command(line, style, 0, Voice::out, &v); }
    v.hold = nullptr;
    Voice::out(&v, all.c_str(), all.length());
  } else pw_command(line, style, 0, Voice::out, &v);
  Voice::out(&v, "\0", web ? 1 : 0);
  v.send();
}
static void bluetooth(void *) {
  static Line line;
  for (;;) {
    char c;
    if (xQueueReceive(heard, &c, pdMS_TO_TICKS(100)) ? line.take(c) : line.paused()) answer_by_radio(line.text);
  }
}
static void start_bluetooth() {
  heard = xQueueCreate(256, 1);
  BLEDevice::init(NETWORK);
  BLEDevice::setMTU(247);
  radio = BLEDevice::createServer();
  radio->setCallbacks(new Door);
  BLEService *s = radio->createService(SERVICE);
  voice = s->createCharacteristic(FROM_US, BLECharacteristic::PROPERTY_INDICATE);
#if defined(CONFIG_BLUEDROID_ENABLED)
  voice->addDescriptor(new BLE2902());
#endif
  s->createCharacteristic(TO_US, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR)->setCallbacks(new Ear);
  s->start();
  BLEAdvertising *a = BLEDevice::getAdvertising();
  a->addServiceUUID(SERVICE);
  a->setScanResponse(true);
  BLEDevice::startAdvertising();
  xTaskCreate(bluetooth, "bible", 8192, nullptr, 1, nullptr);
}
#endif

/* ---- The cable, and the drive ---- */

#if HAS_DRIVE
static USBCDC usb;
static USBMSC drive;
static int32_t read_drive(uint32_t block, uint32_t offset, void *to, uint32_t n) {
  pw_disk_read(block, offset, (char *)to, n);
  return n;
}
static int32_t write_drive(uint32_t, uint32_t, uint8_t *, uint32_t) { return -1; }
static void start_drive() {
  drive.vendorID("Free");
  drive.productID("Holy Bible");
  drive.productRevision("1");
  drive.onRead(read_drive);
  drive.onWrite(write_drive);
  drive.isWritable(false);
  drive.mediaPresent(true);
  drive.begin(pw_disk_blocks, 512);
  usb.begin(115200);
  USB.manufacturerName("Power in the Blood");
  USB.productName("Holy Bible");
  USB.begin();
}
static Stream *const CABLES[] = { &Serial, &usb };
#elif ARDUINO_USB_CDC_ON_BOOT
/* Boards with two sockets have one for the chip's own USB and one for a separate USB chip. */
static Stream *const CABLES[] = { &Serial, &Serial0 };
#else
static Stream *const CABLES[] = { &Serial };
#endif

static void to_cable(void *cable, const char *s, unsigned n) { ((Stream *)cable)->write((const uint8_t *)s, n); }

static void cables() {
  static Line lines[2];
  for (unsigned i = 0; i < sizeof CABLES / sizeof *CABLES; i++) {
    Stream &s = *CABLES[i];
    while (s.available()) {
      char c = s.read();
      unsigned before = lines[i].n;
      if (lines[i].take(c)) {
        s.println();
        Turn mine;
        pw_command(lines[i].text, PW_COLOR, 80, to_cable, &s);
        s.print("\r\n> ");
      } else if (lines[i].n > before) s.write(c);
      else if (lines[i].n < before) s.print("\b \b");
    }
  }
}

void setup() {
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial0.begin(115200);
#endif
#if HAS_BLUETOOTH
  searching = xSemaphoreCreateMutex();
#endif
#if HAS_DRIVE
  start_drive();
#endif
  for (Stream *s : CABLES) {
    s->print("\r\nPower in the Blood. ");
#if HAS_WIFI
    s->print("Join the Wi-Fi network \"");
    s->print(NETWORK);
    s->print("\", or type");
#else
    s->print("Type");
#endif
    s->print(" a place such as john 3:16.\r\n> ");
  }
#if HAS_WIFI
  start_wifi();
#endif
#if HAS_BLUETOOTH
  /* Wi-Fi matters most. Leave Bluetooth off if this chip hasn't the memory for both. */
  if (ESP.getFreeHeap() > 110000) start_bluetooth();
#endif
}

void loop() {
#if HAS_WIFI
  wifi();
#endif
  cables();
  delay(1);
}
