/* The network half of `pib serve`: many browsers at once, one thread. Included by host.c. */
#ifdef _WIN32
#define GONE(n) ((n) < 0 && WSAGetLastError() != WSAEWOULDBLOCK)
#define shut closesocket
typedef int socklen;
#else
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/select.h>
#include <sys/socket.h>
typedef int SOCKET;
typedef socklen_t socklen;
#define INVALID_SOCKET (-1)
#define GONE(n) ((n) < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
#define shut close
#endif
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

#define GUESTS 60 /* Windows waits on 64 at most */
typedef struct {
  SOCKET s;
  int state; /* 0 nobody, 1 asking, 2 its question is with the program, 3 being answered */
  char asked[8192];
  unsigned n;
  const char *said;
  char *own; /* the answer, unless it's one of the kept files */
  size_t size, sent;
  time_t last;
} guest;
static guest guests[GUESTS];
static struct { char *b; size_t n; } files[2];
static SOCKET door = INVALID_SOCKET;
static unsigned door_port;
static guest *current;

static void leave(guest *g) {
  shut(g->s);
  free(g->own);
  g->own = NULL;
  g->state = 0;
}
static void dont_wait(SOCKET s) {
#ifdef _WIN32
  u_long on = 1;
  ioctlsocket(s, FIONBIO, &on);
#else
  fcntl(s, F_SETFL, fcntl(s, F_GETFL) | O_NONBLOCK);
  fcntl(s, F_SETFD, FD_CLOEXEC);
#ifdef SO_NOSIGPIPE
  { int on = 1; setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on); }
#endif
#endif
}
static struct sockaddr_in at(unsigned long ip, unsigned port) {
  struct sockaddr_in a;
  memset(&a, 0, sizeof a);
  a.sin_family = AF_INET;
  a.sin_port = htons((unsigned short)port);
  a.sin_addr.s_addr = htonl((u32)ip);
  return a;
}
/* The address on our side of a socket, without the usual port 80. */
static int our_side(SOCKET s, char *to, size_t cap) {
  struct sockaddr_in a;
  socklen n = sizeof a;
  unsigned long ip;
  if (getsockname(s, (struct sockaddr *)&a, &n)) return 0;
  ip = ntohl(a.sin_addr.s_addr);
  n = snprintf(to, cap, "%lu.%lu.%lu.%lu", ip >> 24, ip >> 16 & 255, ip >> 8 & 255, ip & 255);
  if (door_port != 80) n += snprintf(to + n, cap - (size_t)n, ":%u", door_port);
  return (int)n;
}

u32 w2c_env_pw_listen(struct w2c_env *e, u32 port, u32 p, u32 cap) {
  /* Asking which of our addresses faces the network sends nothing. The later guesses are for a
   * network with no way out, such as this computer's own hotspot. */
  static const unsigned long out[] = { 0x08080808, 0x0A2A0001, 0xC0A80001, 0xC0A80101, 0xC0A82B01, 0xC0A88901 };
  struct sockaddr_in a = at(0, port);
  char name[40];
  int n = 0;
  unsigned i;
#ifdef _WIN32
  WSADATA w;
  if (WSAStartup(MAKEWORD(2, 2), &w)) return 0;
#else
  signal(SIGPIPE, SIG_IGN);
#endif
  door = socket(AF_INET, SOCK_STREAM, 0);
  if (door == INVALID_SOCKET) return 0;
#ifdef _WIN32
  { int on = 1; setsockopt(door, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (char *)&on, sizeof on); }
#else
  { int on = 1; setsockopt(door, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on); }
#endif
  if (bind(door, (struct sockaddr *)&a, sizeof a) || listen(door, 64)) { shut(door); return 0; }
  dont_wait(door);
  door_port = port;
  for (i = 0; i < sizeof out / sizeof *out && !n; i++) {
    SOCKET u = socket(AF_INET, SOCK_DGRAM, 0);
    a = at(out[i], 53);
    if (u == INVALID_SOCKET) break;
    if (!connect(u, (struct sockaddr *)&a, sizeof a)) n = our_side(u, name, sizeof name);
    shut(u);
  }
  if (!n) n = our_side(door, name, sizeof name);
  return put(e, p, cap, name, (size_t)n);
}

/* Lets someone in, making room if it has to. */
static void welcome(time_t now) {
  SOCKET s;
  while ((s = accept(door, NULL, NULL)) != INVALID_SOCKET) {
    guest *g = guests;
    int i;
    for (i = 0; i < GUESTS; i++) {
      if (!guests[i].state) { g = &guests[i]; break; }
      if (guests[i].last < g->last) g = &guests[i];
    }
    if (g->state) leave(g);
#ifndef _WIN32
    if (s >= FD_SETSIZE) { shut(s); continue; }
#endif
    dont_wait(s);
    g->s = s;
    g->state = 1;
    g->n = 0;
    g->last = now;
  }
}
static void send_more(guest *g, time_t now) {
  while (g->sent < g->size) {
    size_t left = g->size - g->sent;
    long n = (long)send(g->s, g->said + g->sent, left < 65536 ? (int)left : 65536, MSG_NOSIGNAL);
    if (GONE(n)) { leave(g); return; }
    if (n <= 0) return;
    g->sent += (size_t)n;
    g->last = now;
  }
  leave(g);
}
/* Reads what a browser sends. Returns 1 once it has asked its whole question. */
static int hear(guest *g, time_t now) {
  long n = (long)recv(g->s, g->asked + g->n, (int)(sizeof g->asked - 1 - g->n), 0);
  if (!n || GONE(n)) { leave(g); return 0; }
  if (n < 0) return 0;
  g->n += (unsigned)n;
  g->asked[g->n] = 0;
  g->last = now;
  if (strstr(g->asked, "\r\n\r\n")) return 1;
  if (g->n == sizeof g->asked - 1) leave(g);
  return 0;
}

u32 w2c_env_pw_asked(struct w2c_env *e, u32 p, u32 cap) {
  static int turn;
  for (;;) {
    fd_set in, to;
    struct timeval five = { 5, 0 };
    SOCKET most = door;
    time_t now;
    int i;
    FD_ZERO(&in);
    FD_ZERO(&to);
    FD_SET(door, &in);
    for (i = 0; i < GUESTS; i++) {
      guest *g = &guests[i];
      if (!g->state) continue;
      if (g->state == 1) FD_SET(g->s, &in); else FD_SET(g->s, &to);
      if (g->s > most) most = g->s;
    }
    if (select((int)most + 1, &in, &to, NULL, &five) < 0) { FD_ZERO(&in); FD_ZERO(&to); }
    now = time(NULL);
    for (i = 0; i < GUESTS; i++) {
      guest *g = &guests[i];
      if (g->state == 3 && FD_ISSET(g->s, &to)) send_more(g, now);
      if (g->state && now - g->last > 30) leave(g);
    }
    /* Start after the last one answered, so that everyone gets a turn. */
    for (i = 0; i < GUESTS; i++) {
      guest *g = &guests[(turn + 1 + i) % GUESTS];
      char q[1100];
      int n;
      if (g->state != 1 || !FD_ISSET(g->s, &in) || !hear(g, now)) continue;
      turn = (int)(g - guests);
      current = g;
      g->state = 2;
      *strchr(g->asked, '\r') = 0;
      n = our_side(g->s, q, 40);
      n += snprintf(q + n, sizeof q - (size_t)n, " %.1000s", g->asked);
      return put(e, p, cap, q, (size_t)n);
    }
    if (FD_ISSET(door, &in)) welcome(now);
  }
}

void w2c_env_pw_answer(struct w2c_env *e, u32 p, u32 n, u32 file) {
  guest *g = current;
  char *b = NULL;
  if (n) {
    b = malloc(n);
    if (!b) { leave(g); return; }
    take(e, b, p, n);
  }
  if (file && file <= 2) {
    if (b) { free(files[file - 1].b); files[file - 1].b = b; files[file - 1].n = n; }
    g->said = files[file - 1].b;
    g->size = files[file - 1].n;
  } else {
    g->own = b;
    g->said = b;
    g->size = n;
  }
  g->sent = 0;
  g->state = 3;
  send_more(g, time(NULL));
}
