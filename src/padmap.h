// padmap.h - the controller as the player's bindings see it: buttons by their place on the pad, L2 / R2 as buttons, and
// the two buttons that open the Balthasar Menu together (settings.h `menuCombo`), which the game never sees.
//
// A code is SDL's button number read by position (SDL_CONTROLLER_BUTTON_A = the bottom face button, B = the right one,
// X = the left, Y = the top), whatever letters are printed there and however the device reports them (settings.h
// `padLetters`), or CT_PAD_L2 / CT_PAD_R2. A set of codes is a mask, 1u << code.
#ifndef CT_PADMAP_H
#define CT_PADMAP_H
#include "SDL.h"
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define CT_PAD_L2 30
#define CT_PAD_R2 31
#define CT_PAD_HOLD_MS 80.0      // the first of the two menu buttons waits this long for the second

// ---- the held-back buttons, without SDL (tests/padmap_test.c) ----
typedef struct CtPadFilter {
  uint32_t prev;                 // the buttons down at the last step
  uint32_t swallow;              // down, and kept from the game until they are released
  double   since[2];             // when a menu button went down and began to wait, < 0 = not waiting
  int      tap[2];               // a menu button released while it waited: the steps left to show it to the game
} CtPadFilter;
void     CtPadFilterInit(CtPadFilter* f);
// One step. `down`: the buttons held (or pressed since the last step); `pair`: the two menu buttons' codes; `hold`: the
// codes that turn the pair off while one of them is held (the game's L and R: L+R+Select+Start is its soft reset).
// Returns what the game sees; *open = 1 when the pair was pressed.
uint32_t CtPadFilterStep(CtPadFilter* f, uint32_t down, const int pair[2], uint32_t hold, double nowMs, int* open);

// ---- the controller ----
void     CtPadUse(SDL_GameController* pad);        // the controller in use, or NULL
SDL_GameController* CtPadController(void);
void     CtPadEvent(const SDL_Event* e);           // a press shorter than a frame still counts for one
int      CtPadFrame(double nowMs, int menuReady);  // once a pass, after the events; 1 = open the menu
uint32_t CtPadHeld(void);                          // what the game sees held, this pass
uint32_t CtPadPressed(void);                       // ...and newly held
uint32_t CtPadLive(void);                          // every button held now, the menu's own reading
uint32_t CtPadLiveOf(SDL_GameController* pad);     // ...of another controller, L2 / R2 left out
void     CtPadSwallowHeld(void);                   // the menu closed: nothing held now reaches the game until released
int      CtPadCode(int sdlButton);                 // an SDL event's button by position
int      CtPadLettered(char letter);               // the code with 'A' / 'B' / 'X' / 'Y' printed on it
void     CtPadMenuPair(int pair[2]);               // the two buttons that open the menu
const char* CtPadLabel(int code);                  // what is printed on it: "A", "L1", "Start"
const char* CtPadCodeName(int code);               // the settings file's name (NULL = none)
int      CtPadCodeFromName(const char* name);      // -1 = none
// CT_VPAD (a check): a virtual controller pressed by script, once per event loop. See docs/DEBUG_SURFACE.md.
void     CtPadScriptStep(void);
int      CtPadScriptShot(char* name, int cap);     // the script asks for a picture of this pass

#ifdef __cplusplus
}
#endif
#endif
