// samples.c -- save states written by the game's own src/savestate.c, for SaveTests: samples FOLDER (with its slash).
// The parts are made up: no byte of the game. Also checks that a state write which fails leaves the old state.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#define makeFolder(p) _mkdir(p)
#define setEnv(k, v) _putenv_s(k, v)
#else
#include <sys/stat.h>
#define makeFolder(p) mkdir(p, 0700)
#define setEnv(k, v) setenv(k, v, 1)
#endif
#include "savestate.h"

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
  printf("info %u\n", (unsigned)sizeof(CtStateInfo));
  return 0;
}
