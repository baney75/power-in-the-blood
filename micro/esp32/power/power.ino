/* Power in the Blood for the ESP32: a Bible in the air.
 *
 * Plug the board into any USB charger. It makes an open Wi-Fi network called "FREE BIBLE". A phone
 * that joins is shown the whole Bible, with no internet, app or account. Over USB, at 115200 baud, it
 * answers lines such as "john 3:16".
 *
 * The easy way to put this on a board is https://baney75.github.io/power-in-the-blood/esp32/, which
 * needs no Arduino. To build it yourself: any ESP32 with 4 MB of flash will do. In the Arduino IDE, choose Tools > Partition Scheme >
 * "Huge APP (3MB No OTA/1MB SPIFFS)". Define PW_CABLE_ONLY for a chip with no Wi-Fi. */
#include <WiFi.h>
#include <NetworkClient.h>
#include <NetworkServer.h>
#include <DNSServer.h>
#include "power.h"

static const char NETWORK[] = "FREE BIBLE";

static NetworkServer server(80);
static DNSServer dns;

/* ---- Pages ---- */

static const char HEAD[] =
  "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nConnection: close\r\nCache-Control: max-age=86400\r\n\r\n"
  "<!DOCTYPE html><html lang=en><meta name=viewport content='width=device-width,initial-scale=1'><title>The Holy Bible</title><style>"
  "body{max-width:36em;margin:0 auto;padding:1em;font:1.1em/1.55 Georgia,serif;color:#1a1a1a;background:#fbfaf7}"
  "h1,h2,.c,nav{text-align:center}h3{font-size:1em;margin:1.4em 0 .2em}h4{font-weight:normal;font-style:italic;margin:1em 0 .2em}"
  "p{margin:0 0 .6em}.q{margin:0 0 0 2.5em;text-indent:-1.5em}.u{margin:0 0 0 3.5em;text-indent:-1.5em}.r{color:#777;font-size:.85em}"
  "sup{font-size:.65em;color:#8a6a34;margin-right:.2em;line-height:0}.w{color:#c4161c;font-weight:normal}"
  "a{color:inherit}nav a{display:inline-block;padding:.5em .6em;text-decoration:none}"
  "input{font:inherit;padding:.4em;width:70%}button{font:inherit;padding:.4em .7em}"
  "@media(prefers-color-scheme:dark){body{color:#ddd;background:#111}.w{color:#ff6b63}}@media(monochrome){.w{font-weight:bold}}</style>";

/* Gathers a page into packets, so that it isn't sent a word at a time. */
struct Page {
  NetworkClient &to;
  char b[1400];
  unsigned n = 0;
  explicit Page(NetworkClient &c) : to(c) {}
  ~Page() { send(); }
  void send() { if (n) to.write((const uint8_t *)b, n); n = 0; }
  void put(const char *s, unsigned k) {
    while (k) {
      unsigned m = sizeof b - n < k ? sizeof b - n : k;
      memcpy(b + n, s, m);
      n += m; s += m; k -= m;
      if (n == sizeof b) send();
    }
  }
  void put(const char *s) { put(s, strlen(s)); }
  void put(int v) { char t[12]; put(t, snprintf(t, sizeof t, "%d", v)); }
  static void out(void *me, const char *s, unsigned k) { ((Page *)me)->put(s, k); }
};

static void name(Page &p, int chapter) {
  int k = pw_book_of(chapter);
  p.put(k == 18 ? "Psalm" : pw_book_name(k));
  if (pw_first_chapter(k + 1) - pw_first_chapter(k) > 1) { p.put(" "); p.put(chapter - pw_first_chapter(k) + 1); }
}
static void link(Page &p, const char *path, int n) { p.put("<a href='"); p.put(path); p.put(n); p.put("'>"); }

static void home(Page &p) {
  p.put("<h1><span class=w>&#10013;</span><br>The Holy Bible</h1><p class=c>Berean Standard Bible</p>"
        "<form action=/f class=c><input name=q placeholder='john 3:16, or words to find'> <button>Go</button></form><nav>");
  for (int k = 0; k < 66; k++) {
    if (k == 39) p.put("</nav><hr><nav>");
    link(p, "/b", k); p.put(pw_book_name(k)); p.put("</a> ");
  }
  p.put("</nav>");
}
static void book(Page &p, int k) {
  p.put("<nav><a href=/>Books</a></nav><h2>"); p.put(pw_book_name(k)); p.put("</h2><nav>");
  for (int c = pw_first_chapter(k); c < pw_first_chapter(k + 1); c++) { link(p, "/c", c); p.put(c - pw_first_chapter(k) + 1); p.put("</a> "); }
  p.put("</nav>");
}
static void arrows(Page &p, int c) {
  p.put("<nav>");
  if (c > 0) { link(p, "/c", c - 1); p.put("&larr; "); name(p, c - 1); p.put("</a> "); }
  p.put("<a href=/>Books</a> ");
  if (c < PW_CHAPTERS - 1) { link(p, "/c", c + 1); name(p, c + 1); p.put(" &rarr;</a>"); }
  p.put("</nav>");
}
static void chapter(Page &p, int c) {
  arrows(p, c);
  p.put("<h2>"); name(p, c); p.put("</h2>");
  pw_chapter(c, 0, 0, PW_HTML, 0, Page::out, &p);
  arrows(p, c);
}
struct Hits { Page *p; int n; };
static int hit(void *me, int c, int v) {
  Hits *h = (Hits *)me;
  if (h->n++ == 50) { h->p->put("<p class=r>There are more. Add a word to narrow it down.</p>"); return 0; }
  h->p->put("<h3>"); link(*h->p, "/c", c); name(*h->p, c); h->p->put(":"); h->p->put(v); h->p->put("</a></h3>");
  pw_chapter(c, v, v, PW_HTML, 0, Page::out, h->p);
  return 1;
}

/* Undoes the form's encoding, in place. */
static void decode(char *s) {
  char *o = s;
  for (; *s && *s != ' ' && *s != '&'; s++) {
    if (*s == '%' && isxdigit(s[1]) && isxdigit(s[2])) { char h[3] = { s[1], s[2], 0 }; *o++ = (char)strtol(h, 0, 16); s += 2; }
    else *o++ = *s == '+' ? ' ' : *s;
  }
  *o = 0;
}
static void search(Page &p, const char *q) {
  p.put("<nav><a href=/>Books</a></nav>");
  /* A place, if it starts with a book and has a number; otherwise words. */
  unsigned n = 0;
  if (q[0] >= '1' && q[0] <= '3') n++;
  while (q[n] && !isdigit(q[n])) n++;
  if (q[n] && pw_find_book(q, n) >= 0) { p.put("<p>"); pw_command(q, PW_HTML, 0, Page::out, &p); return; }
  Hits h = { &p, 0 };
  pw_find(q, hit, &h);
  if (!h.n) p.put("<p>No verse has those words.</p>");
}

/* ---- Requests ---- */

static void answer(NetworkClient &c) {
  char line[256];
  unsigned n = 0;
  uint32_t start = millis();
  bool first = true, blank = true;
  /* Keep the first line; read past the rest to the blank line that ends them. */
  line[0] = 0;
  while (c.connected() && millis() - start < 2000) {
    if (!c.available()) { delay(1); continue; }
    char ch = c.read();
    if (ch == '\r') continue;
    if (ch == '\n') { if (blank) break; first = false; blank = true; continue; }
    blank = false;
    if (first && n < sizeof line - 1) { line[n++] = ch; line[n] = 0; }
  }
  if (strncmp(line, "GET /", 5)) return;
  char *path = line + 5;
  int v = atoi(path + 1);
  bool number = isdigit(path[1]);
  if (path[0] != ' ' && !(path[0] == 'b' && number && v < 66) && !(path[0] == 'c' && number && v < PW_CHAPTERS) && strncmp(path, "f?q=", 4)) {
    /* A phone checking for the internet asks for some page of its own. Sending it here instead is
     * what makes the "sign in to network" window open, with the Bible in it. */
    c.print("HTTP/1.1 302 Found\r\nLocation: http://192.168.4.1/\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    return;
  }
  Page p(c);
  p.put(HEAD);
  if (path[0] == 'b') book(p, v);
  else if (path[0] == 'c') chapter(p, v);
  else if (path[0] == 'f') { decode(path + 4); search(p, path + 4); }
  else home(p);
}

/* ---- The cable ---- */

/* Newer boards have two serial ports, the chip's own USB and a separate USB chip, and which one the
 * plug goes to depends on the board. So use both. */
#if ARDUINO_USB_CDC_ON_BOOT
static Stream *const CABLES[] = { &Serial, &Serial0 };
#else
static Stream *const CABLES[] = { &Serial };
#endif

static void to_cable(void *cable, const char *s, unsigned n) { ((Stream *)cable)->write((const uint8_t *)s, n); }

static void cables() {
  static char lines[2][128];
  static unsigned sizes[2];
  for (unsigned i = 0; i < sizeof CABLES / sizeof *CABLES; i++) {
    Stream &s = *CABLES[i];
    char *line = lines[i];
    unsigned &n = sizes[i];
    while (s.available()) {
      char c = s.read();
      if (c == '\r' || c == '\n') {
        if (!n) continue;
        line[n] = 0; n = 0;
        s.println();
        pw_command(line, PW_COLOR, 80, to_cable, &s);
        s.print("\r\n> ");
      } else if (c == 8 || c == 127) {
        if (n) { n--; s.print("\b \b"); }
      } else if (n < sizeof lines[i] - 1 && c >= ' ') {
        line[n++] = c;
        s.write(c);
      }
    }
  }
}

void setup() {
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial0.begin(115200);
#endif
  for (Stream *s : CABLES) {
    s->print("\r\nPower in the Blood. Join the Wi-Fi network \"");
    s->print(NETWORK);
    s->print("\", or type a place such as john 3:16.\r\n> ");
  }
#ifndef PW_CABLE_ONLY
  WiFi.mode(WIFI_AP);
  WiFi.softAP(NETWORK);
  dns.start(53, "*", WiFi.softAPIP());
  server.begin();
#endif
}

void loop() {
#ifndef PW_CABLE_ONLY
  dns.processNextRequest();
  NetworkClient c = server.accept();
  if (c) { answer(c); c.stop(); }
#endif
  cables();
  delay(1);
}
