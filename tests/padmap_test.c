// padmap_test.c - the two-button menu filter (src/padmap.h, CtPadFilterStep): what the game sees of Start and Select.
//   Built and run by tools/padmap_check.py; no SDL window, no game data.
#include "../src/padmap.h"
#include <stdio.h>
#define ST (1u << SDL_CONTROLLER_BUTTON_START)
#define SE (1u << SDL_CONTROLLER_BUTTON_BACK)
#define LL (1u << SDL_CONTROLLER_BUTTON_LEFTSHOULDER)
#define RR (1u << SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)
#define AA (1u << SDL_CONTROLLER_BUTTON_A)
static int bad;
// runs `in` at 60 a second; *seen = every button the game saw, *opens = how many times the menu opened
static void run(const uint32_t* in, int n, uint32_t* seen, int* opens, int* frames) {
  static const int pair[2] = { SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_BACK };
  CtPadFilter f; CtPadFilterInit(&f);
  *seen = 0; *opens = 0; *frames = 0;
  for (int i = 0; i < n; i++) {
    int o; const uint32_t s = CtPadFilterStep(&f, in[i], pair, LL | RR, i * 1000.0 / 60, &o);
    *seen |= s; *opens += o; if (s & (ST | SE)) ++*frames;
  }
}
static void want(const char* what, const uint32_t* in, int n, uint32_t seen, int opens, int minFrames) {
  uint32_t s; int o, fr;
  run(in, n, &s, &o, &fr);
  const int ok = s == seen && o == opens && fr >= minFrames;
  if (!ok) bad++;
  printf("padmap: %-44s %s (saw %x, opened %d, shown %d frames)\n", what, ok ? "ok" : "FAIL", s, o, fr);
}
int main(void) {
  const uint32_t both[] = { ST | SE, ST | SE, ST | SE, SE, 0, 0, 0 };
  const uint32_t apart[] = { ST, ST, ST | SE, ST | SE, SE, SE, SE, SE, SE, SE, SE, 0, 0 };
  const uint32_t tap[] = { ST, 0, 0, 0, 0 };
  const uint32_t held[] = { SE, SE, SE, SE, SE, SE, SE, SE, SE, SE, SE, SE, SE, SE, SE, SE, SE, SE, 0, 0, 0 };
  const uint32_t reset[] = { LL, LL | RR, LL | RR | ST, LL | RR | ST | SE, LL | RR | ST | SE, 0, 0, 0 };
  const uint32_t other[] = { AA, AA | ST, AA | ST | SE, AA, 0, 0 };
  const uint32_t twice[] = { ST | SE, ST | SE, 0, 0, ST | SE, ST | SE, 0, 0 };
  const uint32_t late[] = { ST, ST, ST, ST, ST, ST, ST, ST, ST, ST, ST, ST, ST, ST, ST, ST | SE, ST | SE, 0, 0, 0 };
  const uint32_t slow[] = { SE, SE, SE, SE, SE, SE, SE, SE, SE, ST | SE, ST | SE, 0, 0, 0 };
  #define W(w, a, s, o, f) want(w, a, (int)(sizeof a / sizeof *a), s, o, f)
  W("both at once: the menu, not the game", both, 0, 1, 0);
  W("33 ms apart, one released late", apart, 0, 1, 0);
  W("a one-frame tap of Start reaches the game", tap, ST, 0, 1);
  W("Select held reaches the game", held, SE, 0, 5);
  W("L+R+Start+Select stays the game's reset", reset, LL | RR | ST | SE, 0, 2);
  W("another button held does not matter", other, AA, 1, 0);
  W("pressed twice: opens twice", twice, 0, 2, 0);
  W("Start 150 ms after Select: the menu alone", slow, 0, 1, 0);
  W("Select joins a long Start: opens", late, ST, 1, 1);
  printf(bad ? "padmap: %d FAILED\n" : "padmap: all ok\n", bad);
  return bad != 0;
}
