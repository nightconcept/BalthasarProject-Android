// menu_ui.h - the Balthasar Menu: its look, its rows and how it is moved through (src/menu_ui.cpp). overlay.cpp owns
// Dear ImGui, the backends and the host's interface (overlay.h) and calls these; only draw lists are used, no windows.
#ifndef CT_MENU_UI_H
#define CT_MENU_UI_H
#include "SDL.h"
#include "imgui.h"
#include <stdint.h>

struct CtMenuHost {              // what the host knows, for the pages
  const char* padName;           // the controller, "" = none
  const char* drawnWith;
  void* picture;                 // the paused picture's texture, or NULL
};

void CtMenuFontsBuild(float dispW, float dispH);           // (re)fill io.Fonts for a display this size
bool CtMenuFontsStale(float dispW, float dispH);
void CtMenuOpened(void);
void CtMenuSelectTab(int tab);                             // (CT_OVERLAY_SHOT) 0..6
int  CtMenuEvent(const SDL_Event* e);                      // 1 = used
int  CtMenuFrame(ImDrawList* d, const CtMenuHost* h);      // CT_OVL_* flags
void CtMenuPadDisplay(ImDrawList* d, uint32_t held);       // the button display, over the game
void CtMenuNote(ImDrawList* d, const char* text, bool touchOn, bool menu);
#endif
