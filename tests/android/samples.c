// samples.c -- save states written by the game's own src/savestate.c, for SaveTests: samples FOLDER (with its slash).
// The parts are made up: no byte of the game. Also checks that a state write which fails leaves the old state.
#ifndef _WIN32
#define _DEFAULT_SOURCE 1
#endif
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#include <direct.h>
#define makeFolder(p) _mkdir(p)
#define setEnv(k, v) _putenv_s(k, v)
#else
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#define makeFolder(p) mkdir(p, 0700)
#define setEnv(k, v) setenv(k, v, 1)
#endif

// savestate.c is compiled in here with its calls to the disk watched: what it flushes, and what a flush answers.
static int syncs, syncError, waited;
static int testSync(int fd) {
  (void)fd;
  syncs++;
  if (!syncError) return 0;
  errno = syncError;
  return -1;
}
#ifdef _WIN32
static int testMove(const char* from, const char* to, DWORD flags) {
  waited = (flags & MOVEFILE_WRITE_THROUGH) != 0;
  return MoveFileExA(from, to, flags);
}
#define _commit testSync
#define MoveFileExA testMove
#else
#define fsync testSync
#endif
#include "savestate.c"

// The record: slot 0 of a battery image, signed and summed as menu_save.c writes it.
static void record(uint8_t* r) {
  memset(r, 0, 0x2000);
  for (int i = 0; i < 0x0A00; i++) r[i] = (uint8_t)(i * 7 + 3);
  unsigned a = 0, c = 0;
  for (int y = 0x09FE; y >= 0; y -= 2) { unsigned v = a + (r[y] | (r[y + 1] << 8)) + c; c = v > 0xFFFF; a = v & 0xFFFF; }
  r[0x1FF0] = (uint8_t)a; r[0x1FF1] = (uint8_t)(a >> 8); r[0x1FF8] = 0x1B; r[0x1FF9] = 0xE4;
}

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  char sram[1200]; snprintf(sram, sizeof sram, "%sct_sram.srm", argv[1]);
  setEnv("CT_SRAM", sram);
  static uint8_t rec[0x2000], room[3000], sound[500];
  record(rec);
  for (int i = 0; i < 3000; i++) room[i] = (uint8_t)i;
  static CtStateInfo in;
  memset(&in, 0, sizeof in);
  in.used = 1; in.level = 5; in.picW = 128; in.picH = 112; in.hours = 1; in.gold = 250; in.when = 1700000000;
  CtStatePart part[CT_STATE_PARTS] = { { rec, sizeof rec }, { room, sizeof room }, { sound, sizeof sound } };
  if (!CtStateWrite(0, &in, part) || !CtStateWrite(CT_STATE_AUTO, &in, part)) { puts("FAILED  a state is not written"); return 1; }
  CtStatePart world[CT_STATE_PARTS] = { { rec, sizeof rec } };          // the world map's: the record alone
  if (!CtStateWrite(1, &in, world)) { puts("FAILED  a world map state is not written"); return 1; }
  // A write that cannot be made (its .new is a folder) leaves the state that was there.
  char tmp[1200]; snprintf(tmp, sizeof tmp, "%sct_state1.sav.new", argv[1]);
  makeFolder(tmp);
  CtStateInfo was = in; CtStatePart got[CT_STATE_PARTS];
  in.gold = 999;
  if (CtStateWrite(0, &in, part) || !CtStateRead(0, &was, got) || was.gold != 250) { puts("FAILED  a failed state write"); return 1; }
#ifdef _WIN32
  _rmdir(tmp);
#else
  remove(tmp);
#endif
  // A flush that fails fails the write, and the state that was there stays.
  syncError = EIO;
  if (CtStateWrite(0, &in, part) || !CtStateRead(0, &was, got) || was.gold != 250) { puts("FAILED  a state that did not reach the disk"); return 1; }
#ifndef _WIN32
  // A file system that has no such call is no failure.
  syncError = EINVAL;
  if (!CtStateWrite(0, &in, part)) { puts("FAILED  a flush that is not there (EINVAL)"); return 1; }
  syncError = ENOSYS;
  if (!CtStateWrite(0, &in, part)) { puts("FAILED  a flush that is not there (ENOSYS)"); return 1; }
#endif
  syncError = 0;
  in.gold = 250;
  // A slot waits for its file and its new name; the autosave, on the game's thread, for its file alone.
#ifdef _WIN32
  syncs = 0;
  if (!CtStateWrite(0, &in, part) || syncs != 1 || !waited) { puts("FAILED  what a slot waits for"); return 1; }
  syncs = 0;
  if (!CtStateWrite(CT_STATE_AUTO, &in, part) || syncs != 1 || waited) { puts("FAILED  what the autosave waits for"); return 1; }
#else
  syncs = 0;
  if (!CtStateWrite(0, &in, part) || syncs != 2) { puts("FAILED  what a slot waits for"); return 1; }
  syncs = 0;
  if (!CtStateWrite(CT_STATE_AUTO, &in, part) || syncs != 1) { puts("FAILED  what the autosave waits for"); return 1; }
#endif
  // A state of another header version is none.
  char slot2[1200]; snprintf(slot2, sizeof slot2, "%sct_state2.sav", argv[1]);
  FILE* f = fopen(slot2, "r+b");
  if (!f || fseek(f, 4, SEEK_SET) || fputc(2, f) == EOF || fclose(f)) return 2;
  if (CtStateRead(1, &was, got)) { puts("FAILED  a state of another version loads"); return 1; }
  if (!CtStateWrite(1, &in, world)) return 2;
  printf("info %u\n", (unsigned)sizeof(CtStateInfo));
  return 0;
}
