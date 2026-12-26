// menu_ui.cpp - see menu_ui.h. Every length below is in the design's units: a 1920 x 1080 screen, scaled to the window
// (View). A small or squarish window gets the compact form: one column, one tab's name, the help in a strip.
#include "menu_ui.h"
#include "menu_fonts.h"
#include "artmap.h"
#include "artpack.h"
#include "overlay.h"
#include "padmap.h"
#include "savestate.h"
#include "settings.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef __ANDROID__
#include <sys/system_properties.h>
#endif

// ---- colours: the title screen's bronze and crimson ----
#ifndef CT_VERSION                                          // the release's name (tools/release/package.py --version)
#  define CT_VERSION "dev"
#endif
#define HEX(h) IM_COL32(((h) >> 16) & 255, ((h) >> 8) & 255, (h) & 255, 255)
static const ImU32 INK = HEX(0xf7eedd), SOFT = HEX(0xe2d3b6), DIM = HEX(0xb7a588), WHITE = HEX(0xffffff);
static const ImU32 GOLD = HEX(0xe0a636), GOLDHI = HEX(0xf3c964), GOLDINK = HEX(0x221803), EDGE = HEX(0x7c5b2f);
static const ImU32 CELL = HEX(0x150b09), NAME1 = HEX(0x442d1e), NAME2 = HEX(0x362218), SEL1 = HEX(0xa3154f), SEL2 = HEX(0x6d0d38);
static const ImU32 DARK = HEX(0x170c0a), FRAME = HEX(0xc59d56), FRAME2 = HEX(0x5b4025), OFFBG = HEX(0x271812), LINE = HEX(0x9c773b);
static const ImU32 BOX1 = HEX(0x271812), BOX2 = HEX(0x190e0b), SEGON = HEX(0x573c24), GATE = HEX(0x1f6a90), GATEHI = HEX(0x8fd6ef);
static ImU32 fade(ImU32 c, float a) { return (c & 0x00FFFFFFu) | ((ImU32)((float)(c >> 24) * a + 0.5f) << 24); }

// ---- the view ----
static struct View { float u, W, H; bool compact; } V;
static void viewSet(float dw, float dh) {
  V.compact = dh < 650.0f || dw / dh < 1.5f;
  V.u = V.compact ? fminf(dh / 720.0f, dw / 800.0f) : fminf(dh / 1080.0f, dw / 1920.0f);
  if (V.u < 0.2f) V.u = 0.2f;
  V.W = dw / V.u; V.H = dh / V.u;
}
static ImDrawList* D;
// The handheld the menu is shown on: its drawing, its words, no window settings. Android asks the device for its model
// (one it does not know gets the Odin's). CT_MENU_DEVICE=odin|rp5 (a check) shows it on a computer.
enum { DEV_NONE, DEV_ODIN, DEV_RP5 };
static int handheld(void) {
  static int dev = -1;
  if (dev < 0) {
#ifdef __ANDROID__
    char m[PROP_VALUE_MAX] = "";
    __system_property_get("ro.product.model", m);
    dev = strstr(m, "Retroid Pocket 5") ? DEV_RP5 : DEV_ODIN;
#else
    const char* e = getenv("CT_MENU_DEVICE");
    dev = !e ? DEV_NONE : !strcmp(e, "odin") ? DEV_ODIN : !strcmp(e, "rp5") ? DEV_RP5 : DEV_NONE;
#endif
  }
  return dev;
}
static bool handheldForm(void) { return handheld() != DEV_NONE; }
static bool screen60(void) {                               // the frames between need a faster screen (field.c hostInterp)
#ifdef __ANDROID__
  SDL_DisplayMode m;
  return SDL_GetCurrentDisplayMode(0, &m) == 0 && m.refresh_rate > 0 && m.refresh_rate <= 61;
#else
  return handheld() == DEV_RP5;
#endif
}
static ImVec2 P(float x, float y) { return ImVec2(x * V.u, y * V.u); }
static void rect(float x, float y, float w, float h, ImU32 c, float r = 0) { D->AddRectFilled(P(x, y), P(x + w, y + h), c, r * V.u); }
static void edge(float x, float y, float w, float h, ImU32 c, float t, float r = 0) {   // inside the box
  D->AddRect(P(x + t / 2, y + t / 2), P(x + w - t / 2, y + h - t / 2), c, r * V.u, 0, fmaxf(1.0f, t * V.u)); }
static void grad(float x, float y, float w, float h, ImU32 a, ImU32 b) { D->AddRectFilledMultiColor(P(x, y), P(x + w, y + h), a, a, b, b); }
static void gradX(float x, float y, float w, float h, ImU32 a, ImU32 b) { D->AddRectFilledMultiColor(P(x, y), P(x + w, y + h), a, b, b, a); }
static void line(float x0, float y0, float x1, float y1, ImU32 c, float t) { D->AddLine(P(x0, y0), P(x1, y1), c, fmaxf(1.0f, t * V.u)); }
static void disc(float x, float y, float r, ImU32 c) { D->AddCircleFilled(P(x, y), r * V.u, c); }
static void ring(float x, float y, float r, ImU32 c, float t) { D->AddCircle(P(x, y), r * V.u, c, 0, fmaxf(1.0f, t * V.u)); }
static void tri(float x, float y, float r, int dir, ImU32 c) {   // 0 up, 1 down, 2 left, 3 right
  static const float d[4][6] = { { 0, -1, 1, .75f, -1, .75f }, { 0, 1, -1, -.75f, 1, -.75f }, { -1, 0, .75f, -1, .75f, 1 }, { 1, 0, -.75f, 1, -.75f, -1 } };
  const float* q = d[dir];
  D->AddTriangleFilled(P(x + q[0] * r, y + q[1] * r), P(x + q[2] * r, y + q[3] * r), P(x + q[4] * r, y + q[5] * r), c);
}
static void gear(float x, float y, float r, int n, ImU32 c) {
  disc(x, y, r * 0.8f, c);
  for (int i = 0; i < n; i++) {
    const float a = (float)i * 6.2831853f / (float)n, w = 3.1415927f / (float)n;
    const float k[4][2] = { { .76f, -.95f }, { 1, -.5f }, { 1, .5f }, { .76f, .95f } };
    ImVec2 p[4];
    for (int j = 0; j < 4; j++) p[j] = P(x + cosf(a + k[j][1] * w) * r * k[j][0], y + sinf(a + k[j][1] * w) * r * k[j][0]);
    D->AddQuadFilled(p[0], p[1], p[2], p[3], c);
  }
}

// ---- text ----
enum { TITLE, BODY, BOLD, FACES };
static const float BAKE[FACES][2] = { { 38, 50 }, { 30, 36 }, { 30, 42 } };
static const float EM[FACES] = { 1.254f, 1.232f, 1.232f };   // Dear ImGui sizes a font by its whole height, the design by its em
static ImFont* g_font[FACES][2];
static float g_bakedU;
void CtMenuFontsBuild(float dw, float dh) {
  static const unsigned char* const data[FACES] = { CT_FONT_TITLE, CT_FONT_BODY, CT_FONT_BOLD };
  static const int size[FACES] = { (int)sizeof CT_FONT_TITLE, (int)sizeof CT_FONT_BODY, (int)sizeof CT_FONT_BOLD };
  static const ImWchar ranges[] = { 0x20, 0x7E, 0xD7, 0xD7, 0xE9, 0xE9, 0x2019, 0x201D, 0 };
  viewSet(dw, dh);
  g_bakedU = V.u;
  ImFontAtlas* a = ImGui::GetIO().Fonts;
  a->Clear();
  for (int f = 0; f < FACES; f++)
    for (int i = 0; i < 2; i++) {
      ImFontConfig c; c.FontDataOwnedByAtlas = false; c.OversampleH = 2; c.OversampleV = 1;
      g_font[f][i] = a->AddFontFromMemoryTTF((void*)data[f], size[f], fmaxf(8.0f, floorf(BAKE[f][i] * EM[f] * V.u + 0.5f)), &c, ranges);
    }
  ImGui::GetIO().FontDefault = g_font[BOLD][1];
}
bool CtMenuFontsStale(float dw, float dh) {
  const View was = V; viewSet(dw, dh);
  const float u = V.u; V = was;
  return u > g_bakedU * 1.08f || u < g_bakedU * 0.92f;
}
static ImFont* face(int f, float s) { return g_font[f][s > BAKE[f][0] + 1 ? 1 : 0]; }
static float textW(int f, float s, const char* t, const char* e = NULL) { return face(f, s)->CalcTextSizeA(s * EM[f] * V.u, FLT_MAX, 0, t, e).x / V.u; }
static void text(int f, float s, float x, float y, ImU32 c, const char* t, const char* e = NULL) {   // y: the line's middle
  const ImVec2 p = P(x, y - s * EM[f] * 0.5f);
  D->AddText(face(f, s), s * EM[f] * V.u, ImVec2(floorf(p.x + 0.5f), floorf(p.y + 0.5f)), c, t, e); }
static void textC(int f, float s, float x, float y, ImU32 c, const char* t) { text(f, s, x - textW(f, s, t) / 2, y, c, t); }

// a button's face: a disc for one letter, a rounded box for a longer name
static float glyphW(const char* t, float h) { return strlen(t) == 1 ? h : textW(BOLD, h * .56f, t) + h * .56f; }
static float glyph(float x, float y, float h, const char* t, ImU32 bg = INK, ImU32 ink = HEX(0x21140f), ImU32 rim = 0) {   // x left, y middle
  const float w = glyphW(t, h);
  const float r = strlen(t) == 1 ? h / 2 : h * .24f;
  rect(x, y - h / 2, w, h, bg, r);
  if (rim) edge(x, y - h / 2, w, h, rim, 2, r);
  textC(BOLD, h * (strlen(t) == 1 ? .62f : .56f), x + w / 2, y, ink, t);
  return w;
}
static bool g_keys;                                        // the last thing used was the keyboard or the mouse
static const char* keyLabel(int sc) {
  const char* n = sc ? SDL_GetScancodeName((SDL_Scancode)sc) : "";
  return n && *n ? n : "None";
}
static const char* tokenLabel(const char* t, int n) {      // [ok] [back] ... in help texts
  static char b[24];
  const CtSettings* s = CtSettingsGet();
  snprintf(b, sizeof b, "%.*s", n, t);
  if (!strcmp(b, "ok")) return g_keys ? "Enter" : "A";
  if (!strcmp(b, "back")) return g_keys ? "Esc" : "B";
  if (!strcmp(b, "clear")) return g_keys ? "Del" : "Y";
  if (!strcmp(b, "save")) return g_keys ? "S" : "X";
  if (!strcmp(b, "slow")) return g_keys ? keyLabel(s->keySlower) : CtPadLabel(s->padSlower);
  if (!strcmp(b, "fast")) return g_keys ? keyLabel(s->keyFaster) : CtPadLabel(s->padFaster);
  return b;
}
// Wrapped text: words, [name] = a button's face, *...* = gold and bold. Returns the height; draws when `draw`.
static float flow(float x, float y, float w, float s, ImU32 c, const char* t, bool draw) {
  const float lh = s * 1.32f, gh = s * 1.4f;
  float cx = 0, cy = 0, lineH = lh;
  bool gold = false;
  for (int pass = 0; *t; pass++) {
    while (*t == ' ') t++;
    const char* e = t; while (*e && *e != ' ') e++;
    for (int go = 0; go < 2; go++) {                       // measure the word, then place it
      bool gd = gold; float ww = 0; bool has = false;
      const float ox = cx;
      for (const char* p = t; p < e; ) {
        if (*p == '*') { gd = !gd; p++; continue; }
        if (*p == '[') {
          const char* q = p + 1; while (q < e && *q != ']') q++;
          const char* l = tokenLabel(p + 1, (int)(q - p - 1));
          if (go && draw) glyph(x + ox + ww, y + cy + lineH / 2, gh, l);
          ww += glyphW(l, gh); has = true; p = q < e ? q + 1 : e; continue;
        }
        const char* q = p; while (q < e && *q != '*' && *q != '[') q++;
        const int f = gd ? BOLD : BODY;
        if (go && draw) text(f, s, x + ox + ww, y + cy + lineH / 2, gd ? GOLDHI : c, p, q);
        ww += textW(f, s, p, q); p = q;
      }
      if (!go) {
        if (cx > 0 && cx + ww > w) { cx = 0; cy += lineH; lineH = lh; }
        if (has && lineH < gh + 4) lineH = gh + 4;
      } else { cx += ww + textW(BODY, s, " "); gold = gd; }
    }
    t = e;
  }
  return cy + lineH;
}

// ---- pictures ----
static void dpadGlyph(float x, float y, bool vertical) {   // the prompts': the axis that matters is dark
  const ImU32 on = HEX(0x21140f), off = HEX(0xbf9851);
  disc(x, y, 25, INK);
  rect(x - 17, y - 6, 34, 12, vertical ? off : on, 2); rect(x - 6, y - 17, 12, 34, vertical ? on : off, 2);
  if (!vertical) rect(x - 17, y - 6, 34, 12, on, 2);
}
static void emblem(float x, float y, float r, ImU32 c, ImU32 bg) {
  gear(x, y, r, 12, c); disc(x, y, r * .6f, bg);
  line(x, y + r * .05f, x, y - r * .4f, c, r * .13f); line(x, y + r * .05f, x + r * .3f, y + r * .2f, c, r * .13f);
}
static void motif(void) {                                  // the clock behind the menu
  const float x = V.W - 270, y = V.H - 250;
  const ImU32 c = fade(HEX(0xc39c55), .20f), g = fade(HEX(0xc39c55), .14f);
  ring(x, y, 450, c, 6); ring(x, y, 372, c, 3); ring(x, y, 250, c, 3);
  for (int i = 0; i < 60; i++) { const float a = (float)i * .10471976f, b = i % 5 ? 410.f : 385.f;
    line(x + cosf(a) * b, y + sinf(a) * b, x + cosf(a) * 430, y + sinf(a) * 430, c, i % 5 ? 4.f : 9.f); }
  line(x, y, x - 130, y - 300, c, 14); line(x, y, x - 190, y - 90, c, 14);
  gear(x, y, 120, 14, g);
}
// A handheld from the front, in tenths of a millimetre from the body's top left corner.
struct Shape {
  float span, ox;                                          // the drawing's width and its left margin
  float w, h, r, scr[4];                                   // the body and its corners; the screen's x, y, w, h
  float l1x, l2x, r1x, r2x;                                // the shoulders
  float dpad[2], dpadWell, stickL[2], stickR[2], face[2], faceWell, faceOff, faceR;
  float sel[2], sta[2], ssW, ssH, ssR;                     // Select and Start: centres, size, corners
  float dot[2][2], dotR;                                   // the two buttons the game does not use
  bool pills;                                              // ...each in a pill with a speaker slot (the Pocket 5)
};
static const Shape ODIN = {                                // the AYN Odin 3, 224.8 x 87.5 mm
  2300, 26, 2248, 875, 260, { 460, 64, 1328, 747 }, 40, 60, 1778, 1798,
  { 225, 590 }, 122, { 225, 262 }, { 2023, 590 }, { 2023, 262 }, 150, 92, 52,
  { 394, 102 }, { 1854, 102 }, 68, 56, 14, { { 390, 772 }, { 1858, 772 } }, 30, false };
static const Shape RP5 = {                                 // the Retroid Pocket 5, 199.2 x 78.5 mm
  2044, 26, 1992, 785, 330, { 387, 50, 1218, 685 }, 90, 110, 1472, 1492,
  { 168, 232 }, 122, { 193, 501 }, { 1808, 501 }, { 1830, 236 }, 138, 86, 47,
  { 280, 82 }, { 1720, 82 }, 48, 48, 24, { { 272, 668 }, { 1724, 668 } }, 24, true };
// ...with the buttons in `lit` (codes) in gold, `w` wide.
static const Shape& shape(void) { return handheld() == DEV_RP5 ? RP5 : ODIN; }
static float handheldHigh(float w) { return w * (handheld() == DEV_RP5 ? 1005.f / 2044.f : 1100.f / 2300.f); }
static void drawHandheld(float X, float Y, float w, uint32_t lit) {
  const Shape& s = shape();
  const float k = w / s.span;
  const ImU32 body = HEX(0x3b261a), rim = HEX(0xaf8744);
  #define OX(a) (X + ((a) + s.ox) * k)
  #define OY(b) (Y + ((b) + 190) * k)
  auto on = [&](int c) { return ((lit >> c) & 1) != 0; };
  auto box = [&](int c, float x, float y, float bw, float bh, float r, const char* t) {
    const bool l = on(c);
    rect(OX(x), OY(y), bw * k, bh * k, l ? GOLDHI : body, r * k); edge(OX(x), OY(y), bw * k, bh * k, l ? WHITE : rim, l ? 3.2f : 1.7f, r * k);
    if (t) textC(BOLD, 62 * k, OX(x + bw / 2), OY(y + 45), l ? GOLDINK : INK, t); };
  auto knob = [&](int c, float x, float y, float r, const char* t) {
    const bool l = on(c);
    disc(OX(x), OY(y), r * k, l ? GOLDHI : body); ring(OX(x), OY(y), r * k, l ? WHITE : rim, l ? 3.2f : 1.7f);
    if (t) textC(BOLD, (s.faceR + 18) * k, OX(x), OY(y), l ? GOLDINK : INK, t); };
  auto well = [&](float x, float y, float r) { disc(OX(x), OY(y), r * k, DARK); ring(OX(x), OY(y), r * k, rim, 1.7f); };
  auto face = [&](int c, float x, float y) { knob(c, s.face[0] + x * s.faceOff, s.face[1] + y * s.faceOff, s.faceR, CtPadLabel(c)); };
  box(CT_PAD_L2, s.l2x, -180, 390, 100, 36, "L2"); box(SDL_CONTROLLER_BUTTON_LEFTSHOULDER, s.l1x, -88, 430, 110, 36, "L1");
  box(CT_PAD_R2, s.r2x, -180, 390, 100, 36, "R2"); box(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, s.r1x, -88, 430, 110, 36, "R1");
  rect(OX(0), OY(0), s.w * k, s.h * k, HEX(0x241510), s.r * k); edge(OX(0), OY(0), s.w * k, s.h * k, FRAME, 2.6f, s.r * k);
  rect(OX(s.scr[0]), OY(s.scr[1]), s.scr[2] * k, s.scr[3] * k, HEX(0x0e0706)); edge(OX(s.scr[0]), OY(s.scr[1]), s.scr[2] * k, s.scr[3] * k, FRAME2, 2);
  well(s.stickL[0], s.stickL[1], 118); knob(SDL_CONTROLLER_BUTTON_LEFTSTICK, s.stickL[0], s.stickL[1], 80, NULL);
  well(s.stickR[0], s.stickR[1], 118); knob(SDL_CONTROLLER_BUTTON_RIGHTSTICK, s.stickR[0], s.stickR[1], 80, NULL);
  const float dx = s.dpad[0], dy = s.dpad[1];
  well(dx, dy, s.dpadWell);
  box(SDL_CONTROLLER_BUTTON_DPAD_UP, dx - 33, dy - 106, 66, 80, 10, NULL); box(SDL_CONTROLLER_BUTTON_DPAD_DOWN, dx - 33, dy + 26, 66, 80, 10, NULL);
  box(SDL_CONTROLLER_BUTTON_DPAD_LEFT, dx - 106, dy - 33, 80, 66, 10, NULL); box(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, dx + 26, dy - 33, 80, 66, 10, NULL);
  well(s.face[0], s.face[1], s.faceWell);
  face(SDL_CONTROLLER_BUTTON_Y, 0, -1); face(SDL_CONTROLLER_BUTTON_B, 1, 0); face(SDL_CONTROLLER_BUTTON_A, 0, 1); face(SDL_CONTROLLER_BUTTON_X, -1, 0);
  box(SDL_CONTROLLER_BUTTON_BACK, s.sel[0] - s.ssW / 2, s.sel[1] - s.ssH / 2, s.ssW, s.ssH, s.ssR, NULL);
  box(SDL_CONTROLLER_BUTTON_START, s.sta[0] - s.ssW / 2, s.sta[1] - s.ssH / 2, s.ssW, s.ssH, s.ssR, NULL);
  for (int i = 0; i < 2; i++) {
    const float x = s.dot[i][0], y = s.dot[i][1], in = i ? 1.f : -1.f;   // (the slot is on the outer side)
    if (s.pills) {
      const float x0 = i ? x - 32 : x - 164;
      edge(OX(x0), OY(y - 32), 196 * k, 64 * k, rim, 1.2f, 32 * k);
      rect(OX(x + in * 90 - 46), OY(y - 12), 92 * k, 24 * k, HEX(0x0e0706), 12 * k);
    }
    disc(OX(x), OY(y), s.dotR * k, body); ring(OX(x), OY(y), s.dotR * k, rim, 1.7f);
  }
  #undef OX
  #undef OY
}
// The button display: a SNES pad, 420 x 216 at k = 1, lit by CT_BTN_* bits.
static void snesPad(float X, float Y, float k, uint32_t lit, float a) {
  auto col = [&](ImU32 c) { return fade(c, a); };
  auto on = [&](int b) { return ((lit >> b) & 1) != 0; };
  const ImU32 fill = HEX(0x261711), rim = HEX(0xcaa25a);
  auto box = [&](int b, float x, float y, float w, float h, float r) {
    rect(X + x * k, Y + y * k, w * k, h * k, col(on(b) ? GOLDHI : fill), r * k); edge(X + x * k, Y + y * k, w * k, h * k, col(on(b) ? WHITE : rim), 3 * k, r * k); };
  auto face4 = [&](int b, float x, float y, const char* t) {
    disc(X + x * k, Y + y * k, 27 * k, col(on(b) ? GOLDHI : fill)); ring(X + x * k, Y + y * k, 27 * k, col(on(b) ? WHITE : rim), 3 * k);
    textC(BOLD, 32 * k, X + x * k, Y + y * k, col(on(b) ? GOLDINK : WHITE), t); };
  box(CT_BTN_L, 40, 3, 120, 46, 20); box(CT_BTN_R, 260, 3, 120, 46, 20);
  textC(BOLD, 28 * k, X + 100 * k, Y + 22 * k, col(on(CT_BTN_L) ? GOLDINK : WHITE), "L");
  textC(BOLD, 28 * k, X + 320 * k, Y + 22 * k, col(on(CT_BTN_R) ? GOLDINK : WHITE), "R");
  rect(X + 3 * k, Y + 38 * k, 414 * k, 175 * k, col(fade(HEX(0x120908), .92f)), 84 * k);
  edge(X + 3 * k, Y + 38 * k, 414 * k, 175 * k, col(rim), 3 * k, 84 * k);
  box(CT_BTN_UP, 75, 74, 32, 37, 5); box(CT_BTN_DOWN, 75, 141, 32, 37, 5); box(CT_BTN_LEFT, 41, 110, 37, 32, 5); box(CT_BTN_RIGHT, 104, 110, 37, 32, 5);
  rect(X + 77 * k, Y + 112 * k, 28 * k, 28 * k, col(fill));
  box(CT_BTN_SELECT, 153, 122, 36, 18, 9); box(CT_BTN_START, 205, 122, 36, 18, 9);
  textC(BOLD, 26 * k, X + 171 * k, Y + 98 * k, col(WHITE), "Se"); textC(BOLD, 26 * k, X + 223 * k, Y + 98 * k, col(WHITE), "St");
  face4(CT_BTN_X, 329, 80, "X"); face4(CT_BTN_A, 375, 126, "A"); face4(CT_BTN_B, 329, 172, "B"); face4(CT_BTN_Y, 283, 126, "Y");
}
static void padPlace(float w, float h, float k, float* x, float* y) {   // the button display's corner in a w x h screen
  const int p = CtSettingsGet()->showPadPos;
  const float m = 16 * h / 1080;
  *x = p == CT_SHOW_BOTTOM_LEFT || p == CT_SHOW_TOP_LEFT ? m : w - m - 420 * k;
  *y = p == CT_SHOW_TOP_LEFT || p == CT_SHOW_TOP_RIGHT ? m : h - m - 216 * k;
}

// ---- the rows ----
enum { T_VIDEO, T_GAME, T_AUDIO, T_CONTROLS, T_SCREEN, T_STATES, T_SYSTEM, TABS };
static const char* const TAB_NAME[TABS] = { "Video", "Gameplay", "Audio & timing", "Controls", "Overlays", "Save states", "System" };
enum RowType { HEAD, SEG, PICK, SLIDE, BIND, BUTTON, INFO, SLOT };
enum {                                                     // the rows' ids; 0..13 = the bindings
  R_SLOWER = CT_BTN_COUNT, R_FASTER, BINDS,
  R_WIDE = 20, R_SCALE, R_ASPECT, R_FILTER, R_EDGES, R_SCENE, R_BOTTOM, R_MOTION, R_RES, R_VSYNC, R_FULL, R_WINDOW, R_BACKEND, R_DRIVER,
  R_BATTLE, R_FIELD, R_VOLUME, R_MUTE, R_SYNC, R_INSTANT, R_DEVICE, R_OPENER, R_LETTERS, R_STICK, R_RESET,
  R_TOUCH, R_TOUCH_OP, R_TOUCH_SIZE, R_SHOW, R_POS, R_SIZE, R_OPACITY, R_BACK, R_RESTORE, R_QUIT, R_PAD, R_DRAWN,
  R_XP, R_MONEY, R_ART, R_EXPORT, R_EXPORT_MAP, R_SPRITES, R_VOICES, R_ERASE, R_VERSION, R_AUTOSAVE, R_SLOT, R_SLOT_END = R_SLOT + CT_STATE_FILES
};
struct Row {
  RowType t; int id; const char* label;
  int* p; const int* vals; const char* const* names; int n;   // SEG / PICK (vals NULL = 0..n-1); SLIDE: lo, hi, step in vals
  int flags;                                               // CT_OVL_* when it changes
  bool off;
};
static Row g_row[48];
static int g_rows;
static int g_tab, g_sel[TABS];                             // the selected row's id, 0 = the first
static float g_scroll[TABS], g_scrollTo[TABS];
static bool g_follow = true;
static int g_dev;                                          // the bindings shown: 0 the controller, 1 the keyboard
static bool g_keyboard;                                    // there is one (a phone: once a key was pressed)
static int g_ch;                                           // what changed since the last frame (CT_OVL_*)
static const char* const OFFON[2] = { "Off", "On" };

static Row* add(RowType t, int id, const char* label) {
  Row* r = &g_row[g_rows < 47 ? g_rows++ : 47];
  memset(r, 0, sizeof *r); r->t = t; r->id = id; r->label = label;
  return r;
}
static Row* choice(RowType t, int id, const char* label, int* p, const int* vals, const char* const* names, int n, int flags = 0) {
  Row* r = add(t, id, label); r->p = p; r->vals = vals; r->names = names; r->n = n; r->flags = flags; return r; }
static Row* onoff(int id, const char* label, int* p, int flags = 0) { return choice(SEG, id, label, p, NULL, OFFON, 2, flags); }
static Row* slide(int id, const char* label, int* p, const int* lohistep) { Row* r = add(SLIDE, id, label); r->p = p; r->vals = lohistep; return r; }

static int g_drv; static const char* g_drvName[12]; static int g_drvN;
static void drivers(const CtSettings* s) {
  g_drvName[0] = "Automatic"; g_drvN = 1; g_drv = 0;
  for (int i = 0; i < SDL_GetNumRenderDrivers() && g_drvN < 12; i++) {
    static SDL_RendererInfo info[12];
    if (SDL_GetRenderDriverInfo(i, &info[g_drvN]) != 0) continue;
    g_drvName[g_drvN] = info[g_drvN].name;
    if (!strcmp(s->renderDriver, g_drvName[g_drvN])) g_drv = g_drvN;
    g_drvN++;
  }
}

// The art packs (artpack.h), as the menu found them when it opened: 0 = none.
enum { PACKS = 32 };
static char g_packName[PACKS][CT_ART_NAME], g_packShort[PACKS + 1][24], g_packNote[200], g_packWrote[96];
static const char* g_packLabel[PACKS + 1]; static int g_pack, g_packN;
static void packsRead(void) {
  g_packN = CtArtPackList(g_packName, PACKS, g_packNote, sizeof g_packNote);
  g_packLabel[0] = "None";
  for (int i = 0; i < g_packN; i++) {
    const char* p = g_packName[i];
    snprintf(g_packShort[i + 1], sizeof g_packShort[0], strlen(p) > 18 ? "%.15s..." : "%s", p); g_packLabel[i + 1] = g_packShort[i + 1]; }
}
static void packNow(const CtSettings* s) {
  if (!g_packLabel[0]) packsRead();
  g_pack = 0;
  for (int i = 0; i < g_packN; i++) if (!strcmp(s->artPack, g_packName[i])) g_pack = i + 1;
}

static void build(void) {
  CtSettings* s = CtSettingsGet();
  g_rows = 0;
  switch (g_tab) {
    case T_VIDEO: {
      static const int wv[5] = { CT_WIDE_OFF, CT_WIDE_16_9, CT_WIDE_16_10, CT_WIDE_21_9, CT_WIDE_DISPLAY };
      static const char* const wn[5] = { "Off", "16:9", "16:10", "21:9", "Fill screen" };
      static const char* const sn[4] = { "Fit", "Integer", "Stretch", "Integer overscan" }, * const an[2] = { "8:7 (SNES)", "4:3 (TV)" };
      static const char* const fn[2] = { "Sharp", "Smooth" }, * const en[2] = { "Extend sky", "Black" };
      static const int rv[4] = { 1, 2, 3, 4 }; static const char* const rn[4] = { "1x", "2x", "3x", "4x" };
      const bool disp = s->widescreen == CT_WIDE_DISPLAY;
      add(HEAD, 0, "Picture");
      choice(PICK, R_WIDE, "Widescreen", &s->widescreen, wv, wn, 5, CT_OVL_VIDEO);
      choice(PICK, R_SCALE, "Scaling", &s->scaleMode, NULL, sn, 4, CT_OVL_VIDEO)->off = disp;
      choice(PICK, R_ASPECT, "Aspect ratio", &s->aspect, NULL, an, 2, CT_OVL_VIDEO)->off = disp;
      choice(SEG, R_FILTER, "Filter", &s->linearFilter, NULL, fn, 2, CT_OVL_VIDEO);
      add(HEAD, 0, "Borders and scenes");
      choice(PICK, R_EDGES, "Top and bottom borders", &s->tallEdgeBlack, NULL, en, 2)->off = !disp;
      onoff(R_SCENE, "Widescreen scene fixes", &s->sceneAdjust)->off = s->widescreen == CT_WIDE_OFF;
      onoff(R_BOTTOM, "Remove bottom black bar", &s->fillBottomLines);
      add(HEAD, 0, "Rendering");
      onoff(R_SPRITES, "Remove sprite limit", &s->noSpriteLimits, CT_OVL_VIDEO);
      onoff(R_MOTION, "Frame interpolation", &s->interpolate)->off = handheldForm() && s->vsync && screen60();
      choice(SEG, R_RES, "Internal resolution", &s->renderScale, rv, rn, 4);
      onoff(R_VSYNC, "VSync", &s->vsync, CT_OVL_VIDEO);
      add(HEAD, 0, "Artwork");
      packNow(s);
      choice(PICK, R_ART, "Art pack", &g_pack, NULL, g_packLabel, g_packN + 1)->off = !g_packN;
#if !defined(__ANDROID__) && !defined(__SWITCH__)          // (there the window is the screen, and OpenGL ES the only way)
      if (handheldForm()) break;
      add(BUTTON, R_EXPORT, "Export party artwork"); add(BUTTON, R_EXPORT_MAP, "Export scenery");
      static const int zv[8] = { 1, 2, 3, 4, 5, 6, 7, 8 }; static const char* const zn[8] = { "1x", "2x", "3x", "4x", "5x", "6x", "7x", "8x" };
      static const char* const bn[3] = { "SDL", "OpenGL", "Vulkan" };
      add(HEAD, 0, "Window");
      onoff(R_FULL, "Fullscreen", &s->fullscreen, CT_OVL_VIDEO);
      choice(PICK, R_WINDOW, "Window size", &s->windowScale, zv, zn, 8, CT_OVL_VIDEO)->off = s->fullscreen != 0;
      choice(SEG, R_BACKEND, "Renderer", &s->backend, NULL, bn, 3, CT_OVL_RESTART);
      drivers(s);
      choice(PICK, R_DRIVER, "SDL driver", &g_drv, NULL, g_drvName, g_drvN, CT_OVL_RESTART)->off = s->backend != 0;
#endif
      break; }
    case T_GAME: {
      static const int v[5] = { 100, 150, 200, 300, 400 }; static const char* const n[5] = { "1x", "1.5x", "2x", "3x", "4x" };
      add(HEAD, 0, "Game speed");
      choice(SEG, R_BATTLE, "Battle speed", &s->battleSpeed, v, n, 5);
      choice(SEG, R_FIELD, "Field speed", &s->fieldSpeed, v, n, 5);
      add(HEAD, 0, "Battle rewards");
      choice(SEG, R_XP, "XP", &s->xpRate, v, n, 5);
      choice(SEG, R_MONEY, "Money", &s->moneyRate, v, n, 5);
      add(HEAD, 0, "Speed controls");
      add(BIND, R_SLOWER, "Speed down"); add(BIND, R_FASTER, "Speed up");
      break; }
    case T_AUDIO: {
      static const int vol[3] = { 0, 100, 5 }; static const char* const sy[2] = { "Original", "Fast" }; static const char* const always[1] = { "On (Fast timing)" };
      static int zero; zero = 0;
      add(HEAD, 0, "Sound");
      slide(R_VOLUME, "Volume", &s->volume, vol); onoff(R_MUTE, "Mute", &s->mute);
      onoff(R_VOICES, "Uninterrupted music", &s->keepMusic);
      add(HEAD, 0, "Timing");
      choice(SEG, R_SYNC, "SNES timing", &s->sync, NULL, sy, 2);
      if (s->sync == CT_SYNC_FREE) choice(PICK, R_INSTANT, "Fast music loading", &zero, NULL, always, 1)->off = true;
      else onoff(R_INSTANT, "Fast music loading", &s->instantUploads);
      break; }
    case T_CONTROLS: {
      static const char* const dn[2] = { "Controller", "Keyboard" }, * const on[2] = { "Start + Select", "L3 + R3" };
      static const char* const ln[3] = { "Xbox", "Nintendo", "Nintendo (swapped)" };
      static const int order[CT_BTN_COUNT] = { CT_BTN_A, CT_BTN_B, CT_BTN_X, CT_BTN_Y, CT_BTN_L, CT_BTN_R, CT_BTN_SELECT, CT_BTN_START, CT_BTN_UP, CT_BTN_DOWN, CT_BTN_LEFT, CT_BTN_RIGHT };
      static const char* const does[CT_BTN_COUNT] = { "Up", "Down", "Left", "Right", "Confirm / Talk", "Cancel / Run", "Game menu",
                                                      "Switch party", "Escape battle (hold L + R)", "Escape battle (hold L + R)", "World map", "Pause battle" };
      if (g_keyboard) { add(HEAD, 0, "Device"); choice(SEG, R_DEVICE, "Input device", &g_dev, NULL, dn, 2); } else g_dev = 0;
      add(HEAD, 0, "Game controls");
      for (int i = 0; i < CT_BTN_COUNT; i++) add(BIND, order[i] ? order[i] : BINDS, does[order[i]]);
      add(HEAD, 0, "Hotkeys");
      add(BIND, R_SLOWER, "Speed down"); add(BIND, R_FASTER, "Speed up");
      choice(PICK, R_OPENER, "Balthasar Menu", &s->menuCombo, NULL, on, 2);
      add(HEAD, 0, "Controller");
      choice(PICK, R_LETTERS, "Button layout", &s->padLetters, NULL, ln, 3);
      onoff(R_STICK, "Left stick movement", &s->padStick);
      onoff(R_ERASE, "Erase saves with one controller", &s->eraseOnePad);
      add(BUTTON, R_RESET, "Reset controls");
      break; }
    case T_SCREEN: {
      static const int op[3] = { 10, 100, 5 }, sz[3] = { 50, 150, 10 }, sop[3] = { 20, 100, 5 };
      static const char* const pn[4] = { "Bottom right", "Bottom left", "Top right", "Top left" };
      add(HEAD, 0, "Touch controls");
      onoff(R_TOUCH, "Touch controls", &s->touchPad);
      slide(R_TOUCH_OP, "Opacity", &s->touchOpacity, op)->off = !s->touchPad;
      slide(R_TOUCH_SIZE, "Size", &s->touchScale, sz)->off = !s->touchPad;
      add(HEAD, 0, "Input display");
      onoff(R_SHOW, "Input display", &s->showPad);
      choice(PICK, R_POS, "Position", &s->showPadPos, NULL, pn, 4)->off = !s->showPad;
      slide(R_SIZE, "Size", &s->showPadSize, sz)->off = !s->showPad;
      slide(R_OPACITY, "Opacity", &s->showPadOpacity, sop)->off = !s->showPad;
      break; }
    case T_STATES: {
      static const char* const sl[CT_STATE_SLOTS] = { "Slot 1", "Slot 2", "Slot 3", "Slot 4", "Slot 5" };
      add(HEAD, 0, "Save states");
      static const int av[5] = { 0, 5, 10, 15, 30 }; static const char* const an[5] = { "Off", "Every 5 minutes", "Every 10 minutes", "Every 15 minutes", "Every 30 minutes" };
      add(SLOT, R_SLOT + CT_STATE_AUTO, "Autosave");
      for (int i = 0; i < CT_STATE_SLOTS; i++) add(SLOT, R_SLOT + i, sl[i]);
      add(HEAD, 0, "Autosave");
      choice(PICK, R_AUTOSAVE, "Save automatically", &s->autoSave, av, an, 5);
      break; }
    default:
      add(HEAD, 0, "Game");
      add(BUTTON, R_BACK, "Resume game"); add(BUTTON, R_QUIT, "Quit game");
      add(HEAD, 0, "Settings");
      add(BUTTON, R_RESTORE, "Reset all settings");
      add(HEAD, 0, "About");
      add(INFO, R_PAD, "Controller"); add(INFO, R_DRAWN, "Renderer"); add(INFO, R_VERSION, "Version");
  }
}
static bool canSelect(const Row* r) { return r->t != HEAD && r->t != INFO; }
static int selected(void) {
  if (g_tab == T_STATES && !g_sel[g_tab]) g_sel[g_tab] = R_SLOT;   // the first slot the player can save to, not the autosave above it
  int first = -1;
  for (int i = 0; i < g_rows; i++) if (canSelect(&g_row[i])) { if (first < 0) first = i; if (g_row[i].id == g_sel[g_tab]) return i; }
  g_sel[g_tab] = first >= 0 ? g_row[first].id : 0;
  return first < 0 ? 0 : first;
}

// ---- the bindings: one button (and one key) for each ----
static int btnOf(int id) { return id == BINDS ? CT_BTN_UP : id; }        // (row id 0 means "none selected", so Up has its own)
static int* bindSlot(int id, int dev) {
  CtSettings* s = CtSettingsGet();
  if (id == R_SLOWER) return dev ? &s->keySlower : &s->padSlower;
  if (id == R_FASTER) return dev ? &s->keyFaster : &s->padFaster;
  return dev ? &s->keys[btnOf(id)][0] : &s->pad[btnOf(id)];
}
static const char* bindLabel(int id, int dev) {
  const int v = *bindSlot(id, dev);
  return dev ? keyLabel(v) : v < 0 ? "None" : CtPadLabel(v);
}
static void bindClear(int id, int dev) {
  *bindSlot(id, dev) = dev ? 0 : -1;
  if (dev && id != R_SLOWER && id != R_FASTER) CtSettingsGet()->keys[btnOf(id)][1] = 0;
}
static int bindOwner(int code, int dev, int except) {      // the row that has it, 0 = none
  const CtSettings* s = CtSettingsGet();
  for (int id = 1; id <= BINDS; id++) {
    if (id == except) continue;
    if (*bindSlot(id, dev) == code) return id;
    if (dev && id != R_SLOWER && id != R_FASTER && s->keys[btnOf(id)][1] == code) return id;
  }
  return 0;
}
static const char* bindName(int id) { return id == R_SLOWER ? "Speed down" : id == R_FASTER ? "Speed up" : CtSettingsButtonName(btnOf(id)); }

// ---- modes over the page ----
// the paused menu's own clock: key repeat and the capture's countdown
static Uint32 menuNowMs(void) {
  return SDL_GetTicks();
}
enum { M_PAGE, M_CAPTURE, M_CONFLICT, M_QUIT, M_RESTORE, M_LOAD, M_OVER, M_DELETE };
static int g_mode, g_choice;                               // a dialog's selected answer
static int g_capId, g_capCode, g_capOther; static Uint32 g_capEnd; static uint32_t g_capPrev;
#define CAPTURE_MS 5000
static int g_slot;                                         // the slot a dialog is about
static void slotAsk(int what) { CtStateAsk(what, g_slot); if (what == CT_STATE_LOAD) g_ch |= CT_OVL_CLOSE; }   // (a save leaves the menu open)
// What can be done with a slot now: load (A), save (X), delete (Y). Each asks first, but a save to an empty slot.
enum { DO_LOAD, DO_SAVE, DO_DELETE };
static bool slotCan(int slot, int what) {
  return what == DO_SAVE ? slot != CT_STATE_AUTO && CtStateAllowed(CT_STATE_SAVE) != 0 : CtStateSlot(slot) && (what == DO_DELETE || CtStateAllowed(CT_STATE_LOAD)); }
static void slotDo(int slot, int what) {
  if (!slotCan(slot, what)) return;
  g_slot = slot;
  if (what == DO_SAVE && !CtStateSlot(slot)) { slotAsk(CT_STATE_SAVE); return; }
  g_mode = what == DO_LOAD ? M_LOAD : what == DO_SAVE ? M_OVER : M_DELETE; g_choice = 1;
}

static void setRow(Row* r, int i) {
  const int v = r->vals ? r->vals[i] : i;
  if (r->off || *r->p == v) return;
  *r->p = v; g_ch |= r->flags;
  if (r->id == R_DRIVER) { CtSettings* s = CtSettingsGet(); snprintf(s->renderDriver, sizeof s->renderDriver, "%s", i ? g_drvName[i] : ""); }
  if (r->id == R_ART) { CtSettings* s = CtSettingsGet(); snprintf(s->artPack, sizeof s->artPack, "%s", i ? g_packName[i - 1] : ""); CtArtPackAgain(); }
}
static int optionOf(const Row* r) { for (int i = 0; i < r->n; i++) if (*r->p == (r->vals ? r->vals[i] : i)) return i; return 0; }
static void slideTo(Row* r, int v) {
  if (r->off) return;
  *r->p = v < r->vals[0] ? r->vals[0] : v > r->vals[1] ? r->vals[1] : v;
}
static void step(Row* r, int d, bool wrap) {
  if (r->t == SLIDE) { slideTo(r, *r->p + d * r->vals[2]); return; }
  if (r->t != SEG && r->t != PICK) return;
  int i = optionOf(r) + d;
  if (wrap || r->t == PICK) i = (i + r->n) % r->n;
  if (i >= 0 && i < r->n) setRow(r, i);
}
static void bindTo(int code) {
  if (code == *bindSlot(g_capId, g_dev)) { g_mode = M_PAGE; return; }
  g_capOther = bindOwner(code, g_dev, g_capId); g_capCode = code;
  if (g_capOther) { g_mode = M_CONFLICT; g_choice = 0; return; }
  *bindSlot(g_capId, g_dev) = code; g_mode = M_PAGE;
}
static void bindSwap(void) {
  const int old = *bindSlot(g_capId, g_dev);
  if (g_dev && *bindSlot(g_capOther, 1) != g_capCode) CtSettingsGet()->keys[btnOf(g_capOther)][1] = 0;   // (it was the second key)
  else *bindSlot(g_capOther, g_dev) = old;
  *bindSlot(g_capId, g_dev) = g_capCode;
}
static void press(Row* r) {
  CtSettings* s = CtSettingsGet();
  switch (r->t) {
    case SEG: case PICK: step(r, 1, true); break;
    case SLOT: slotDo(r->id - R_SLOT, DO_LOAD); break;
    case BIND: g_mode = M_CAPTURE; g_capId = r->id; g_capEnd = menuNowMs() + CAPTURE_MS; g_capPrev = CtPadLive(); break;
    case BUTTON:
      if (r->id == R_BACK) g_ch |= CT_OVL_CLOSE;
      else if (r->id == R_QUIT) { g_mode = M_QUIT; g_choice = 1; }
      else if (r->id == R_RESTORE) { g_mode = M_RESTORE; g_choice = 1; }
      else if (r->id == R_EXPORT || r->id == R_EXPORT_MAP) {
        int kept = 0;
        const int k = r->id == R_EXPORT ? CtArtExport("packs/original", 0, 6, 0, &kept) : CtMapArtExport("packs/original", 0, 0, 255, 0, -1, &kept);
        if (k < 0) snprintf(g_packWrote, sizeof g_packWrote, "Couldn\xE2\x80\x99t write the pictures.");
        else snprintf(g_packWrote, sizeof g_packWrote, "Saved %d pictures. %d were already there.", k, kept);
        packsRead();
      }
      else if (r->id == R_RESET) {
        CtSettings d; CtSettingsDefaults(&d);
        memcpy(s->keys, d.keys, sizeof s->keys); memcpy(s->pad, d.pad, sizeof s->pad);
        s->keySlower = d.keySlower; s->keyFaster = d.keyFaster; s->padSlower = d.padSlower; s->padFaster = d.padFaster;
        s->menuCombo = d.menuCombo; s->padStick = d.padStick; s->eraseOnePad = d.eraseOnePad;
      }
      break;
    default: break;
  }
}
static int answers(void) { return g_mode == M_PAGE || g_mode == M_CAPTURE ? 0 : 2; }
static void answer(int k) {
  const int m = g_mode;
  g_mode = M_PAGE;
  if (k != 0) return;                                      // the second answer always changes nothing
  if (m == M_CONFLICT) bindSwap();
  else if (m == M_QUIT) g_ch |= CT_OVL_QUIT;
  else if (m == M_LOAD) slotAsk(CT_STATE_LOAD);
  else if (m == M_OVER) slotAsk(CT_STATE_SAVE);
  else if (m == M_DELETE) CtStateDelete(g_slot);
  else if (m == M_RESTORE) { CtSettingsDefaults(CtSettingsGet()); g_ch |= CT_OVL_VIDEO; }
}

enum { A_UP, A_DOWN, A_LEFT, A_RIGHT, A_OK, A_BACK, A_CLEAR, A_SAVE, A_PREV, A_NEXT };
static void toTab(int t) { g_tab = (t + TABS) % TABS; g_follow = true; build(); }
static void act(int a) {
  if (g_mode == M_CAPTURE) { if (a == A_BACK) g_mode = M_PAGE; return; }
  if (answers()) {
    if (a == A_UP || a == A_DOWN) g_choice = (g_choice + (a == A_UP ? answers() - 1 : 1)) % answers();
    else if (a == A_OK) answer(g_choice);
    else if (a == A_BACK) g_mode = M_PAGE;
    return;
  }
  build();
  int i = selected();
  Row* r = &g_row[i];
  switch (a) {
    case A_UP: case A_DOWN: {
      const int d = a == A_UP ? -1 : 1;
      for (int j = i + d; j >= 0 && j < g_rows; j += d) if (canSelect(&g_row[j])) { g_sel[g_tab] = g_row[j].id; break; }
      g_follow = true; break; }
    case A_LEFT: step(r, -1, false); break;
    case A_RIGHT: step(r, 1, false); break;
    case A_OK: press(r); break;
    case A_CLEAR: if (r->t == BIND) bindClear(r->id, g_dev); else if (r->t == SLOT) slotDo(r->id - R_SLOT, DO_DELETE); break;
    case A_SAVE: if (r->t == SLOT) slotDo(r->id - R_SLOT, DO_SAVE); break;
    case A_PREV: toTab(g_tab - 1); break;
    case A_NEXT: toTab(g_tab + 1); break;
    default: g_ch |= CT_OVL_CLOSE; break;
  }
}

// ---- input ----
enum HitKind { H_TAB, H_TABSTEP, H_ROW, H_OPTION, H_STEP, H_SLIDER, H_PRESS, H_ANSWER, H_CANCEL, H_CLOSE, H_SLOTDO };
struct Hit { float x, y, w, h; HitKind k; int id, a; };
static Hit g_hit[96]; static int g_hits;
static void hit(float x, float y, float w, float h, HitKind k, int id = 0, int a = 0) {
  if (g_hits < 96) { Hit q = { x, y, w, h, k, id, a }; g_hit[g_hits++] = q; } }
static const Hit* hitAt(float x, float y) {
  for (int i = g_hits - 1; i >= 0; i--) { const Hit* q = &g_hit[i]; if (x >= q->x && x < q->x + q->w && y >= q->y && y < q->y + q->h) return q; }
  return NULL; }
static struct { bool down, moved; float x, y, scroll; int slider; } g_ptr;   // the mouse or the finger
static int g_dirHeld = -1; static Uint32 g_dirNext;

static Row* rowOf(int id) { build(); for (int i = 0; i < g_rows; i++) if (canSelect(&g_row[i]) && g_row[i].id == id) return &g_row[i]; return NULL; }
static void sliderAt(int id, float x) {
  Row* r = rowOf(id); if (!r || r->t != SLIDE) return;
  for (int i = 0; i < g_hits; i++) if (g_hit[i].k == H_SLIDER && g_hit[i].id == id) {
    const float t = (x - g_hit[i].x - 44) / (g_hit[i].w - 88), lo = (float)r->vals[0], hi = (float)r->vals[1], st = (float)r->vals[2];
    slideTo(r, (int)(lo + floorf(t * (hi - lo) / st + .5f) * st)); }
}
static void tap(const Hit* q) {
  if (q->k == H_ANSWER) { answer(q->a); return; }
  if (q->k == H_CANCEL) { g_mode = M_PAGE; return; }
  if (q->k == H_CLOSE) { g_ch |= CT_OVL_CLOSE; return; }
  if (q->k == H_SLOTDO) { slotDo(q->id - R_SLOT, q->a); return; }
  if (q->k == H_TAB) { toTab(q->a); return; }
  if (q->k == H_TABSTEP) { toTab(g_tab + q->a); return; }
  Row* r = rowOf(q->id); if (!r) return;
  g_sel[g_tab] = q->id;
  if (q->k == H_OPTION) setRow(r, q->a);
  else if (q->k == H_STEP) step(r, q->a, true);
  else if (q->k == H_PRESS) press(r);
}

void CtMenuOpened(void) {
  g_mode = M_PAGE; g_ch = 0; g_ptr.down = false; g_follow = true;
  CtStateRefresh(); packsRead(); g_packWrote[0] = 0;
  g_dirHeld = -2;                                          // (a direction held from before the menu does not move it)
  if (!handheldForm()) g_keyboard = true;
}
void CtMenuSelectTab(int t) { if (t != g_tab) toTab(t); }

int CtMenuEvent(const SDL_Event* e) {
  switch (e->type) {
    case SDL_KEYDOWN: {
      const int sc = (int)e->key.keysym.scancode;
      const bool back = sc == SDL_SCANCODE_ESCAPE || e->key.keysym.sym == SDLK_AC_BACK;
      if (e->key.keysym.sym != SDLK_AC_BACK && sc != SDL_SCANCODE_VOLUMEUP && sc != SDL_SCANCODE_VOLUMEDOWN) {
        if (!g_keyboard) build();
        g_keyboard = true; g_keys = true; }
      if (back) { if (g_mode == M_PAGE) return 0; if (!e->key.repeat) act(A_BACK); return 1; }   // (on a page: the host closes)
      if (e->key.keysym.sym == SDLK_F1) return 0;
      if (g_mode == M_CAPTURE) { if (g_dev == 1 && !e->key.repeat && sc) bindTo(sc); return 1; }
      switch (sc) {
        case SDL_SCANCODE_UP: act(A_UP); break;
        case SDL_SCANCODE_DOWN: act(A_DOWN); break;
        case SDL_SCANCODE_LEFT: act(A_LEFT); break;
        case SDL_SCANCODE_RIGHT: act(A_RIGHT); break;
        case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE: if (!e->key.repeat) act(A_OK); break;
        case SDL_SCANCODE_BACKSPACE: case SDL_SCANCODE_DELETE: if (!e->key.repeat) act(A_CLEAR); break;
        case SDL_SCANCODE_S: if (!e->key.repeat) act(A_SAVE); break;
        case SDL_SCANCODE_TAB: act(e->key.keysym.mod & KMOD_SHIFT ? A_PREV : A_NEXT); break;
        case SDL_SCANCODE_PAGEUP: act(A_PREV); break;
        case SDL_SCANCODE_PAGEDOWN: act(A_NEXT); break;
        default: break;
      }
      return 1; }
    case SDL_CONTROLLERBUTTONDOWN: {
      if (e->cbutton.button == SDL_CONTROLLER_BUTTON_GUIDE) return 0;
      const int c = CtPadCode(e->cbutton.button);
      g_keys = false;
      if (g_mode == M_CAPTURE) {
        g_capPrev |= 1u << c;
        if (g_dev == 0) bindTo(c); else if (c == CtPadLettered('B')) act(A_BACK);
        return 1; }
      int pair[2]; CtPadMenuPair(pair);                    // the two that opened it close it
      if ((c == pair[0] && (CtPadLive() & (1u << pair[1]))) || (c == pair[1] && (CtPadLive() & (1u << pair[0])))) { g_ch |= CT_OVL_CLOSE; return 1; }
      if (c == CtPadLettered('A')) act(A_OK);
      else if (c == CtPadLettered('B')) act(A_BACK);
      else if (c == CtPadLettered('Y')) act(A_CLEAR);
      else if (c == CtPadLettered('X')) act(A_SAVE);
      else if (c == SDL_CONTROLLER_BUTTON_LEFTSHOULDER) act(A_PREV);
      else if (c == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) act(A_NEXT);
      return 1; }
    case SDL_MOUSEWHEEL:
      if (g_mode == M_PAGE) { g_scrollTo[g_tab] -= (float)e->wheel.y * 88; g_follow = false; }
      return 1;
    case SDL_MOUSEBUTTONDOWN: {
      if (e->button.button != SDL_BUTTON_LEFT) return 1;
      const float x = (float)e->button.x / V.u, y = (float)e->button.y / V.u;
      const Hit* q = hitAt(x, y);
      if (e->button.which != SDL_TOUCH_MOUSEID) g_keys = true;
      g_ptr.down = true; g_ptr.moved = false; g_ptr.x = x; g_ptr.y = y; g_ptr.scroll = g_scrollTo[g_tab]; g_ptr.slider = 0;
      if (q && q->k == H_SLIDER) { g_sel[g_tab] = q->id; g_ptr.slider = q->id; sliderAt(q->id, x); }
      return 1; }
    case SDL_MOUSEMOTION: {
      if (!g_ptr.down) return 1;
      const float x = (float)e->motion.x / V.u, y = (float)e->motion.y / V.u;
      if (g_ptr.slider) { sliderAt(g_ptr.slider, x); return 1; }
      if (fabsf(y - g_ptr.y) > 14 || fabsf(x - g_ptr.x) > 14) g_ptr.moved = true;
      if (g_ptr.moved && g_mode == M_PAGE) { g_scrollTo[g_tab] = g_scroll[g_tab] = g_ptr.scroll - (y - g_ptr.y); g_follow = false; }
      return 1; }
    case SDL_MOUSEBUTTONUP: {
      if (e->button.button != SDL_BUTTON_LEFT || !g_ptr.down) return 1;
      g_ptr.down = false;
      if (!g_ptr.moved && !g_ptr.slider) { const Hit* q = hitAt(g_ptr.x, g_ptr.y); if (q) { const Hit h = *q; tap(&h); } }
      return 1; }
    default: return 0;
  }
}

static void poll(SDL_GameController* pad) {                // the d-pad and the left stick, with repeat; a trigger as a new binding
  const uint32_t live = CtPadLive();
  int d = -1;
  if (live & (1u << SDL_CONTROLLER_BUTTON_DPAD_UP)) d = A_UP;
  else if (live & (1u << SDL_CONTROLLER_BUTTON_DPAD_DOWN)) d = A_DOWN;
  else if (live & (1u << SDL_CONTROLLER_BUTTON_DPAD_LEFT)) d = A_LEFT;
  else if (live & (1u << SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) d = A_RIGHT;
  else if (pad) {
    const int x = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX), y = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY);
    if (abs(y) > 18000 && abs(y) >= abs(x)) d = y < 0 ? A_UP : A_DOWN; else if (abs(x) > 18000) d = x < 0 ? A_LEFT : A_RIGHT;
  }
  const Uint32 now = menuNowMs();
  if (g_mode == M_CAPTURE) {
    const uint32_t fresh = live & ~g_capPrev; g_capPrev = live;
    g_dirHeld = -2;                                        // (the button just bound does not move the list)
    if (g_dev == 0 && (fresh & (1u << CT_PAD_L2))) bindTo(CT_PAD_L2);
    else if (g_dev == 0 && (fresh & (1u << CT_PAD_R2))) bindTo(CT_PAD_R2);
    else if ((Sint32)(now - g_capEnd) >= 0) g_mode = M_PAGE;
    return;
  }
  if (d < 0) { g_dirHeld = -1; return; }
  if (g_dirHeld == -2) return;
  g_keys = false;
  if (d != g_dirHeld) { g_dirHeld = d; g_dirNext = now + 380; act(d); }
  else if ((Sint32)(now - g_dirNext) >= 0) { g_dirNext = now + 85; act(d); }
}

// ---- help ----
// Paragraphs: '-' = a value's line, '~' = a smaller one.
static const char* helpOf(const Row* r, const char** title) {
  const CtSettings* s = CtSettingsGet();
  *title = r->label;
  switch (r->id) {
    case R_WIDE:
      switch (s->widescreen) {
        case CT_WIDE_OFF: return "Shows more of the scene at the sides. Menus and text boxes stay centered.\n-*Off:* the original SNES picture.\n~Choices: Off, 16:9, 16:10, 21:9, Fill screen.";
        case CT_WIDE_DISPLAY: return "Shows more of the scene at the sides. Menus and text boxes stay centered.\n-*Fill screen:* fills your whole screen using integer scaling. Scaling and Aspect ratio are not used.\n~Rooms smaller than the screen have black borders.";
        default: return "Shows more of the scene at the sides. Menus and text boxes stay centered.\n~Rooms smaller than the picture have black borders. Fill screen matches your screen\xE2\x80\x99s exact shape."; }
    case R_SCALE: return r->off ? "Sets how the picture fits the screen.\n~Not used when Widescreen is set to Fill screen."
      : s->scaleMode == CT_SCALE_INTEGER ? "Sets how the picture fits the screen.\n-*Integer:* scales by whole numbers so every pixel is the same size. Leaves a black border on most screens."
      : s->scaleMode == CT_SCALE_STRETCH ? "Sets how the picture fits the screen.\n-*Stretch:* fills the screen and ignores the aspect ratio."
      : s->scaleMode == CT_SCALE_OVERSCAN ? "Sets how the picture fits the screen.\n-*Integer overscan:* fills the screen\xE2\x80\x99s height at a whole-number scale and crops the unused lines at the top and bottom.\n~Works like Integer when it would have to crop more than that, such as at 720p."
      : "Sets how the picture fits the screen.\n-*Fit:* as large as possible without changing the aspect ratio.";
    case R_ASPECT: return r->off ? "Sets the shape of the picture.\n~Not used when Widescreen is set to Fill screen."
      : "Sets the shape of the picture.\n-*8:7 (SNES):* square pixels.\n-*4:3 (TV):* slightly wider, as on a CRT TV.";
    case R_FILTER: return "Sets how pixels are scaled up.\n-*Sharp:* hard pixel edges.\n-*Smooth:* blends pixels for a softer picture.";
    case R_EDGES: return r->off ? "Sets what appears above and below rooms shorter than the screen.\n~Requires Widescreen set to Fill screen."
      : "Sets what appears above and below rooms shorter than the screen.\n-*Extend sky:* continues a sky or star background. Other rooms get black borders.\n-*Black:* always black borders.";
    case R_SCENE: return r->off ? "Fixes scenes that look wrong in widescreen.\n~Requires Widescreen."
      : "Fixes scenes that look wrong in widescreen, such as one that shows three moons instead of one.";
    case R_BOTTOM: return "Shows the bottom 13 lines of the picture, which the SNES leaves black in the field and in battle. Text boxes move down to match.";
    case R_MOTION: return r->off ? "Adds in-between frames for smoother movement on screens above 60 Hz.\n~Not used here: this screen runs at 60 Hz."
      : handheld() == DEV_ODIN && !screen60() ? "Adds in-between frames for smoother movement on the Odin\xE2\x80\x99s 120 Hz screen. The game still runs at 60 FPS.\n-*On:* adds one frame (about 16 ms) of input lag.\n~Not used while the game speed is above 1x."
      : "Adds in-between frames for smoother movement on screens above 60 Hz. The game still runs at 60 FPS.\n-*On:* adds one frame (about 16 ms) of input lag.\n~Not used while the game speed is above 1x.";
    case R_RES: return "Renders the field at a higher resolution so characters and the camera move more smoothly. Higher values use more power.\n~Frame interpolation uses 4x when this is set to 1x.";
    case R_VSYNC: return "Syncs frames to the screen\xE2\x80\x99s refresh rate to prevent tearing.\n-*Off:* less input lag, but the picture can tear.";
    case R_FULL: return "Fills the screen instead of running in a window.";
    case R_WINDOW: return r->off ? "Sets the window size.\n~Not used in fullscreen."
      : "Sets the window size as a multiple of the SNES resolution.";
    case R_BACKEND: return "Sets the graphics API used to draw the game.\n~Applies after a restart.";
    case R_DRIVER: return r->off ? "Sets the graphics driver SDL uses.\n~Requires Renderer set to SDL."
      : "Sets the graphics driver SDL uses. Automatic works for most computers.\n~Applies after a restart.";
    case R_ART: {
      static char b[700]; char st[256] = "", sc[256] = "";
      if (r->off) { snprintf(b, sizeof b, "Replaces characters and scenery with pictures from an art pack.\n~No art packs found. Put one in a folder named packs, next to ct_settings.ini.%s%s", g_packNote[0] ? "\n~" : "", g_packNote); return b; }
      if (s->artPack[0]) { CtArtPackStatus(st, sizeof st); CtMapArtStatus(sc, sizeof sc); }
      snprintf(b, sizeof b, "Replaces characters and scenery with pictures from an art pack. Anything the pack doesn\xE2\x80\x99t include keeps the original art.%s%s%s%s", st[0] ? "\n~" : "", st, sc[0] ? "\n~" : "", sc);
      return b; }
    case R_EXPORT: {
      static char b[400];
      snprintf(b, sizeof b, "Saves the party\xE2\x80\x99s field artwork to packs/original at 4x size, as a starting point for your own art pack. Existing pictures are kept.%s%s", g_packWrote[0] ? "\n-" : "", g_packWrote);
      return b; }
    case R_EXPORT_MAP: {
      static char b[400];
      snprintf(b, sizeof b, "Saves the scenery of every place and battle to packs/original at 4x size, as a starting point for your own art pack. Existing pictures are kept.\n~Writes 202 pictures (30 MB). The game stops for a moment.%s%s", g_packWrote[0] ? "\n-" : "", g_packWrote);
      return b; }
    case R_SPRITES: return "Draws every sprite in full. The SNES can only draw 32 sprites on a line, so parts of large enemies and effects flicker or go missing.";
    case R_BATTLE: return "Sets the game speed in battle. [slow] and [fast] also change it during a battle.\n-*Above 1x:* music and sound effects speed up without changing pitch, and the play clock runs faster.\n~Menus, shops and the motorcycle race stay at 1x.\n~Separate from the game\xE2\x80\x99s Battle Speed setting.";
    case R_FIELD: return "Sets the game speed outside battle, including cutscenes and the world map. [slow] and [fast] also change it while you play.\n-*Above 1x:* music and sound effects speed up without changing pitch, and the play clock runs faster.\n~Menus, shops and the motorcycle race stay at 1x.";
    case R_XP: return "Multiplies the XP you get for winning a battle. Tech Points stay the same.\n~Party members who aren\xE2\x80\x99t in the battle get their usual share of the higher amount.";
    case R_MONEY: return "Multiplies the money you get for winning a battle. Money from chests and sales stays the same.";
    case R_VOLUME: return "Sets the volume of music and sound effects.";
    case R_AUTOSAVE: return "Saves to the Autosave slot while you control your party. Your five slots are never touched.";
    case R_MUTE: return "Turns off all sound.";
    case R_VOICES: return "Keeps the whole song playing during sound effects. On the SNES, a sound effect cuts out part of the music, such as the bass, until it ends.";
    case R_SYNC: return "Sets whether to keep the SNES\xE2\x80\x99s loading pauses.\n-*Original:* keeps every pause, as on the SNES.\n-*Fast:* skips the black screens after rooms and menus load and the pauses while music loads. Battles start and end sooner.\n~The play clock counts less time with Fast.";
    case R_INSTANT: return r->off ? "Loads new music without pausing the game.\n~Always on when SNES timing is set to Fast."
      : "Loads new music without pausing the game. Scenes that change the music start up to 0.6 seconds sooner.";
    case R_DEVICE: return "Sets which controls are shown below, controller or keyboard.";
    case R_OPENER:
      if (s->menuCombo == CT_MENU_STICKS)
        return handheldForm() ? "Press [L3] and [R3] together (click both sticks) to open this menu.\n~Other choice: [Start] + [Select]. The Back button always opens it too."
                          : "Press [L3] and [R3] together (click both sticks) to open this menu.\n~Other choice: [Start] + [Select]. F1 always opens it too.";
      return handheldForm() ? "Press [Start] and [Select] together to open this menu. Each button still works in the game on its own.\n~Other choice: [L3] + [R3]. The Back button always opens it too."
                        : "Press [Start] and [Select] together to open this menu. Each button still works in the game on its own.\n~Other choice: [L3] + [R3]. F1 always opens it too.";
    case R_LETTERS:
      if (handheld() == DEV_RP5 && s->padLetters != CT_LETTERS_A_BOTTOM)
        return s->padLetters == CT_LETTERS_SWAPPED
          ? "Match this to Controller style in the Retroid\xE2\x80\x99s settings.\n-*Nintendo (swapped):* for the Xbox controller style.\n~If A and B are reversed, choose Nintendo."
          : "Match this to Controller style in the Retroid\xE2\x80\x99s settings.\n-*Nintendo:* for the Retro controller style.\n~If A and B are reversed, choose Nintendo (swapped).";
      return s->padLetters == CT_LETTERS_SWAPPED ? "Match this to the A button on your controller.\n-*Nintendo (swapped):* A is on the right, but the controller reports it as B. Use this with the Odin\xE2\x80\x99s Xbox controller style.\n~If A and B are reversed, try another layout."
      : s->padLetters == CT_LETTERS_A_RIGHT ? "Match this to the A button on your controller.\n-*Nintendo:* A is on the right, as on the SNES and the Odin.\n~If A and B are reversed, choose Nintendo (swapped)."
      : "Match this to the A button on your controller.\n-*Xbox:* A is at the bottom.\n~If A and B are reversed, try another layout.";
    case R_STICK: return "Moves your party with the left stick as well as the d-pad.";
    case R_ERASE: return "Lets you erase a save from the game\xE2\x80\x99s Load screen: point at the save and hold [Select] and [Start] for one second. The game asks first.\n-*Off:* only a second controller can do it, as on the SNES.\n~While this is on, those buttons don\xE2\x80\x99t open this menu when the hand points at a save.";
    case R_RESET: return "Resets all controller and keyboard bindings to their defaults. Other settings are kept.";
    case R_TOUCH: return "Shows an on-screen d-pad and buttons.\n-*On:* they appear when you touch the screen and hide when you use a controller.\n~This menu works by touch either way.";
    case R_TOUCH_OP: return r->off ? "Sets the opacity of the touch controls. Lower is more transparent.\n~Requires Touch controls."
      : "Sets the opacity of the touch controls. Lower is more transparent.";
    case R_TOUCH_SIZE: return r->off ? "Sets the size of the touch controls.\n~Requires Touch controls."
      : "Sets the size of the touch controls.";
    case R_SHOW: return "Shows a small SNES controller on screen that lights up the buttons you press.\n~Hidden while the touch controls are on screen.";
    case R_POS: return r->off ? "Sets which corner the input display appears in.\n~Requires Input display."
      : "Sets which corner the input display appears in.";
    case R_SIZE: return r->off ? "Sets the size of the input display.\n~Requires Input display."
      : "Sets the size of the input display.";
    case R_OPACITY: return r->off ? "Sets the opacity of the input display. Lower is more transparent.\n~Requires Input display."
      : "Sets the opacity of the input display. Lower is more transparent.";
    case R_BACK: return "Closes this menu. Your settings are saved.";
    case R_RESTORE: return "Resets all settings and controls in this menu to their defaults. Your saves are kept.";
    case R_QUIT: return "Closes the game. Progress since your last save will be lost.";
    default: break;
  }
  if (r->t != SLOT) return "";
  static char b[400];
  const bool save = CtStateAllowed(CT_STATE_SAVE), load = CtStateAllowed(CT_STATE_LOAD);
  static const char* const when = "~You can\xE2\x80\x99t save right now. [save] saves here while you control your party, but not in battle, in game menus or during scenes.";
  const bool own = r->id - R_SLOT == CT_STATE_AUTO;        // the autosave's: the player doesn't save to it
  const CtStateInfo* i = CtStateSlot(r->id - R_SLOT);
  if (!i && own) return CtSettingsGet()->autoSave > 0 ? "Empty. The game saves here on its own as you play.\n~To save yourself, choose Slot 1 to 5 and press [save]." : "Empty. Turn on Save automatically to use it.\n~To save yourself, choose Slot 1 to 5 and press [save].";
  if (!i) return save ? "Empty. Press [save] to save your exact place here.\n~Save states are separate from the game\xE2\x80\x99s own save files." : (snprintf(b, sizeof b, "Empty.\n%s", when), b);
  snprintf(b, sizeof b, "%s\n-%s\n-Level %d, %d:%02d played, %u G\n%s", i->chapter, i->era, i->level, i->hours, i->minutes, (unsigned)i->gold,
           own && load ? "~The game saves here on its own as you play. To save yourself, choose Slot 1 to 5 and press [save]." : save ? "~Save states are separate from the game\xE2\x80\x99s own save files." : load ? when : "~You can\xE2\x80\x99t save or load right now. Close the game menu or wait for the scene to change.");
  return b;
}
static void slotTime(const CtStateInfo* i, char* b, size_t n) {
  const time_t t = (time_t)i->when; const struct tm* l = localtime(&t);
  static const char* const mon[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
  if (!l) { snprintf(b, n, "Saved"); return; }
  snprintf(b, n, "%s %d, %d:%02d %s", mon[l->tm_mon], l->tm_mday, l->tm_hour % 12 ? l->tm_hour % 12 : 12, l->tm_min, l->tm_hour < 12 ? "AM" : "PM");
}
// The slot's picture, drawn as boxes, one for each run of a colour: it needs no texture, which each backend makes its own way.
static void slotPicture(const CtStateInfo* i, float x, float y, float w, float h) {
  const float kx = w / i->picW, ky = h / i->picH;
  rect(x, y, w, h, HEX(0x000000));
  for (int r = 0; r < i->picH; r++) {
    const float y0 = floorf((y + (float)r * ky) * V.u), y1 = floorf((y + (float)(r + 1) * ky) * V.u);
    const uint8_t* p = i->pic + (size_t)r * i->picW * 3;
    for (int c = 0, e; c < i->picW; c = e) {
      for (e = c + 1; e < i->picW && !memcmp(p + e * 3, p + c * 3, 3); ) e++;
      D->AddRectFilled(ImVec2(floorf((x + (float)c * kx) * V.u), y0), ImVec2(floorf((x + (float)e * kx) * V.u), y1), IM_COL32(p[c * 3], p[c * 3 + 1], p[c * 3 + 2], 255));
    }
  }
  edge(x, y, w, h, HEX(0xa88140), 2);
}
static float paragraphs(float x, float y, float w, float s, const char* t, bool draw, int most) {
  float h = 0;
  for (int n = 0; *t && n < most; n++) {
    const char* e = strchr(t, '\n');
    char b[400]; snprintf(b, sizeof b, "%.*s", e ? (int)(e - t) : (int)strlen(t), t);
    if (n) h += s * .5f;
    if (*b == '-') {
      if (draw) { const float cx = x + 13, cy = y + h + s * .66f; D->AddQuadFilled(P(cx - 10, cy), P(cx, cy - 10), P(cx + 10, cy), P(cx, cy + 10), GOLDHI); }
      h += flow(x + 36, y + h, w - 36, s, INK, b + 1, draw);
    } else if (*b == '~') h += flow(x, y + h, w, s * .88f, SOFT, b + 1, draw);
    else h += flow(x, y + h, w, s, INK, b, draw);
    if (!e) break;
    t = e + 1;
  }
  return h;
}

// ---- drawing the page ----
static void panel(float x, float y, float w, float h) {
  rect(x - 14, y - 14, w + 28, h + 28, IM_COL32(0, 0, 0, 30)); rect(x - 6, y - 6, w + 12, h + 12, IM_COL32(0, 0, 0, 64));
  grad(x, y, w, h, BOX1, BOX2);
  edge(x - 3, y - 3, w + 6, h + 6, HEX(0x100706), 3); edge(x, y, w, h, FRAME, 3); edge(x + 3, y + 3, w - 6, h - 6, FRAME2, 2);
}
static void focusRing(float x, float y, float w, float h) {
  edge(x - 12, y - 12, w + 24, h + 24, IM_COL32(255, 255, 255, 26), 5); edge(x - 7, y - 7, w + 14, h + 14, IM_COL32(255, 255, 255, 56), 4);
  edge(x - 3, y - 3, w + 6, h + 6, WHITE, 5);
}
static void bar(float x, float y, float w, float h, bool sel) {   // a full-width button
  if (sel) { grad(x, y, w, h, GOLDHI, GOLD); focusRing(x, y, w, h); }
  else { grad(x, y, w, h, NAME1, NAME2); edge(x, y, w, h, EDGE, 2); }
}
static float rowPitch(const Row* r) { return r->t == HEAD ? 54.f : 88.f; }

static void drawRow(const Row* r, float x, float y, float w, bool sel, const CtMenuHost* h) {
  const float S = V.compact ? 30.f : 35.f, H = 80, mid = y + H / 2;
  if (r->t == HEAD) {
    const float tw = textW(TITLE, 32, r->label);
    text(TITLE, 32, x, y + 27, GOLDHI, r->label); gradX(x + tw + 16, y + 26, w - tw - 16, 2, HEX(0x8a7440), fade(HEX(0x8a7440), 0)); return; }
  if (r->t == BUTTON) { bar(x, y, w, H, sel); textC(sel ? BOLD : BODY, S, x + w / 2, mid, sel ? GOLDINK : INK, r->label); hit(x, y, w, H, H_PRESS, r->id); return; }
  if (r->t == INFO) {
    text(BODY, S * .9f, x + 4, mid, SOFT, r->label);
    const char* v = r->id == R_PAD ? (h->padName[0] ? h->padName : "None connected") : r->id == R_VERSION ? CT_VERSION : h->drawnWith;
    char b[64]; snprintf(b, sizeof b, "%.44s", v);
    text(BODY, S * .9f, x + w - 4 - textW(BODY, S * .9f, b), mid, INK, b); line(x, y + H, x + w, y + H, FRAME2, 2); return; }
  const float nw = floorf(w * .55f), vx = x + nw, vw = w - nw;
  // the name
  if (r->off) rect(x, y, nw, H, OFFBG); else if (sel) grad(x, y, nw, H, SEL1, SEL2); else grad(x, y, nw, H, NAME1, NAME2);
  edge(x, y, nw + 2, H, EDGE, 2);
  if (sel) rect(x + 2, y + 2, 8, H - 4, GOLDHI);
  const ImU32 nc = r->off ? DIM : sel ? WHITE : INK;
  hit(x, y, nw, H, H_ROW, r->id);
  if (r->t == BIND && r->id != R_SLOWER && r->id != R_FASTER) {
    const int b = btnOf(r->id);
    float gx = x + 26;
    if (b <= CT_BTN_RIGHT) { disc(gx + 28, mid, 28, DARK); ring(gx + 28, mid, 28, HEX(0xa88140), 2); tri(gx + 28, mid, 12, b, WHITE); gx += 56; }
    else gx += glyph(gx, mid, 54, CtSettingsButtonName(b), DARK, WHITE, HEX(0xa88140));
    text(BODY, S * .86f, gx + 16, mid, sel ? WHITE : SOFT, r->label);
  } else text(sel ? BOLD : BODY, S, x + 26, mid, nc, r->label);
  // the value
  rect(vx, y, vw, H, CELL); edge(vx, y, vw, H, EDGE, 2);
  if (sel) focusRing(vx, y, vw, H);
  const float fx = vx + 6, fy = y + 6, fw = vw - 12, fh = H - 12;
  const ImU32 vc = r->off ? DIM : sel ? GOLDINK : INK;
  const int vf = sel ? BOLD : BODY;
  if (r->t == SLOT) {
    const CtStateInfo* i = CtStateSlot(r->id - R_SLOT);
    char b[48]; if (i) slotTime(i, b, sizeof b); else snprintf(b, sizeof b, "Empty");
    if (sel) grad(fx, fy, fw, fh, GOLDHI, GOLD);
    textC(vf, S, vx + vw / 2, mid, i || sel ? vc : DIM, b); hit(vx, y, vw, H, H_PRESS, r->id); return; }
  if (r->t == SEG) {
    float tot = 0, wd[8];
    for (int i = 0; i < r->n; i++) { wd[i] = textW(BOLD, S, r->names[i]) + 12; tot += wd[i]; }
    const float sc = tot > fw ? fw / tot : 1, pad = tot > fw ? 0 : (fw - tot) / (float)r->n, eq = fw / (float)r->n;
    bool even = true; for (int i = 0; i < r->n; i++) if (wd[i] > eq) even = false;
    float cx = fx; const int cur = optionOf(r);
    for (int i = 0; i < r->n; i++) {
      const float cw = even ? eq : wd[i] * sc + pad;
      if (i == cur) { if (sel && !r->off) grad(cx, fy, cw, fh, GOLDHI, GOLD); else rect(cx, fy, cw, fh, r->off ? OFFBG : SEGON); }
      textC(i == cur ? BOLD : BODY, S * sc, cx + cw / 2, mid, r->off ? DIM : i == cur ? (sel ? GOLDINK : WHITE) : DIM, r->names[i]);
      if (!r->off) hit(cx, y, cw, H, H_OPTION, r->id, i); else hit(cx, y, cw, H, H_ROW, r->id);
      cx += cw;
    }
    return;
  }
  const bool listening = r->t == BIND && g_mode == M_CAPTURE && g_capId == r->id;
  if (listening) rect(fx, fy, fw, fh, GATE); else if (sel) { if (r->off) rect(fx, fy, fw, fh, OFFBG); else grad(fx, fy, fw, fh, GOLDHI, GOLD); }
  if (r->t == BIND) {
    hit(vx, y, vw, H, H_PRESS, r->id);
    if (listening) { textC(BOLD, S, vx + vw / 2, mid, WHITE, g_dev ? "Press a key" : "Press a button"); return; }
    const char* l = bindLabel(r->id, g_dev);
    if (!strcmp(l, "None")) { textC(vf, S, vx + vw / 2, mid, sel ? GOLDINK : DIM, l); return; }
    const float gw = glyphW(l, 50);
    glyph(vx + (vw - gw) / 2, mid, 50, l, sel ? GOLDINK : INK, sel ? HEX(0xffe9b4) : HEX(0x21140f));
    return;
  }
  char num[16]; const char* v = num;
  if (r->t == SLIDE) snprintf(num, sizeof num, "%d%%", *r->p); else v = r->names[optionOf(r)];
  textC(vf, S, vx + vw / 2, r->t == SLIDE && !r->off ? mid - 7 : mid, sel && r->off ? DIM : vc, v);
  if (r->off) { hit(vx, y, vw, H, H_ROW, r->id); return; }
  tri(fx + 23, mid, 9, 2, fade(vc, .8f)); tri(fx + fw - 23, mid, 9, 3, fade(vc, .8f));
  if (r->t == SLIDE) {
    const float t = (float)(*r->p - r->vals[0]) / (float)(r->vals[1] - r->vals[0]), x0 = vx + 44, tw = vw - 88, ty = y + H - 14;
    const ImU32 c = sel ? GOLDINK : HEX(0xc9a862);
    rect(x0, ty - 3, tw, 6, sel ? fade(GOLDINK, .35f) : IM_COL32(255, 255, 255, 56), 3); rect(x0, ty - 3, tw * t, 6, c, 3);
    const float kx = x0 + tw * t; D->AddQuadFilled(P(kx - 13, ty), P(kx, ty - 13), P(kx + 13, ty), P(kx, ty + 13), c);
    hit(vx, y, 44, H, H_STEP, r->id, -1); hit(vx + vw - 44, y, 44, H, H_STEP, r->id, 1);
    Hit q = { vx, y, vw, H, H_SLIDER, r->id, 0 };          // under the two arrows
    if (g_hits < 96) { g_hit[g_hits] = g_hit[g_hits - 2]; g_hit[g_hits - 2] = q; g_hits++; }
  } else { hit(vx, y, vw / 2, H, H_STEP, r->id, -1); hit(vx + vw / 2, y, vw / 2, H, H_STEP, r->id, 1); }
}

static void dial(float cx, float cy, int on) {
  static const char* const v[5] = { "1x", "1.5x", "2x", "3x", "4x" };
  const float rad = .01745329f;
  D->PathArcTo(P(cx, cy), 140 * V.u, -200 * rad, 20 * rad, 48); D->PathStroke(FRAME, 0, fmaxf(1.f, 5 * V.u));
  for (int i = 0; i < 5; i++) { const float a = (-200.f + (float)i * 55) * rad;
    line(cx + cosf(a) * 112, cy + sinf(a) * 112, cx + cosf(a) * 130, cy + sinf(a) * 130, i == on ? GOLDHI : FRAME, 8);
    textC(BOLD, 34, cx + cosf(a) * 194, cy + sinf(a) * 194, i == on ? GOLDHI : SOFT, v[i]); }
  gear(cx, cy, 46, 12, FRAME);
  const float a = (-200.f + (float)on * 55) * rad;
  line(cx, cy, cx + cosf(a) * 104, cy + sinf(a) * 104, GOLDHI, 11); disc(cx, cy, 13, GOLDHI);
}

static uint32_t padBits(uint32_t codes) {                  // the game's buttons these controller buttons press
  const CtSettings* s = CtSettingsGet(); uint32_t m = 0;
  for (int b = 0; b < CT_BTN_COUNT; b++) if (s->pad[b] >= 0 && (codes & (1u << s->pad[b]))) m |= 1u << b;
  return m; }
static void helpPanel(const Row* r, const CtMenuHost* h) {
  const float x = 1175, w = fminf(V.W - 39, 1175 + 706) - x, ix = x + 40, iw = w - 80, y = 149;
  const char* title; const char* t = helpOf(r, &title);
  char tb[64]; float art = 0;
  const bool bind = r->t == BIND, cap = g_mode == M_CAPTURE, conf = g_mode == M_CONFLICT;
  const bool speed = r->id == R_BATTLE || r->id == R_FIELD || r->id == R_XP || r->id == R_MONEY;
  const CtStateInfo* st = r->t == SLOT ? CtStateSlot(r->id - R_SLOT) : NULL;
  float stw = iw, sth = st && st->picW ? iw * st->picH / st->picW : 0;
  if (sth > 380) { stw *= 380 / sth; sth = 380; }
  const bool pre = r->id >= R_SHOW && r->id <= R_OPACITY && !r->off;
  if (bind) {
    if (cap || conf) snprintf(tb, sizeof tb, "New %s for %s", g_dev ? "key" : "button", bindName(r->id));
    else if (r->id == R_SLOWER || r->id == R_FASTER) snprintf(tb, sizeof tb, "%s", r->label);
    else if (btnOf(r->id) <= CT_BTN_RIGHT) snprintf(tb, sizeof tb, "%s", r->label);
    else snprintf(tb, sizeof tb, "%s: %s", bindName(r->id), r->label);
    title = tb;
    t = cap ? (g_dev ? "Press any key." : handheldForm() ? handheld() == DEV_RP5 ? "Press any button on the Retroid." : "Press any button on the Odin." : "Press any controller button.") : conf ? ""
      : r->id == R_SLOWER ? "Lowers the game speed one step. In battle it changes Battle speed, elsewhere Field speed.\n~Press [ok] or tap the row to rebind. [clear] removes the binding."
      : r->id == R_FASTER ? "Raises the game speed one step. In battle it changes Battle speed, elsewhere Field speed.\n~Press [ok] or tap the row to rebind. [clear] removes the binding."
      : g_dev ? "Press [ok] or click the row, then press a key.\n~The arrow keys, Enter and Esc always work in this menu."
      : "Press [ok] or tap the row, then press a button.\n~The d-pad, [A] and [B] always work in this menu.";
  }
  const bool device = (bind && !cap && !g_dev) || r->id == R_OPENER || r->id == R_LETTERS;
  const bool drawn = handheldForm();
  if (device && drawn) art = handheldHigh(iw) + 16;
  if (speed) art = 326;
  if (sth > 0) art = sth + 22;
  if (pre) art = iw * 9 / 16 + 18 + 56;
  if (cap) art = 330;
  float hh = 34 + 48 + 16 + art + 32;
  const bool artLast = pre || cap;
  hh += *t ? paragraphs(ix, 0, iw, 34, t, false, 9) : -16;
  panel(x, y, w, hh);
  text(TITLE, 44, ix, y + 34 + 24, WHITE, title);
  float cy = y + 34 + 48 + 16;
  if (!artLast) {
    if (sth > 0) slotPicture(st, ix + (iw - stw) / 2, cy, stw, sth);
    else if (speed) dial(x + w / 2, cy + 232, optionOf(r));
    else if (device && drawn) {
      uint32_t lit = 0;
      if (bind) { const int c = conf ? g_capCode : *bindSlot(r->id, 0); if (c >= 0) lit = 1u << c; }
      else if (r->id == R_OPENER) { int p[2]; CtPadMenuPair(p); lit = (1u << p[0]) | (1u << p[1]); }
      else lit = 1u << CtPadLettered('A');
      drawHandheld(ix, cy, iw, lit);
    }
    cy += art;
  }
  cy += paragraphs(ix, cy, iw, 34, t, true, 9);
  if (pre) {
    const float pw = iw, ph = iw * 9 / 16; cy += 18;
    rect(ix, cy, pw, ph, HEX(0x000000));
    if (h->picture) D->AddImage((ImTextureID)h->picture, P(ix, cy), P(ix + pw, cy + ph));
    const CtSettings* s = CtSettingsGet();
    const float k = pw / 1920 * (float)s->showPadSize / 100; float px, py; padPlace(pw, ph, k, &px, &py);
    snesPad(ix + px, cy + py, k, padBits(CtPadLive()), (float)s->showPadOpacity / 100);
    edge(ix, cy, pw, ph, HEX(0xa88140), 2);
    text(BODY, 30, ix, cy + ph + 36, SOFT, "Preview. Press a button to test it.");
  }
  if (cap) {
    const float left = fmaxf(0.f, (float)(Sint32)(g_capEnd - menuNowMs()) / 1000.f), rx = ix + 85, ry = cy + 26 + 85;
    ring(rx, ry, 74, HEX(0x432c1d), 13);
    D->PathArcTo(P(rx, ry), 74 * V.u, -1.5708f, -1.5708f + 6.2832f * left / 5, 48); D->PathStroke(GATEHI, 0, fmaxf(1.f, 13 * V.u));
    char n[8]; snprintf(n, sizeof n, "%d", (int)ceilf(left)); textC(BOLD, 70, rx, ry, WHITE, n);
    flow(ix + 202, ry - 45, iw - 202, 34, INK, "Cancels after 5 seconds.", true);
    const float by = ry + 85 + 26;
    bar(ix, by, iw, 88, false); textC(BODY, 36, ix + iw / 2, by + 44, INK, "Cancel"); hit(ix, by, iw, 88, H_CANCEL);
  }
}

static void dialog(void) {
  char title[96], textB[320], when[48], l[4][48], rt[4][64];
  for (int i = 0; i < 4; i++) l[i][0] = rt[i][0] = 0;
  const int n = answers();
  if (g_mode == M_CONFLICT) {
    char code[32], old[32];
    snprintf(code, sizeof code, "%s", g_dev ? keyLabel(g_capCode) : CtPadLabel(g_capCode));
    snprintf(old, sizeof old, "%s", bindLabel(g_capId, g_dev));
    const bool own = g_capOther == R_SLOWER || g_capOther == R_FASTER, none = !strcmp(old, "None");
    snprintf(title, sizeof title, own ? "%s is already used for %s" : "%s is already used for SNES %s", code, bindName(g_capOther));
    snprintf(textB, sizeof textB, "You chose [%s] for %s.", code, bindName(g_capId));
    snprintf(l[0], sizeof l[0], none ? "Reassign" : "Swap"); snprintf(l[1], sizeof l[1], "Cancel");
    if (none) snprintf(rt[0], sizeof rt[0], "%s will have no %s", bindName(g_capOther), g_dev ? "key" : "button");
    else snprintf(rt[0], sizeof rt[0], "%s uses [%s] %s uses [%s]", bindName(g_capId), code, bindName(g_capOther), old);
    if (!none) snprintf(rt[1], sizeof rt[1], "%s stays on [%s]", bindName(g_capId), old);
  } else if (g_mode == M_QUIT) {
    snprintf(title, sizeof title, "Quit game?"); snprintf(textB, sizeof textB, "Progress since your last save will be lost.");
    snprintf(l[0], sizeof l[0], "Quit"); snprintf(l[1], sizeof l[1], "Cancel");
  } else if ((g_mode == M_LOAD || g_mode == M_OVER) && CtStateSlot(g_slot)) {
    const CtStateInfo* s = CtStateSlot(g_slot); const bool load = g_mode == M_LOAD;
    slotTime(s, when, sizeof when);
    if (g_slot == CT_STATE_AUTO) snprintf(title, sizeof title, "Load the autosave?");
    else snprintf(title, sizeof title, load ? "Load slot %d?" : "Save over slot %d?", g_slot + 1);
    snprintf(textB, sizeof textB, load ? "%s, saved %s. Progress since your last save will be lost." : "%s, saved %s, will be replaced.", s->chapter, when);
    snprintf(l[0], sizeof l[0], load ? "Load" : "Save over"); snprintf(l[1], sizeof l[1], "Cancel");
  } else if (g_mode == M_DELETE) {
    if (g_slot == CT_STATE_AUTO) snprintf(title, sizeof title, "Delete the autosave?"); else snprintf(title, sizeof title, "Delete slot %d?", g_slot + 1); snprintf(textB, sizeof textB, "This save state can\xE2\x80\x99t be recovered.");
    snprintf(l[0], sizeof l[0], "Delete"); snprintf(l[1], sizeof l[1], "Cancel");
  } else {
    snprintf(title, sizeof title, "Reset all settings?"); snprintf(textB, sizeof textB, "All settings and controls return to their defaults. Your saves are kept.");
    snprintf(l[0], sizeof l[0], "Reset"); snprintf(l[1], sizeof l[1], "Cancel");
  }
  g_hits = 0;
  rect(0, 0, V.W, V.H, IM_COL32(10, 4, 4, 140));
  const float w = fminf(1060.f, V.W - 60), iw = w - 104, S = V.compact ? 30.f : 36.f;
  const float th = flow(0, 0, iw, S, INK, textB, false), h = 44 + 54 + 14 + th + 10 + (float)n * 114 + 40, x = (V.W - w) / 2, y = (V.H - h) / 2, ix = x + 52;
  panel(x, y, w, h);
  text(TITLE, V.compact ? 40.f : 50.f, ix, y + 44 + 27, WHITE, title);
  flow(ix, y + 112, iw, S, INK, textB, true);
  float by = y + 112 + th + 28;
  for (int i = 0; i < n; i++, by += 114) {
    const bool sel = i == g_choice;
    bar(ix, by, iw, 96, sel);
    text(sel ? BOLD : BODY, S, ix + 32, by + 48, sel ? GOLDINK : INK, l[i]);
    float rw = 0;                                          // the line at the right, measured then drawn
    for (int go = 0; go < 2 && rt[i][0]; go++) {
      float cx = go ? ix + iw - 32 - rw : 0; const float cx0 = cx, s2 = S * .86f;
      for (const char* p = rt[i]; *p; ) {
        if (*p == '[') { const char* q = strchr(p, ']'); char b[32]; snprintf(b, sizeof b, "%.*s", (int)(q - p - 1), p + 1);
          if (go) glyph(cx, by + 48, 50, b, sel ? GOLDINK : INK, sel ? HEX(0xffe9b4) : HEX(0x21140f));
          cx += glyphW(b, 50); p = q + 1; continue; }
        const char* q = strchr(p, '['); if (!q) q = p + strlen(p);
        if (go) text(BODY, s2, cx, by + 48, sel ? GOLDINK : SOFT, p, q);
        cx += textW(BODY, s2, p, q); p = q;
      }
      rw = cx - cx0;
    }
    hit(ix, by, iw, 96, H_ANSWER, 0, i);
  }
}

static const ImU32 OFFINK = HEX(0x8f7f69), OFFKEY = HEX(0x8f7f69);   // a prompt that can't be done now
static float prompts(const Row* r) {                       // right to left along the bottom; returns the strip's height
  struct Pr { const char* t; const char* g[2]; int pad; int slot; bool off; } p[7]; int n = 0;   // slot: what it does to the slot, + 1; off: not now
  const char* ok = g_keys ? "Enter" : "A", * back = g_keys ? "Esc" : "B";
  auto put = [&](const char* t, const char* a, const char* b, int pad) { Pr q = { t, { a, b }, pad, 0, false }; p[n++] = q; };
  auto putSlot = [&](const char* t, const char* a, int what) {
    const bool can = slotCan(r->id - R_SLOT, what);        // Save is always named on the player's slots, dim when it can't be done now
    if (can || (what == DO_SAVE && r->id - R_SLOT != CT_STATE_AUTO)) { put(t, a, NULL, 0); p[n - 1].off = !can; if (can) p[n - 1].slot = what + 1; } };
  if (g_mode == M_CAPTURE) put(g_dev ? "Esc cancels" : "Tap Cancel or wait 5 seconds to cancel", NULL, NULL, 0);
  else if (answers()) { put("Navigate", NULL, NULL, 1); put("Select", ok, NULL, 0); put("Cancel", back, NULL, 0); }
  else {
    put("Navigate", NULL, NULL, 1);
    if (r->t == BIND) { put("Rebind", ok, NULL, 0); put("Clear", g_keys ? "Del" : "Y", NULL, 0); }
    else if (r->t == BUTTON) put("Select", ok, NULL, 0);
    else if (r->t == SLOT) { putSlot("Save", g_keys ? "S" : "X", DO_SAVE); putSlot("Load", ok, DO_LOAD); putSlot("Delete", g_keys ? "Del" : "Y", DO_DELETE); }
    else if (!r->off) put("Change", NULL, NULL, 2);
    if (!V.compact) { if (g_keys) put("Tabs", "Tab", NULL, 0); else put("Tabs", "L1", "R1", 0); }
    put("Close", back, NULL, 0);
  }
  const float S = V.compact ? 26.f : 32.f, H = V.compact ? 66.f : 88.f, gh = V.compact ? 42.f : 50.f, gap = V.compact ? 24.f : 40.f;
  float w = 0, wd[7];
  for (int i = 0; i < n; i++) {
    wd[i] = textW(BODY, S, p[i].t);
    if (p[i].pad) wd[i] += 63;
    for (int j = 0; j < 2; j++) if (p[i].g[j]) wd[i] += 13 + glyphW(p[i].g[j], gh);
    w += wd[i] + (i ? gap : 0);
  }
  const float x0 = V.compact ? 0 : V.W - w - 76, y = V.H - H, mid = y + H / 2;
  rect(x0, y, V.W - x0, H, HEX(0x100807)); rect(x0, y, V.W - x0, 3, LINE); if (!V.compact) rect(x0, y, 3, H, LINE);
  float x = V.W - w - (V.compact ? 24 : 36);
  for (int i = 0; i < n; i++) {
    if (!answers() && g_mode == M_PAGE && !strcmp(p[i].t, "Close")) hit(x - 12, y, wd[i] + 48, H, H_CLOSE);
    if (p[i].slot && g_mode == M_PAGE) hit(x - 12, y, wd[i] + 24, H, H_SLOTDO, r->id, p[i].slot - 1);
    text(BODY, S, x, mid, p[i].off ? OFFINK : INK, p[i].t);
    float gx = x + textW(BODY, S, p[i].t) + 13;
    if (p[i].pad) dpadGlyph(gx + 25, mid, p[i].pad == 1);
    for (int j = 0; j < 2; j++) if (p[i].g[j]) gx += (p[i].off ? glyph(gx, mid, gh, p[i].g[j], OFFKEY, HEX(0x21140f)) : glyph(gx, mid, gh, p[i].g[j])) + 13;
    x += wd[i] + gap;
  }
  return H;
}

int CtMenuFrame(ImDrawList* d, const CtMenuHost* h) {
  const ImGuiIO& io = ImGui::GetIO();
  D = d; viewSet(io.DisplaySize.x, io.DisplaySize.y);
  poll(CtPadController());
  build();
  g_hits = 0;
  const int si = selected(); const Row* sr = &g_row[si];
  rect(0, 0, V.W, V.H, IM_COL32(10, 4, 4, 107));
  if (!V.compact) motif();
  // the list
  const float top = V.compact ? 84.f : 112.f, strip = V.compact ? 66.f + 150.f : 100.f;
  const float cx = V.compact ? 0 : 36.f, cw = V.compact ? V.W : 1104.f, lx = V.compact ? 28.f : 90.f, lw = V.compact ? V.W - 70 : 996.f;
  rect(cx, top, cw, V.H - top, IM_COL32(20, 11, 9, 237));
  if (!V.compact) { rect(cx, top, 3, V.H - top, LINE); rect(cx + cw - 3, top, 3, V.H - top, LINE); }
  float vy = top + 16;
  if (g_tab == T_CONTROLS && !V.compact) {
    text(BODY, 28, lx + 4, top + 32, SOFT, "Action");
    text(BODY, 28, lx + lw * .55f + 3, top + 32, SOFT, g_dev ? "Key" : "Button");
    vy = top + 58;
  }
  const float vh = V.H - strip - vy;
  float total = 20, sy = 0;
  for (int i = 0; i < g_rows; i++) { if (i == si) sy = total - 10; total += rowPitch(&g_row[i]); }
  float* s0 = &g_scroll[g_tab], * s1 = &g_scrollTo[g_tab];
  if (g_follow) {
    const float head = si > 0 && g_row[si - 1].t == HEAD ? 54.f : 0.f;   // its heading comes along
    if (sy - head < *s1) *s1 = sy - head;
    if (sy + 156 > *s1 + vh) *s1 = sy + 156 - vh;      // (clear of the fade)
  }
  const float most = fmaxf(0.f, total - vh);
  *s1 = *s1 < 0 ? 0 : *s1 > most ? most : *s1;
  *s0 += (*s1 - *s0) * .35f; if (fabsf(*s1 - *s0) < 1) *s0 = *s1;
  D->PushClipRect(P(cx, vy), P(cx + cw, vy + vh), true);
  float y = vy + 10 - *s0;
  const int before = g_hits;
  for (int pass = 0; pass < 2; pass++) {                   // the selected row last: its ring lies over its neighbours
    y = vy + 10 - *s0;
    for (int i = 0; i < g_rows; i++) {
      const float ph = rowPitch(&g_row[i]);
      if ((i == si) == (pass == 1) && y + ph > vy && y < vy + vh) drawRow(&g_row[i], lx, y, lw, i == si, h);
      y += ph;
    }
  }
  for (int i = before; i < g_hits; i++) {                  // what is scrolled out cannot be touched
    Hit* q = &g_hit[i]; const float b = fminf(q->y + q->h, vy + vh); q->y = fmaxf(q->y, vy); q->h = b - q->y; }
  if (*s0 < most - 1) grad(cx + 3, vy + vh - 70, cw - 6, 70, IM_COL32(20, 11, 9, 0), IM_COL32(20, 11, 9, 255));
  D->PopClipRect();
  if (most > 0) {
    const float bx = V.compact ? V.W - 24 : cx + cw - 25, bh = vh - 16;
    rect(bx, vy + 8, 10, bh, HEX(0x332117), 5); rect(bx, vy + 8 + bh * *s0 / total, 10, bh * vh / total, HEX(0xc9a159), 5);
  }
  // the banner
  grad(0, 0, V.W, top - 4, HEX(0xe0b968), HEX(0xa37129)); rect(0, top - 7, V.W, 3, HEX(0xf6dc9f)); rect(0, top - 4, V.W, 4, HEX(0x251711));
  const float bm = (top - 4) / 2;
  if (V.compact) {
    glyph(20, bm, 44, "L1", DARK, INK); glyph(V.W - 20 - glyphW("R1", 44), bm, 44, "R1", DARK, INK);
    hit(0, 0, V.W * .3f, top, H_TABSTEP, 0, -1); hit(V.W * .7f, 0, V.W * .3f, top, H_TABSTEP, 0, 1);
    textC(TITLE, 40, V.W / 2, bm - 6, DARK, TAB_NAME[g_tab]);
    for (int i = 0; i < TABS; i++) disc(V.W / 2 + ((float)i - (TABS - 1) / 2.f) * 22, top - 19, i == g_tab ? 6.f : 4.f, i == g_tab ? DARK : fade(DARK, .45f));
  } else {
    emblem(75, 54, 38, DARK, HEX(0xc79748));
    text(TITLE, 34, 130, 36, DARK, "Balthasar"); text(TITLE, 34, 130, 71, DARK, "Menu");
    float x = V.W - 36 - glyphW("R1", 50);
    glyph(x, bm, 50, "R1", DARK, INK); hit(x - 14, 0, V.W - x + 14, top, H_TABSTEP, 0, 1);
    x -= 14;
    float all = 0, k = 1;                                  // the tabs, smaller where the screen has no room for them
    for (int i = 0; i < TABS; i++) all += textW(TITLE, 38, TAB_NAME[i]) + 66;
    { const float room = x - 28 - glyphW("L1", 50) - 150 - fmaxf(textW(TITLE, 34, "Balthasar"), textW(TITLE, 34, "Menu")); if (all > room) k = room / all; }
    for (int i = TABS - 1; i >= 0; i--) {
      const float tw = (textW(TITLE, 38, TAB_NAME[i]) + 66) * k; x -= tw;
      if (i == g_tab) { grad(x, 0, tw, 108, DARK, HEX(0x271812)); rect(x, 102, tw, 6, GOLDHI); }
      text(TITLE, 38 * k, x + 33 * k, 54, i == g_tab ? WHITE : DARK, TAB_NAME[i]);
      hit(x, 0, tw, top, H_TAB, 0, i);
    }
    x -= 14 + glyphW("L1", 50); glyph(x, bm, 50, "L1", DARK, INK); hit(x - 14, 0, glyphW("L1", 50) + 28, top, H_TABSTEP, 0, -1);
  }
  // the help
  if (g_mode == M_CAPTURE) g_hits = 0;
  if (!V.compact) helpPanel(sr, h);
  else {
    const float hy = V.H - 66 - 150; const char* title; const char* t = helpOf(sr, &title);
    if (sr->t == BIND) t = g_dev ? "Press [ok] or click the row, then press a key." : "Press [ok] or tap the row, then press a button.";
    char left[96];
    if (g_mode == M_CAPTURE) { const int sec = (int)((Sint32)(g_capEnd - menuNowMs()) + 999) / 1000;
      snprintf(left, sizeof left, "Press the new %s for %s. Tap here to cancel. (%d)", g_dev ? "key" : "button", bindName(g_capId), sec < 0 ? 0 : sec); t = left;
      hit(0, hy, V.W, 150, H_CANCEL); }
    grad(0, hy, V.W, 150, BOX1, BOX2); rect(0, hy, V.W, 3, FRAME);
    paragraphs(28, hy + 18, V.W - 56, 26, t, true, 1);
  }
  if (answers()) dialog();
  prompts(sr);
  const int ch = g_ch; g_ch = 0;
  return ch;
}

// ---- over the game ----
void CtMenuPadDisplay(ImDrawList* d, uint32_t held) {
  const ImGuiIO& io = ImGui::GetIO(); const CtSettings* s = CtSettingsGet();
  D = d; viewSet(io.DisplaySize.x, io.DisplaySize.y);
  const float k = V.H / 1080 * (float)s->showPadSize / 100; float x, y;
  padPlace(V.W, V.H, k, &x, &y);
  snesPad(x, y, k, held, (float)s->showPadOpacity / 100);
}
void CtMenuNote(ImDrawList* d, const char* t, bool touchOn, bool menu) {   // the corner, lower when something else is there; under the open menu's list
  const ImGuiIO& io = ImGui::GetIO(); const CtSettings* s = CtSettingsGet();
  D = d; viewSet(io.DisplaySize.x, io.DisplaySize.y);
  const float h = 84, w = textW(BOLD, 42, t) + 122, x = menu ? 90 : V.W - 28 - w;
  float y = 28;
  if (menu) y = V.H - 184; else if (touchOn) y = V.H * .36f; else if (s->showPad && s->showPadPos == CT_SHOW_TOP_RIGHT) y += V.H / 1080 * 216 * (float)s->showPadSize / 100;
  grad(x, y, w, h, HEX(0x291913), BOX2); edge(x, y, w, h, HEX(0x100706), 3); edge(x + 3, y + 3, w - 6, h - 6, FRAME, 3);
  emblem(x + 50, y + h / 2, 29, GOLDHI, HEX(0x1c100d));
  text(BOLD, 42, x + 94, y + h / 2, WHITE, t);
}
