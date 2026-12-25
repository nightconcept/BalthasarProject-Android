// field_states.h - the Balthasar Menu's save states, the host's side (field_states.c). Needs field_main.h before it.
#ifndef CT_FIELD_STATES_H
#define CT_FIELD_STATES_H

void fieldStatesAllow(FieldMain* fm);                    // before the menu opens: what can be done from here
void fieldStatesMenu(FieldMain* fm);                     // once a frame of the open menu: a save it asked for
void fieldStatesFrame(FieldMain* fm);                    // once an iteration, after the menu: a request, a room to put back
int  fieldStatesResetPend(FieldMain* fm, uint8_t* w);    // after a cold init: 1 = a state is being loaded, its place is pending
const uint8_t* hostLastPicture(int* w);                  // field.c: the picture last shown, 224 lines of RGB
void hostNote(const char* text);                         // field.c: the line in the corner
#endif
