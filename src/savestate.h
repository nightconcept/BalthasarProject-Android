// savestate.h - the Balthasar Menu's save states (a mod): the slots' files, what the menu shows of them, and what the
// player asked for. The menu (menu_ui.cpp) reads and asks; the host (field_states.c) makes the parts and takes them back.
// A slot is one file beside the battery save: a header, a small picture and three parts.
#ifndef CT_SAVESTATE_H
#define CT_SAVESTATE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define CT_STATE_SLOTS 5                // the player's
#define CT_STATE_AUTO  CT_STATE_SLOTS   // the autosave's: the player loads and deletes it, only the host saves to it
#define CT_STATE_FILES (CT_STATE_SLOTS + 1)
#define CT_STATE_PIC_W 128              // the picture: at most this wide and high, RGB
#define CT_STATE_PIC_H 112

typedef struct CtStateInfo {
  uint8_t used;
  uint8_t level;                        // the leader's
  uint8_t picW, picH;
  uint16_t hours, minutes;              // the play time
  uint32_t gold;
  int64_t when;                         // seconds since 1970
  char chapter[48], era[32];            // as on the game's own Load screen
  uint8_t pic[CT_STATE_PIC_W * CT_STATE_PIC_H * 3];
} CtStateInfo;

// The parts: the game's own save record of the moment (every state has it), the running room and its sound (a state made
// on the world map has neither).
enum { CT_STATE_RECORD, CT_STATE_ROOM, CT_STATE_SOUND, CT_STATE_PARTS };
typedef struct CtStatePart { uint8_t* p; uint32_t n; } CtStatePart;

const char* CtStateFolder(void);                                  // "" or a path that ends in a slash
const CtStateInfo* CtStateSlot(int slot);                         // 0..4 or CT_STATE_AUTO; NULL = empty (read once, then kept)
void CtStateRefresh(void);                                        // read the files again
int  CtStateWrite(int slot, const CtStateInfo* info, const CtStatePart part[CT_STATE_PARTS]);   // 1 = written, whole
int  CtStateRead(int slot, CtStateInfo* info, CtStatePart part[CT_STATE_PARTS]);                // 1 = read; free() the parts
int  CtStateDelete(int slot);

enum { CT_STATE_NOTHING, CT_STATE_SAVE, CT_STATE_LOAD };
void CtStateAllow(int save, int load);                            // what the host can do at this moment
int  CtStateAllowed(int what);
void CtStateAsk(int what, int slot);
int  CtStateAsked(int* slot);                                     // the request, once
#ifdef __cplusplus
}
#endif
#endif
