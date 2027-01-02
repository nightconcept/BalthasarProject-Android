// savestate.c - see savestate.h.
#ifndef _WIN32
#define _DEFAULT_SOURCE 1             // (fsync, fileno)
#endif
#include "savestate.h"
#include "save_durable.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <io.h>
#endif

#define MAGIC   0x53534C42u   // "BLSS"
#define VERSION 1u
#define PART_MAX (8u << 20)

const char* CtStateFolder(void) {
  static char dir[512]; static int have;
  if (!have) {
    const char* p = getenv("CT_SRAM"); const char* e = NULL;
    have = 1;
    for (const char* q = p; q && *q; q++) if (*q == '/' || *q == '\\') e = q + 1;
    if (e && (size_t)(e - p) < sizeof dir) { memcpy(dir, p, (size_t)(e - p)); dir[e - p] = 0; }
  }
  return dir;
}
static void pathOf(char* out, size_t cap, int slot, const char* tail) {
  if (slot == CT_STATE_AUTO) snprintf(out, cap, "%sct_state_auto.sav%s", CtStateFolder(), tail);
  else snprintf(out, cap, "%sct_state%d.sav%s", CtStateFolder(), slot + 1, tail);
}

static CtStateInfo g_info[CT_STATE_FILES];
static int g_known;

static int headRead(FILE* f, CtStateInfo* info, uint32_t len[CT_STATE_PARTS]) {
  uint32_t h[3];
  if (fread(h, 4, 3, f) != 3 || h[0] != MAGIC || h[1] != VERSION || h[2] != (uint32_t)sizeof *info) return 0;
  if (fread(info, sizeof *info, 1, f) != 1 || fread(len, 4, CT_STATE_PARTS, f) != CT_STATE_PARTS) return 0;
  if (info->picW > CT_STATE_PIC_W || info->picH > CT_STATE_PIC_H || !len[CT_STATE_RECORD]) return 0;
  for (int i = 0; i < CT_STATE_PARTS; i++) if (len[i] > PART_MAX) return 0;
  info->chapter[sizeof info->chapter - 1] = 0; info->era[sizeof info->era - 1] = 0;
  return info->used != 0;
}
void CtStateRefresh(void) {
  for (int i = 0; i < CT_STATE_FILES; i++) {
    char p[600]; uint32_t len[CT_STATE_PARTS];
    pathOf(p, sizeof p, i, "");
    FILE* f = fopen(p, "rb");
    if (!f || !headRead(f, &g_info[i], len)) memset(&g_info[i], 0, sizeof g_info[i]);
    if (f) fclose(f);
  }
  g_known = 1;
}
const CtStateInfo* CtStateSlot(int slot) {
  if (!g_known) CtStateRefresh();
  return slot >= 0 && slot < CT_STATE_FILES && g_info[slot].used ? &g_info[slot] : NULL;
}

static int onDisk(FILE* f) {                  // out of the system's memory too, before the rename
  if (fflush(f) != 0) return 0;
#ifdef _WIN32
  return _commit(_fileno(f)) == 0;
#elif defined(__SWITCH__)
  return 1;
#else
  return fsync(fileno(f)) == 0 || errno == EINVAL || errno == ENOSYS;   // (a file system that has no such call)
#endif
}

// Written beside the slot, then put in its place: a write that stops half way leaves the state that was there. The
// autosave does not wait for the rename to reach the disk: it runs on the game's thread, and a power cut that undoes
// it leaves the autosave before it, whole.
int CtStateWrite(int slot, const CtStateInfo* info, const CtStatePart part[CT_STATE_PARTS]) {
  if (slot < 0 || slot >= CT_STATE_FILES) return 0;
  char to[600], tmp[600]; pathOf(to, sizeof to, slot, ""); pathOf(tmp, sizeof tmp, slot, ".new");
  FILE* f = fopen(tmp, "wb");
  if (!f) return 0;
  const uint32_t h[3] = { MAGIC, VERSION, (uint32_t)sizeof *info };
  uint32_t len[CT_STATE_PARTS];
  for (int i = 0; i < CT_STATE_PARTS; i++) len[i] = part[i].n;
  int ok = fwrite(h, 4, 3, f) == 3 && fwrite(info, sizeof *info, 1, f) == 1 && fwrite(len, 4, CT_STATE_PARTS, f) == CT_STATE_PARTS;
  for (int i = 0; i < CT_STATE_PARTS; i++) if (ok && len[i]) ok = fwrite(part[i].p, 1, len[i], f) == len[i];
  ok = ok && onDisk(f);
  if (fclose(f) != 0) ok = 0;
#ifdef _WIN32
  if (ok) ok = MoveFileExA(tmp, to, MOVEFILE_REPLACE_EXISTING | (slot != CT_STATE_AUTO ? MOVEFILE_WRITE_THROUGH : 0)) != 0;
#else
  if (ok) ok = rename(tmp, to) == 0;
  if (ok && slot != CT_STATE_AUTO) CtSaveFolderSync(to);
#endif
  if (!ok) remove(tmp);
  CtStateRefresh();
  return ok;
}
int CtStateRead(int slot, CtStateInfo* info, CtStatePart part[CT_STATE_PARTS]) {
  memset(part, 0, CT_STATE_PARTS * sizeof *part);
  if (slot < 0 || slot >= CT_STATE_FILES) return 0;
  char p[600]; uint32_t len[CT_STATE_PARTS]; pathOf(p, sizeof p, slot, "");
  FILE* f = fopen(p, "rb");
  if (!f) return 0;
  int ok = headRead(f, info, len);
  for (int i = 0; ok && i < CT_STATE_PARTS; i++) {
    if (!len[i]) continue;
    part[i].n = len[i]; part[i].p = (uint8_t*)malloc(len[i]);
    ok = part[i].p && fread(part[i].p, 1, len[i], f) == len[i];
  }
  fclose(f);
  if (!ok) for (int i = 0; i < CT_STATE_PARTS; i++) { free(part[i].p); part[i].p = NULL; part[i].n = 0; }
  return ok;
}
int CtStateDelete(int slot) {
  if (slot < 0 || slot >= CT_STATE_FILES) return 0;
  char p[600]; pathOf(p, sizeof p, slot, "");
  int ok = remove(p) == 0;
  CtStateRefresh();
  return ok;
}

static int g_may[3], g_ask, g_askSlot;
void CtStateAllow(int save, int load) { g_may[CT_STATE_SAVE] = save; g_may[CT_STATE_LOAD] = load; }
int  CtStateAllowed(int what) { return what > 0 && what < 3 && g_may[what]; }
void CtStateAsk(int what, int slot) { g_ask = what; g_askSlot = slot; }
int  CtStateAsked(int* slot) { int a = g_ask; g_ask = CT_STATE_NOTHING; *slot = g_askSlot; return a; }
