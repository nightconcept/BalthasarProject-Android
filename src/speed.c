// speed.c - see speed.h.
#include "speed.h"
#include <math.h>
#include <string.h>

static const int kSpeeds[] = { 100, 150, 200, 300, 400 };
#define SPEEDS ((int)(sizeof kSpeeds / sizeof kSpeeds[0]))

static int speedIndex(int pct) {
  int i = 0;
  while (i + 1 < SPEEDS && kSpeeds[i + 1] <= pct) i++;
  return i;
}
int CtSpeedClamp(int pct) { return kSpeeds[speedIndex(pct)]; }
int CtSpeedStep(int pct, int dir) {
  int i = speedIndex(pct) + (dir > 0 ? 1 : dir < 0 ? -1 : 0);
  return kSpeeds[i < 0 ? 0 : i >= SPEEDS ? SPEEDS - 1 : i];
}

// WSOLA: the output is made of 30 ms pieces of the input, `rate` times as far apart there as here. Each starts, within
// 15 ms, where the input is most like what followed the piece before, and fades in over 8 ms. (At 48 kHz.)
#define HOP     1440
#define OVERLAP 384
#define SEEK    720
#define NEED    (SEEK + HOP + OVERLAP)     // the input a piece may read, from its earliest start
#define HELD    48000                      // the backlog's size
static int16_t g_in[HELD * 2]; static int g_n;       // the input not consumed yet
static double  g_pos;                                // where the next piece begins in it
static int16_t g_tail[OVERLAP * 2]; static int g_on; // what followed the last piece
static double  g_rate, g_lastMs;                     // input samples made per real one, as measured

static void drop(int k) {
  if (k > g_n) k = g_n;
  if (k <= 0) return;
  memmove(g_in, g_in + k * 2, (size_t)(g_n - k) * 4);
  g_n -= k; g_pos -= k; if (g_pos < 0) g_pos = 0;
}

static double likeness(const int16_t* p, int step) {   // the normalised correlation with the tail
  double c = 0, e = 1;
  for (int i = 0; i < OVERLAP; i += step) {
    const double a = (double)g_tail[i * 2] + g_tail[i * 2 + 1], b = (double)p[i * 2] + p[i * 2 + 1];
    c += a * b; e += b * b;
  }
  return c / sqrt(e);
}
static int bestStart(int from) {
  int best = 0; double top = -1e300;
  for (int d = 0; d <= SEEK; d += 4) { double v = likeness(g_in + (from + d) * 2, 4); if (v > top) { top = v; best = d; } }
  int lo = best > 3 ? best - 3 : 0, hi = best + 3 < SEEK ? best + 3 : SEEK;
  top = -1e300;
  for (int d = lo; d <= hi; d++) { double v = likeness(g_in + (from + d) * 2, 1); if (v > top) { top = v; best = d; } }
  return from + best;
}
static int16_t mix(int a, int b, int i, int n) { return (int16_t)(a + (b - a) * i / n); }

int CtSpeedSound(const int16_t* in, int n, int pct, double nowMs, int want, int16_t* out, int room) {
  const double asked = pct / 100.0;
  if (!g_on) {                                       // the first block: it goes on from the 1x sound as it is
    g_on = 1; g_n = 0; g_pos = 0; g_rate = asked; g_lastMs = nowMs;
    memset(g_tail, 0, sizeof g_tail);
    if (n >= OVERLAP) memcpy(g_tail, in, sizeof g_tail);
  } else {                                           // the speed held, over about a quarter of a second
    double dt = nowMs - g_lastMs; g_lastMs = nowMs;
    if (dt > 0 && dt < 250) {
      double k = dt / 250.0;
      g_rate += (n / (dt * 48.0) - g_rate) * k;
    }
    if (g_rate > asked) g_rate = asked;
    if (g_rate < 0.5) g_rate = 0.5;
  }
  if (g_n + n > HELD) drop(g_n + n - HELD);
  memcpy(g_in + g_n * 2, in, (size_t)n * 4); g_n += n;
  int made = 0;
  while (want > 0 && made + HOP <= room && (int)g_pos + NEED <= g_n) {
    const int s = bestStart((int)g_pos);
    const int16_t* p = g_in + s * 2;
    int16_t* o = out + made * 2;
    for (int i = 0; i < OVERLAP * 2; i++) o[i] = mix(g_tail[i], p[i], i / 2, OVERLAP);
    memcpy(o + OVERLAP * 2, p + OVERLAP * 2, (size_t)(HOP - OVERLAP) * 4);
    memcpy(g_tail, p + HOP * 2, sizeof g_tail);
    // the backlog kept near a piece and two frames, by up to a quarter faster or slower
    double over = ((g_n - g_pos) - (NEED + 2 * n)) / (HOP * 8.0);
    if (over > 0.25) over = 0.25; if (over < -0.25) over = -0.25;
    g_pos += HOP * g_rate * (1.0 + over);
    made += HOP; want -= HOP;
    if (g_pos > g_n) g_pos = g_n;
  }
  drop((int)g_pos);
  return made;
}

void CtSpeedSoundEnd(int16_t* block, int n) {
  if (!g_on) return;
  g_on = 0; g_n = 0; g_pos = 0;
  if (n < OVERLAP) return;
  for (int i = 0; i < OVERLAP * 2; i++) block[i] = mix(g_tail[i], block[i], i / 2, OVERLAP);
}
