// padmap.c - see padmap.h.
#include "padmap.h"
#include "settings.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void CtPadFilterInit(CtPadFilter* f) { memset(f, 0, sizeof *f); f->since[0] = f->since[1] = -1.0; }

uint32_t CtPadFilterStep(CtPadFilter* f, uint32_t down, const int pair[2], uint32_t hold, double nowMs, int* open) {
  const uint32_t both = (1u << pair[0]) | (1u << pair[1]);
  *open = 0;
  f->swallow &= down;                                      // released: the game may have it again
  uint32_t seen = down & ~f->swallow;
  const int off = (seen & hold) != 0;
  if ((seen & both) == both && !off) {                     // the pair: the menu's, not the game's
    *open = 1;
    f->swallow |= both; seen &= ~both;
    f->since[0] = f->since[1] = -1.0; f->tap[0] = f->tap[1] = 0;
  } else for (int i = 0; i < 2; i++) {
    const uint32_t bit = 1u << pair[i];
    if ((seen & bit) && !(f->prev & bit) && !off) { f->since[i] = nowMs; f->tap[i] = 0; }
    if (f->since[i] >= 0) {
      if (!(down & bit)) { f->since[i] = -1.0; f->tap[i] = 2; }                 // a tap: shown late, not lost
      else if (off || nowMs - f->since[i] >= CT_PAD_HOLD_MS) f->since[i] = -1.0;
      else seen &= ~bit;
    }
    if (f->tap[i] > 0) { f->tap[i]--; seen |= bit; }
  }
  f->prev = down;
  return seen;
}

static SDL_GameController* g_gc;
static CtPadFilter g_filter;
static uint32_t g_latch, g_held, g_pressed;
static int g_trig[2];

void CtPadUse(SDL_GameController* pad) {
  if (pad == g_gc) return;
  g_gc = pad; CtPadFilterInit(&g_filter);
  g_latch = g_held = g_pressed = 0; g_trig[0] = g_trig[1] = 0;
}

SDL_GameController* CtPadController(void) { return g_gc; }

int CtPadCode(int b) {
  if (CtSettingsGet()->padLetters == CT_LETTERS_A_RIGHT)   // the pad reports its letters: A is the one on the right
    switch (b) {
      case SDL_CONTROLLER_BUTTON_A: return SDL_CONTROLLER_BUTTON_B;
      case SDL_CONTROLLER_BUTTON_B: return SDL_CONTROLLER_BUTTON_A;
      case SDL_CONTROLLER_BUTTON_X: return SDL_CONTROLLER_BUTTON_Y;
      case SDL_CONTROLLER_BUTTON_Y: return SDL_CONTROLLER_BUTTON_X;
      default: break;
    }
  return b;
}

int CtPadLettered(char c) {
  const int right = CtSettingsGet()->padLetters != CT_LETTERS_A_BOTTOM;
  switch (c) {
    case 'A': return right ? SDL_CONTROLLER_BUTTON_B : SDL_CONTROLLER_BUTTON_A;
    case 'B': return right ? SDL_CONTROLLER_BUTTON_A : SDL_CONTROLLER_BUTTON_B;
    case 'X': return right ? SDL_CONTROLLER_BUTTON_Y : SDL_CONTROLLER_BUTTON_X;
    default:  return right ? SDL_CONTROLLER_BUTTON_X : SDL_CONTROLLER_BUTTON_Y;
  }
}

// L2 / R2 as a level. The axis rests at 0, or at half its range on Android until it first moves (SDL maps the whole raw
// axis), so a press is past three quarters. Some Android pads send only the key: SDL's raw buttons 15 / 16.
static int trigger(int right) {
  int v = SDL_GameControllerGetAxis(g_gc, right ? SDL_CONTROLLER_AXIS_TRIGGERRIGHT : SDL_CONTROLLER_AXIS_TRIGGERLEFT);
  int on = v > (g_trig[right] ? 20000 : 24500);
#ifdef __ANDROID__
  if (SDL_JoystickGetButton(SDL_GameControllerGetJoystick(g_gc), right ? 16 : 15)) on = 1;
#endif
  return g_trig[right] = on;
}

uint32_t CtPadLiveOf(SDL_GameController* pad) {
  uint32_t m = 0;
  for (int b = 0; pad && b < SDL_CONTROLLER_BUTTON_MAX && b < CT_PAD_L2; b++)
    if (b != SDL_CONTROLLER_BUTTON_GUIDE && SDL_GameControllerGetButton(pad, (SDL_GameControllerButton)b)) m |= 1u << CtPadCode(b);
  return m;
}

uint32_t CtPadLive(void) {
  if (!g_gc) return 0;
  uint32_t m = CtPadLiveOf(g_gc);
  if (trigger(0)) m |= 1u << CT_PAD_L2;
  if (trigger(1)) m |= 1u << CT_PAD_R2;
  return m;
}

void CtPadEvent(const SDL_Event* e) {
  if (e->type == SDL_CONTROLLERBUTTONDOWN && e->cbutton.button < CT_PAD_L2 && e->cbutton.button != SDL_CONTROLLER_BUTTON_GUIDE)
    g_latch |= 1u << CtPadCode(e->cbutton.button);
}

void CtPadMenuPair(int pair[2]) {
  const int sticks = CtSettingsGet()->menuCombo == CT_MENU_STICKS;
  pair[0] = sticks ? SDL_CONTROLLER_BUTTON_LEFTSTICK : SDL_CONTROLLER_BUTTON_START;
  pair[1] = sticks ? SDL_CONTROLLER_BUTTON_RIGHTSTICK : SDL_CONTROLLER_BUTTON_BACK;
}

int CtPadFrame(double nowMs, int menuReady) {
  const uint32_t was = g_held;
  int open = 0;
  if (!g_gc) { g_held = g_pressed = 0; return 0; }
  const uint32_t down = CtPadLive() | g_latch;
  g_latch = 0;
  if (menuReady) {
    const CtSettings* s = CtSettingsGet();
    int pair[2]; uint32_t hold = 0;
    CtPadMenuPair(pair);
    if (s->pad[CT_BTN_L] >= 0) hold |= 1u << s->pad[CT_BTN_L];
    if (s->pad[CT_BTN_R] >= 0) hold |= 1u << s->pad[CT_BTN_R];
    g_held = CtPadFilterStep(&g_filter, down, pair, hold, nowMs, &open);
  } else { g_filter.swallow &= down; g_held = down & ~g_filter.swallow; g_filter.prev = down; }
  g_pressed = g_held & ~was;
  return open;
}
uint32_t CtPadHeld(void) { return g_held; }
uint32_t CtPadPressed(void) { return g_pressed; }

void CtPadSwallowHeld(void) {
  CtPadFilterInit(&g_filter);
  g_latch = g_held = g_pressed = 0;
  g_filter.swallow = g_filter.prev = CtPadLive();
}

const char* CtPadLabel(int code) {
  switch (code) {
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return "L1";
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return "R1";
    case CT_PAD_L2: return "L2";
    case CT_PAD_R2: return "R2";
    case SDL_CONTROLLER_BUTTON_LEFTSTICK: return "L3";
    case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return "R3";
    case SDL_CONTROLLER_BUTTON_BACK: return "Select";
    case SDL_CONTROLLER_BUTTON_START: return "Start";
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return "D-pad up";
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return "D-pad down";
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return "D-pad left";
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return "D-pad right";
    default: break;
  }
  static const char* const face[4] = { "A", "B", "X", "Y" };
  for (int i = 0; i < 4; i++) if (code == CtPadLettered(face[i][0])) return face[i];
  const char* n = code >= 0 && code < SDL_CONTROLLER_BUTTON_MAX ? SDL_GameControllerGetStringForButton((SDL_GameControllerButton)code) : NULL;
  return n ? n : "None";
}

const char* CtPadCodeName(int code) {
  if (code == CT_PAD_L2) return "lefttrigger";
  if (code == CT_PAD_R2) return "righttrigger";
  return code >= 0 && code < SDL_CONTROLLER_BUTTON_MAX ? SDL_GameControllerGetStringForButton((SDL_GameControllerButton)code) : NULL;
}
int CtPadCodeFromName(const char* n) {
  if (!strcmp(n, "lefttrigger")) return CT_PAD_L2;
  if (!strcmp(n, "righttrigger")) return CT_PAD_R2;
  return *n ? (int)SDL_GameControllerGetButtonFromString(n) : -1;
}

// ---- CT_VPAD ----
static int g_step = -1;                                    // the pass, counted from the first event loop
static SDL_Joystick* g_vjoy;
void CtPadScriptStep(void) {
#if SDL_VERSION_ATLEAST(2, 0, 14)
  static const char* script = (const char*)1;
  if (script == (const char*)1) script = getenv("CT_VPAD");
  if (!script) return;
  if (++g_step == 0) {
    int ix = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, SDL_CONTROLLER_AXIS_MAX, SDL_CONTROLLER_BUTTON_MAX, 0);
    g_vjoy = ix >= 0 ? SDL_JoystickOpen(ix) : NULL;
    if (!g_vjoy) printf("vpad: none (%s)\n", SDL_GetError());
  }
  if (!g_vjoy) return;
  uint32_t on = 0;
  for (const char* p = script; (p = strstr(p, "tap=")) != NULL; p += 4) {   // tap=<x>x<y>@pass: a finger, as SDL gives it to the menu
    int x, y, at;
    if (sscanf(p + 4, "%dx%d@%d", &x, &y, &at) == 3 && (g_step == at || g_step == at + 2)) {
      SDL_Event e; memset(&e, 0, sizeof e);
      e.type = g_step == at ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
      e.button.which = SDL_TOUCH_MOUSEID; e.button.button = SDL_BUTTON_LEFT; e.button.x = x; e.button.y = y;
      SDL_PushEvent(&e);
    }
  }
  for (const char* p = script; (p = strstr(p, "key=")) != NULL; p += 4) {   // key=<SDL's name>@pass
    char name[32]; int at;
    if (sscanf(p + 4, "%31[^@]@%d", name, &at) == 2 && (g_step == at || g_step == at + 2)) {
      SDL_Event e; memset(&e, 0, sizeof e);
      e.type = g_step == at ? SDL_KEYDOWN : SDL_KEYUP;
      e.key.keysym.scancode = SDL_GetScancodeFromName(name); e.key.keysym.sym = SDL_GetKeyFromScancode(e.key.keysym.scancode);
      SDL_PushEvent(&e);
    }
  }
  for (const char* p = script; *p; ) {                     // name@pass[:passes], the device's own button names
    char name[32]; int at = 0, len = 1;
    if (sscanf(p, "%31[^@]@%d:%d", name, &at, &len) >= 2 && g_step >= at && g_step < at + len) {
      int c = CtPadCodeFromName(name);
      if (c >= 0) on |= 1u << c;
    }
    p = strchr(p, ','); if (!p) break;
    p++;
  }
  for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX; b++) SDL_JoystickSetVirtualButton(g_vjoy, b, (Uint8)((on >> b) & 1));
  SDL_JoystickSetVirtualAxis(g_vjoy, SDL_CONTROLLER_AXIS_TRIGGERLEFT, on & (1u << CT_PAD_L2) ? 32767 : -32768);
  SDL_JoystickSetVirtualAxis(g_vjoy, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, on & (1u << CT_PAD_R2) ? 32767 : -32768);
#endif
}
int CtPadScriptShot(char* name, int cap) {                 // ...and shot=<file>@pass
  const char* p = getenv("CT_VPAD");
  if (g_step < 0) return 0;
  while (p && (p = strstr(p, "shot=")) != NULL) {
    char f[256]; int at = 0;
    if (sscanf(p + 5, "%255[^@]@%d", f, &at) == 2 && at == g_step) { snprintf(name, (size_t)cap, "%s", f); return 1; }
    p += 5;
  }
  return 0;
}
