# Save states (a mod)

The Balthasar Menu's *Save states* tab: five slots, `ct_state1.sav` to `ct_state5.sav`, and the autosave's,
`ct_state_auto.sav`, beside the battery save (`CT_SRAM`). `src/savestate.c` keeps the files, `src/field_states.c` makes a state and puts it back.

In the tab, X (S on a keyboard) saves to the slot, A (Enter) loads it and Y (Del) deletes it; by touch, the same three are
at the foot of the menu. A load, a delete and a save over a used slot ask first, with Cancel selected. A save leaves
the menu open and says so under the list; a load closes it. No button saves or loads outside the menu.
Save always stands at the foot of the menu on the five slots, dim while a save is not possible; the panel then says why.

**The autosave slot** loads and deletes like the others, but only the game saves to it: every 10 minutes (Save
automatically: Off, 5, 10, 15 or 30; `autosave_minutes` in `ct_settings.ini`), at the first moment a save is offered. It
never touches the five slots.

A state holds:

- **The game's own save record** of the moment (`CtMenuSaveWrite`): what a save point would write, with the place from
  where the lead stands. Every state has it.
- **The running room** (`fieldStateSave`: the scene VM, the WRAM, the VRAM) and **the sound processor**. Not on the
  world map, which the record brings back exactly to its 8-pixel cell.
- A small picture, the chapter, era, level, play time and gold, for the menu.

**Saving** is offered while the player has control: the gates of the X button's own menu poll (C0/192F, C2/3567), and no
text box. Not in battle.

**Loading** is the console's reset (C0/000E) with the record unpacked behind it, so nothing of the running game stays.
The game then enters the record's location as a loaded save does. In a room, the saved scene goes over that entry
while the screen is still black, and the game goes on from the very frame. It is offered wherever the reset can be
taken: the title, a room, the world map, a fight; not during a load, in the game's menus or in a $C3 stage.

The room part is this program's memory as it is (`CT_STATE_VERSION`, the size of `CtScene`). A state from a version
that keeps it differently loads by its record alone.

A file is written as `.new` and then renamed, so a write that stops half way leaves the old state.

Checked by hand (no check in the suite): 240 frames after a load from the title, with a fight begun in them, the
picture is the one of a run that never stopped. `CT_STATE_KEYS` drives it (docs/DEBUG_SURFACE.md).
