// speed.h - the game speed (a mod: settings.h battleSpeed / fieldSpeed). The engine's frames are the same ones, run
// closer together (field.c hostPaceDo); this is the list of speeds and the sound's side: more than 1/60 s of samples are
// made each 1/60 s, and they are shortened to real time without raising their pitch (WSOLA). A host mechanism.
#ifndef CT_SPEED_H
#define CT_SPEED_H
#include <stdint.h>

int  CtSpeedClamp(int pct);            // the listed speed nearest below (100, 150, 200, 300, 400)
int  CtSpeedStep(int pct, int dir);    // the next listed speed up (dir > 0) or down, stopping at the ends

// One engine frame's `n` stereo samples in. Writes up to `room` stereo samples out and returns how many: `want` is what
// the device's queue lacks. `pct` is the speed asked for; `nowMs` measures the speed the machine really holds.
int  CtSpeedSound(const int16_t* in, int n, int pct, double nowMs, int want, int16_t* out, int room);
// Back at 1x: the last stretched block fades into this one, and the backlog is dropped. Nothing when none is held.
void CtSpeedSoundEnd(int16_t* block, int n);
#endif
