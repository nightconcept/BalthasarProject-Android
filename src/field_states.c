// field_states.c - the Balthasar Menu's save states (a mod): made and put back by the host. docs/SAVE_STATES.md.
//
// A state holds the game's own save record of the moment (menu_save.c, the bytes a save point would write) and, in a room,
// the running scene (field_lock.c fieldStateSave: the VM, the WRAM, the VRAM) with the sound processor. Loading one is
// the console's reset (C0/000E) with the record unpacked behind it, so it works from any place the reset does; the game
// then enters the record's location as a loaded save does. In a room the scene is put back over that entry before its
// first frame is lit, and the game goes on from the very frame. A scene from another version of the program does not fit
// and is left out: the player then stands where the record says.
#include "romview.h"     // the ROM's small tables in ct_assets.dat (CT_ASSET_TABLE)
#include "SDL.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include "scene.h"
#include "assets.h"
#include "ct_vm.h"
#include "field_vm.h"
#include "battle.h"
#include "present.h"
#include "oam.h"
#include "menu.h"
#include "field_cost.h"
#include "title_intro.h"
#include "audio.h"
#include "seq_gwarp.h"
#include "seq_race.h"
#include "seq_pic.h"
#include "seq_ending.h"
#include "seq_entry3.h"
#include "seq_entry4.h"
#include "seq_entry5.h"
#include "seq_entry6.h"
#include "seq_entry7.h"
#include "host_text.h"
#include "field_host.h"
#include "host_world.h"
#include "world.h"
#include "ct_owobj.h"
#include "field_modes.h"
#include "field_window.h"
#include "field_sfx.h"
#include "field_collide.h"
#include "field_sprite.h"
#include "field_tilecopy.h"
#include "field_load.h"
#include "field_battle.h"
#include "field_pad.h"
#include "field_menubuf.h"
#include "field_lock.h"
#include "field_main.h"
#include "field_menu.h"
#include "field_setup.h"
#include "field_menuloop.h"
#include "field_worldloop.h"
#include "field_audioloop.h"
#include "field_frameloop.h"
#include "field_flow.h"
#include "field_sound.h"
#include "field_scene.h"
#include "field_state.h"
#include "field_nmi.h"
#include "field_frames.h"
#include "field_ram.h"
#include "menu_ram.h"
#include "world_ram.h"
#include "battle_ram.h"
#include "savestate.h"
#include "settings.h"
#include "field_states.h"

enum { WRAM_BYTES = 0x20000, FS_POLL_SHUT = 0x0110 };   // ($0110: not 0 = C0/192F takes no X press)
static CtStatePart g_part[CT_STATE_PARTS];   // the state being loaded
static int g_loading;                        // 1: the reset is asked for; 2: its room is on the way

static void partsFree(void) {
  for (int i = 0; i < CT_STATE_PARTS; i++) { free(g_part[i].p); g_part[i].p = NULL; g_part[i].n = 0; }
}

// A state can be made where the player has control: walking in a room or on the world map.
static int maySave(FieldMain* fm) {
  const uint8_t* w = CtWramSys(fieldWram());
  if (g_loading || fm->battlePhase || fm->menuPhase || fm->fade || fm->pendKind || fm->gameOver || fm->coldResetHold || fm->gwPhase || fm->seqOpen) return 0;
  if (fm->inWorld) return fm->haveWorld && !fm->ngIntro && w[MR_WORLD_LOOP_STATE] == 1 && w[WR_LEAD_MODULE] == 0;   // (as the X poll, C2/3567)
  return fm->f.vm && CtSceneExplore(fm->f.vm) && !w[FR_DECISION_STATE] && !w[FS_POLL_SHUT] && !CtSceneOffMainLoop(fm->f.vm)   // (C0/192F's gates)
      && !w[MR_FIELD_TEXTBOX_STATE] && !fm->tbActive && g_chestMsgLen <= 0 && !(w[FR_TRANSFER_REQ] & 0x80);
}
// ...and loaded wherever the reset can be taken: not inside a load, the game's own menus or one of the $C3 stages.
static int mayLoad(FieldMain* fm) {
  return !g_loading && !fm->menuPhase && fm->fade != 3 && !fm->pendKind && !fm->coldResetHold && !fm->gwPhase
      && !fm->raceOn && !fm->endOn && (!fm->seqOpen || fm->seqId == 2);
}
void fieldStatesAllow(FieldMain* fm) { CtStateAllow(maySave(fm), mayLoad(fm)); }

static uint8_t* fileTake(const char* path, uint32_t* n) {   // the file's bytes; the file goes
  FILE* f = fopen(path, "rb"); uint8_t* b = NULL; *n = 0;
  if (f) {
    fseek(f, 0, SEEK_END); long len = ftell(f); fseek(f, 0, SEEK_SET);
    if (len > 0 && (b = (uint8_t*)malloc((size_t)len)) != NULL) {
      if (fread(b, 1, (size_t)len, f) == (size_t)len) *n = (uint32_t)len; else { free(b); b = NULL; } }
    fclose(f);
  }
  remove(path);
  return b;
}
static int filePut(const char* path, const CtStatePart* p) {
  FILE* f = p->n ? fopen(path, "wb") : NULL;
  if (!f) return 0;
  int ok = fwrite(p->p, 1, p->n, f) == p->n;
  if (fclose(f) != 0) ok = 0;
  return ok;
}

static void picture(CtStateInfo* in) {
  int w = 0; const uint8_t* s = hostLastPicture(&w);
  if (!s || w < 1) return;
  int pw = CT_STATE_PIC_W, ph = pw * CAMH / w;
  if (ph > CT_STATE_PIC_H) { ph = CT_STATE_PIC_H; pw = ph * w / CAMH; }
  in->picW = (uint8_t)pw; in->picH = (uint8_t)ph;
  for (int y = 0; y < ph; y++) for (int x = 0; x < pw; x++) {
    int x0 = x * w / pw, x1 = (x + 1) * w / pw, y0 = y * CAMH / ph, y1 = (y + 1) * CAMH / ph, c[3] = { 0, 0, 0 }, n = 0;
    for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++, n++) for (int k = 0; k < 3; k++) c[k] += s[(j * w + i) * 3 + k];
    for (int k = 0; k < 3 && n; k++) in->pic[(y * pw + x) * 3 + k] = (uint8_t)(c[k] / n);
  }
}

enum { SAVE_SHEETS = 0x0200, SAVE_LEADER = 0x0580 };       // a save slot's character sheets (+0x12 = the level) and its leader (menu.h)
static int stateSave(FieldMain* fm, int slot) {
  static uint8_t w[WRAM_BYTES]; static CtStateInfo in;
  memset(&in, 0, sizeof in);
  memcpy(w, CtWramSys(fieldWram()), sizeof w);
  if (!fm->inWorld) {                                      // the place, as C0/011B stages it for the menu ($0102-$0104)
    w[MR_FIELD_LOCATION] = (uint8_t)fm->scene; w[MR_FIELD_LOCATION + 1] = (uint8_t)(fm->scene >> 8);
    int ly = w[FV_PARTY_LEAD] | (w[FV_PARTY_LEAD + 1] << 8);
    if (ly & 0x80) { w[MR_FIELD_LEAD_TILE_X] = w[MR_FIELD_OBJ_X + 1 + ly]; w[MR_FIELD_LEAD_TILE_Y] = w[MR_FIELD_OBJ_Y + 1 + ly];
                     w[MR_FIELD_LEAD_FACING] = w[FV_OBJ_FACING + ly]; }
    else { w[MR_FIELD_LEAD_TILE_X] = (uint8_t)((int)fm->px >> 4); w[MR_FIELD_LEAD_TILE_Y] = (uint8_t)((int)fm->py >> 4); w[MR_FIELD_LEAD_FACING] = (uint8_t)fm->pfac; }
  }
  { unsigned n = w[MR_SAVE_COUNT] | (w[MR_SAVE_COUNT + 1] << 8);   // (the save number is the game's own saves': the pack adds one)
    if (n) { n--; w[MR_SAVE_COUNT] = (uint8_t)n; w[MR_SAVE_COUNT + 1] = (uint8_t)(n >> 8); } }
  static uint8_t rec[CT_SRAM_BYTES]; memset(rec, 0, sizeof rec);
  if (!CtMenuSaveWrite(rec, (long)sizeof rec, 0, w)) return 0;
  in.used = 1; in.when = (int64_t)time(NULL);
  { CtMenuHost h; memset(&h, 0, sizeof h); h.sram = rec; h.sramLen = (long)sizeof rec;
    CtMenuSaveSummary s; const uint8_t* save = rec + CtMenuSaveSlotBase(0); const int leader = save[SAVE_LEADER];
    if (CtMenuSaveSlot(&h, 0, &s)) { in.level = leader & 0x80 ? 0 : save[SAVE_SHEETS + leader * 0x50 + 0x12]; in.hours = (uint16_t)s.hh; in.minutes = (uint16_t)s.mm; in.gold = (uint32_t)s.gold;
      snprintf(in.era, sizeof in.era, "%s", CtMenuLoaderEra(s.locId)); }
    snprintf(in.chapter, sizeof in.chapter, "%s", CtMenuLoaderChapter(rec[CtMenuSaveSlotBase(0) + 0x0603], 1)); }
  picture(&in);
  CtStatePart part[CT_STATE_PARTS] = { { rec, sizeof rec } };
  if (!fm->inWorld && fm->f.vm) {
    char t[600]; double plr[4] = { fm->px, fm->py, (double)fm->pz, (double)fm->pfac };
    snprintf(t, sizeof t, "%sct_state.tmp", CtStateFolder());
    if (fieldStateSave(fm->f.vm, t, plr)) part[CT_STATE_ROOM].p = fileTake(t, &part[CT_STATE_ROOM].n); else remove(t);
    if (fm->audio && part[CT_STATE_ROOM].n) { if (CtAudioSaveState(fm->audio, t)) part[CT_STATE_SOUND].p = fileTake(t, &part[CT_STATE_SOUND].n); else remove(t); }
  }
  int ok = CtStateWrite(slot, &in, part);
  free(part[CT_STATE_ROOM].p); free(part[CT_STATE_SOUND].p);
  return ok;
}

static int stateLoad(FieldMain* fm, int slot) {
  partsFree();
  static CtStateInfo in;
  if (!CtStateRead(slot, &in, g_part)) return 0;
  if (g_part[CT_STATE_RECORD].n != CT_SRAM_BYTES || !CtMenuSaveSlotValid(g_part[CT_STATE_RECORD].p, CT_SRAM_BYTES, 0)) { partsFree(); return 0; }
  if (fm->seqOpen) { fm->seqOpen = 0; CtSceneSequenceDone(fm->f.vm); }   // (the title: the reset leaves it)
  fm->fade = 0; fm->gameOver = 0; fm->goPhase = 0;
  g_loading = 1; g_padSoftReset = 1;                       // the reset, taken where the frame takes C2/851B's
  return 1;
}

int fieldStatesResetPend(FieldMain* fm, uint8_t* w) {
  if (g_loading != 1) return 0;
  g_loading = 0;
  CtMenuSaveLoad(g_part[CT_STATE_RECORD].p, CT_SRAM_BYTES, 0, w);   // FF/FAA3, as the Load screen's A press
  fieldLoaderStereo(w);
  fm->newGame = 0; fm->ngIntroDone = 1; fm->ngIntro = 0;
  int rl = (w[MR_FIELD_LOCATION] | (w[MR_FIELD_LOCATION + 1] << 8)) & 0x1FF, tx = w[MR_FIELD_LEAD_TILE_X], ty = w[MR_FIELD_LEAD_TILE_Y], rb = w[MR_FIELD_LEAD_FACING];
  fm->fadeBri = 0; fm->fade = 1;
  if (rl >= 0x1F0) {                                       // C0/006B: the world map
    fm->coldResetHold = 0;
    fm->pendKind = 2; fm->pendWorld = rl - 0x1F0; fm->pendWX = tx * 8; fm->pendWY = ty * 8;
    memcpy(fm->flagsBuf, w + 0x10000, 0x200); fm->haveFlagsBuf = 1;
  } else {                                                 // C0/42B8's arrival rule (FIELD_REBOOT_PEND)
    fm->pendKind = 1; fm->pendDest = rl;
    fm->pendX = (tx * 256 + ((rb & 0x04) ? 0x00 : 0x80)) / 16.0; fm->pendY = (ty * 256 + ((rb & 0x08) ? 0x7F : 0xFF)) / 16.0;
    fm->pendTileX = tx; fm->pendTileY = ty; fm->pendFac = rb & 3;
    fm->pendHasFlags = 1; memcpy(fm->pendFlags, w + 0x10000, 0x200);
    if (g_part[CT_STATE_ROOM].n) g_loading = 2;
  }
  printf("state: loading -> loc %03X tile(%d,%d)\n", rl, tx, ty);
  if (!g_loading) partsFree();
  return 1;
}

// The room is loaded and still black: the state's scene goes over it, and the load's own black and fade are left out.
static void roomBack(FieldMain* fm) {
  char t[600]; double plr[4] = { 0, 0, 0, 0 };
  snprintf(t, sizeof t, "%sct_state.tmp", CtStateFolder());
  int r = filePut(t, &g_part[CT_STATE_ROOM]) ? fieldStateLoad(fm->f.vm, t, plr) : 0;
  if (r) {
    fieldMapFromWram(&fm->f, CtSceneMem7E(fm->f.vm), "state");
    CtSceneLoadPostsFlush(NULL, -1);                      // (the load's own sounds never play)
    if (fm->audio && !(filePut(t, &g_part[CT_STATE_SOUND]) && CtAudioLoadState(fm->audio, t))) fprintf(stderr, "[state] the sound did not come back\n");
    fm->px = plr[0]; fm->py = plr[1]; fm->pz = (int)plr[2]; fm->pfac = (int)plr[3];
    fm->fade = 0; fm->fadeBri = 15; fm->loadHold = 0; fm->loadW = 0; fm->loadW0 = 0; fm->loadRamp = 0; fm->loadRampSkip = 0; fm->loadAtTop = 0; fm->entrySweepPend = 0;
  }
  remove(t);
  printf("state: f%d the room %s at (%.0f,%.0f)\n", fm->frameNo, r ? "is back" : "is another version's: entered from the record", fm->px, fm->py);
}

// The autosave: every autoSave minutes, at the first frame a save is possible. Quiet, but for a write that failed.
static void autoSave(FieldMain* fm, int now) {
  static Uint32 since; static int minutes = -1;
  const int m = CtSettingsGet()->autoSave;
  if (m != minutes) { minutes = m; since = SDL_GetTicks(); }
  if (!now && (m <= 0 || SDL_GetTicks() - since < (Uint32)m * 60000u)) return;
  if (!maySave(fm)) return;
  since = SDL_GetTicks();
  const int ok = stateSave(fm, CT_STATE_AUTO);
  printf("state: f%d autosave %s\n", fm->frameNo, ok ? "ok" : "FAILED");
  if (!ok) hostNote("Couldn't autosave");
}

// A save or a load the player asked for, and the line that says how it went.
static void stateDo(FieldMain* fm, int what, int slot) {
  char note[32];
  const int ok = what == CT_STATE_SAVE ? stateSave(fm, slot) : stateLoad(fm, slot);
  printf("state: f%d %s slot %d %s\n", fm->frameNo, what == CT_STATE_SAVE ? "save" : "load", slot + 1, ok ? "ok" : "FAILED");
  if (slot == CT_STATE_AUTO) snprintf(note, sizeof note, ok ? "Loaded the autosave" : "Couldn't load the autosave");
  else if (what == CT_STATE_SAVE) snprintf(note, sizeof note, ok ? "Saved to slot %d" : "Couldn't save slot %d", slot + 1);
  else snprintf(note, sizeof note, ok ? "Loaded slot %d" : "Couldn't load slot %d", slot + 1);
  hostNote(note);
}

// The menu stays open over a save; a load waits for it to close (fieldStatesFrame).
void fieldStatesMenu(FieldMain* fm) {
  int slot = 0; const int what = CtStateAsked(&slot);
  if (what == CT_STATE_SAVE && CtStateAllowed(what)) stateDo(fm, what, slot);
  else if (what == CT_STATE_LOAD) CtStateAsk(what, slot);
}

void fieldStatesFrame(FieldMain* fm) {
  if (g_loading == 2 && fm->fade != 1) {
    if (!fm->inWorld && fm->f.vm && fm->scene == ((g_part[CT_STATE_RECORD].p[CtMenuSaveSlotBase(0) + 0x05F3] | (g_part[CT_STATE_RECORD].p[CtMenuSaveSlotBase(0) + 0x05F4] << 8)) & 0x1FF)) roomBack(fm);
    g_loading = 0; partsFree();
  }
  int slot = 0, what = CtStateAsked(&slot);
  int autoNow = 0;
  { static const char* e; static int read;                 // CT_STATE_KEYS="save1@300,load1@500,auto0@700" (check): on those frames
    if (!read) { read = 1; e = getenv("CT_STATE_KEYS"); }
    for (const char* q = e; q && *q; ) {
      char k[8] = ""; int s = 0, at = -1;
      if (sscanf(q, "%4[a-z]%d@%d", k, &s, &at) == 3 && at == fm->frameNo && *k == 'a') autoNow = 1;
      else if (at == fm->frameNo) { fieldStatesAllow(fm); slot = s - 1; what = *k == 's' ? CT_STATE_SAVE : CT_STATE_LOAD;
        if (!CtStateAllowed(what)) printf("state: f%d %s refused\n", at, k); }
      q = strchr(q, ','); if (q) q++; } }
  if (!what || !CtStateAllowed(what)) { if (!g_loading) autoSave(fm, autoNow); return; }
  stateDo(fm, what, slot);
}
