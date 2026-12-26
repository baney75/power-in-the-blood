/* The Wi-Fi side: gives each phone an address, answers every name with ours, and serves the pages. */
#include "air.h"
#include "book.h"
#include "lwip/tcp.h"
#include "lwip/udp.h"
#include "lwip/sys.h"
#include <string.h>

static const u8_t US[4] = { 192, 168, 4, 1 };
#define ADDRESS "192.168.4.1"

/* ---- Handing out addresses (DHCP) ---- */

#define HOMES 40
static u8_t homes[HOMES][6]; /* who has 192.168.4.(2 + i) */
static unsigned next_home;

static int home_for(const u8_t *mac) {
  static const u8_t nobody[6];
  int i;
  for (i = 0; i < HOMES; i++) if (!memcmp(homes[i], mac, 6)) return i;
  for (i = 0; i < HOMES; i++) if (!memcmp(homes[i], nobody, 6)) { memcpy(homes[i], mac, 6); return i; }
  /* Full: the one given out longest ago has probably walked off. */
  i = (int)(next_home++ % HOMES);
  memcpy(homes[i], mac, 6);
  return i;
}

static u8_t *option(u8_t *o, int code, int n, const void *v) {
  *o++ = (u8_t)code; *o++ = (u8_t)n;
  memcpy(o, v, (size_t)n);
  return o + n;
}

static void dhcp(void *me, struct udp_pcb *pcb, struct pbuf *p, const ip_addr_t *from, u16_t port) {
  static u8_t m[548];
  static const u8_t cookie[4] = { 99, 130, 83, 99 }, mask[4] = { 255, 255, 255, 0 }, lease[4] = { 0, 0, 14, 16 };
  u8_t kind = 0, *o, wants[4] = { 0 };
  u16_t n = pbuf_copy_partial(p, m, sizeof m, 0), i;
  ip_addr_t all;
  struct pbuf *q;
  (void)me; (void)from; (void)port;
  pbuf_free(p);
  if (n < 244 || m[0] != 1 || memcmp(m + 236, cookie, 4)) return;
  for (i = 240; i + 1 < n && m[i] != 255; i = (u16_t)(i + (m[i] ? m[i + 1] + 2 : 1))) {
    if (m[i] == 53) kind = m[i + 2];
    if (m[i] == 50 && i + 6 <= n) memcpy(wants, m + i + 2, 4);
    if (m[i] == 54 && i + 6 <= n && memcmp(m + i + 2, US, 4)) return; /* talking to someone else */
  }
  if (kind != 1 && kind != 3) return;
  m[0] = 2;
  memset(m + 44, 0, 192);
  memcpy(m + 16, US, 4);
  m[19] = (u8_t)(2 + home_for(m + 28));
  memcpy(m + 20, US, 4);
  o = m + 240;
  if (kind == 3) {
    /* It may ask to keep an address from before we were last unplugged. Say no if it isn't this one. */
    if (!wants[0]) memcpy(wants, m + 12, 4);
    kind = wants[0] && memcmp(wants, m + 16, 4) ? 6 : 5;
    if (kind == 6) memset(m + 16, 0, 4);
  } else kind = 2;
  o = option(o, 53, 1, &kind);
  o = option(o, 54, 4, US);
  if (kind != 6) {
    o = option(o, 51, 4, lease);
    o = option(o, 1, 4, mask);
    o = option(o, 3, 4, US);
    o = option(o, 6, 4, US);
    o = option(o, 114, 7 + (int)sizeof ADDRESS, "http://" ADDRESS "/"); /* where the pages are, for new phones */
  }
  *o++ = 255;
  while (o < m + 300) *o++ = 0;
  n = (u16_t)(o - m);
  q = pbuf_alloc(PBUF_TRANSPORT, n, PBUF_RAM);
  if (!q) return;
  pbuf_take(q, m, n);
  IP_ADDR4(&all, 255, 255, 255, 255);
  udp_sendto(pcb, q, &all, 68);
  pbuf_free(q);
}

/* ---- Every name is ours (DNS) ---- */

static void dns(void *me, struct udp_pcb *pcb, struct pbuf *p, const ip_addr_t *from, u16_t port) {
  u8_t m[300];
  static const u8_t answer[12] = { 0xC0, 12, 0, 1, 0, 1, 0, 0, 0, 60, 0, 4 };
  u16_t n = pbuf_copy_partial(p, m, sizeof m - 16, 0), i = 12;
  struct pbuf *q;
  int is_a;
  (void)me;
  pbuf_free(p);
  if (n < 17 || m[2] & 0x80 || m[4] || m[5] != 1) return;
  while (i < n && m[i]) i = (u16_t)(i + m[i] + 1);
  i = (u16_t)(i + 5);
  if (i > n) return;
  is_a = m[i - 4] == 0 && m[i - 3] == 1;
  m[2] = (u8_t)(0x84 | (m[2] & 1)); m[3] = 0;
  memset(m + 6, 0, 6);
  if (is_a) { m[7] = 1; memcpy(m + i, answer, 12); memcpy(m + i + 12, US, 4); i = (u16_t)(i + 16); }
  q = pbuf_alloc(PBUF_TRANSPORT, i, PBUF_RAM);
  if (!q) return;
  pbuf_take(q, m, i);
  udp_sendto(pcb, q, from, port);
  pbuf_free(q);
}

/* ---- Pages ---- */

/* Everyone being answered. Each gets a part at a time, so a long download doesn't hold up the rest. */
typedef struct {
  struct tcp_pcb *pcb; /* 0 when this place is free, or its guest has gone */
  enum { FREE, ASKING, HEARING } now;
  int first, blank;
  unsigned n;
  u32_t since;
  char line[160];
  pw_visit visit;
} guest;
static guest guests[8];

static void forget(guest *g) { g->pcb = 0; g->now = FREE; }
static void leave(guest *g) {
  struct tcp_pcb *pcb = g->pcb;
  if (pcb) {
    tcp_arg(pcb, 0); tcp_recv(pcb, 0); tcp_err(pcb, 0);
    if (tcp_close(pcb) != ERR_OK) tcp_abort(pcb);
  }
  forget(g);
}

static void failed(void *me, err_t e) { (void)e; if (me) ((guest *)me)->pcb = 0; }

static err_t heard(void *me, struct tcp_pcb *pcb, struct pbuf *p, err_t e) {
  guest *g = me;
  struct pbuf *q;
  (void)e;
  if (!p) { if (g->now == ASKING) leave(g); return ERR_OK; } /* no more questions; an answer can go on */
  tcp_recved(pcb, p->tot_len);
  /* Keep the first line; read past the rest to the blank line that ends them. */
  for (q = p; q && g->now == ASKING; q = q->next) {
    const char *s = q->payload;
    u16_t i;
    for (i = 0; i < q->len; i++) {
      if (s[i] == '\r') continue;
      if (s[i] != '\n') { g->blank = 0; if (g->first && g->n < sizeof g->line - 1) g->line[g->n++] = s[i]; continue; }
      if (g->blank && !g->first) { g->line[g->n] = 0; pw_ask(&g->visit, g->line, ADDRESS); g->now = HEARING; g->since = sys_now(); break; }
      g->first = 0; g->blank = 1;
    }
  }
  pbuf_free(p);
  return ERR_OK;
}

static err_t knock(void *me, struct tcp_pcb *pcb, err_t e) {
  unsigned i;
  (void)me;
  if (e != ERR_OK || !pcb) return ERR_VAL;
  for (i = 0; i < sizeof guests / sizeof *guests; i++) {
    guest *g = guests + i;
    if (g->now != FREE) continue;
    g->pcb = pcb; g->now = ASKING; g->first = g->blank = 1; g->n = 0; g->since = sys_now();
    tcp_arg(pcb, g); tcp_recv(pcb, heard); tcp_err(pcb, failed);
    tcp_nagle_disable(pcb);
    return ERR_OK;
  }
  tcp_abort(pcb);
  return ERR_ABRT;
}

/* Waits for room when a part is longer than the network can hold. */
static void send(void *me, const char *s, unsigned n) {
  guest *g = me;
  while (n && g->pcb) {
    unsigned room = tcp_sndbuf(g->pcb), k = n < room ? n : room;
    if (k > TCP_MSS) k = TCP_MSS;
    if (k && tcp_sndqueuelen(g->pcb) < TCP_SND_QUEUELEN - 2 && tcp_write(g->pcb, s, (u16_t)k, TCP_WRITE_FLAG_COPY) == ERR_OK) {
      s += k; n -= k;
      g->since = sys_now();
      continue;
    }
    tcp_output(g->pcb);
    breathe();
    if (g->pcb && sys_now() - g->since > 8000) { tcp_abort(g->pcb); g->pcb = 0; }
  }
}

/* A page is made a few letters at a time. This gathers them into packets. */
static guest *hearing;
static char packet[TCP_MSS];
static unsigned packed;
static void flush(void) { if (packed) send(hearing, packet, packed); packed = 0; }
static void out(void *me, const char *s, unsigned n) {
  (void)me;
  if (!hearing->pcb) return;
  while (n) {
    unsigned k = sizeof packet - packed;
    if (k > n) k = n;
    memcpy(packet + packed, s, k);
    packed += k; s += k; n -= k;
    if (packed == sizeof packet) flush();
  }
}

void air_serve(void) {
  unsigned i;
  for (i = 0; i < sizeof guests / sizeof *guests; i++) {
    guest *g = guests + i;
    int more;
    if (g->now == FREE) continue;
    if (!g->pcb) { forget(g); continue; }
    if (g->now == ASKING) {
      /* Browsers open connections they may never use. */
      if (sys_now() - g->since > 5000) leave(g);
      continue;
    }
    /* Not until the last part has mostly gone, so one slow phone doesn't hold up the others. */
    if (tcp_sndbuf(g->pcb) < TCP_SND_BUF / 2) {
      if (sys_now() - g->since > 8000) { tcp_abort(g->pcb); forget(g); }
      continue;
    }
    hearing = g;
    packed = 0;
    more = pw_answer(&g->visit, out, 0);
    flush();
    g->since = sys_now();
    if (!g->pcb) { forget(g); continue; }
    tcp_output(g->pcb);
    if (!more) leave(g);
  }
}

void air_start(void) {
  struct udp_pcb *u = udp_new();
  struct tcp_pcb *t = tcp_new();
  udp_bind(u, IP_ANY_TYPE, 67);
  ip_set_option(u, SOF_BROADCAST);
  udp_recv(u, dhcp, 0);
  u = udp_new();
  udp_bind(u, IP_ANY_TYPE, 53);
  udp_recv(u, dns, 0);
  tcp_bind(t, IP_ANY_TYPE, 80);
  t = tcp_listen_with_backlog(t, 8);
  tcp_accept(t, knock);
}
