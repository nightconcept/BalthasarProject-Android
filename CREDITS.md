# Credits

BelthasarProject stands on other people's work. This file names it, says what each piece is used for, and gives its license.

## The game

**Chrono Trigger** (SNES, 1995) is by Square Co., Ltd., now Square Enix. Every byte of the game belongs to them.
BelthasarProject contains none of it: the build reads the program and data from a copy of the cartridge that you own
(see [docs/ROM.md](docs/ROM.md)). "Chrono Trigger" is a trademark of Square Enix; this project is not affiliated with
or endorsed by Square Enix or Nintendo.

## Code included in this repository

| Component | Where | Used for | License |
|---|---|---|---|
| [LakeSnes](https://github.com/elzo-d/LakeSnes) by angelo_wf (elzo-d) and contributors | `snes/` | The SNES core inside the *oracle* (`ct.exe`) that runs your ROM to grade the port; its SPC700/DSP are the reference the port's own sound machine was built and graded against (`CT_AUDIO_SPC=ref`) | MIT ([snes/LICENSE.LakeSnes.txt](snes/LICENSE.LakeSnes.txt)) |
| [Gradle](https://gradle.org/)'s wrapper (the jar is SDL2 2.32.10's `android-project` copy, byte for byte) | `android/gradle/wrapper/`, `android/gradlew`, `android/gradlew.bat` | Builds the Android app; the CI checks the jar is the known one | Apache-2.0 |
| [Marcellus](https://fonts.google.com/specimen/Marcellus) by Astigmatic and [Signika](https://fonts.google.com/specimen/Signika) by Anna Giedryś and the Signika Project Authors, cut down and renamed (`tools/gen_menu_fonts.py`) | `src/menu_fonts.h` | The Balthasar Menu's text | SIL OFL 1.1 ([the license](#the-menus-fonts-sil-open-font-license-11)) |

## Libraries fetched at build time (not in the repository)

| Library | Fetched by | Used for | License |
|---|---|---|---|
| [SDL2](https://github.com/libsdl-org/SDL) 2.32.10 | `tools/get_sdl2.ps1` (Linux/macOS: the system package; Android: its source, `tools/get_sdl2_src.ps1`) | Window, input, audio, the 2D presenter | zlib |
| [Dear ImGui](https://github.com/ocornut/imgui) 1.91.5 | `tools/get_imgui.ps1` / `tools/get_imgui.py` | The Balthasar Menu (drawing only) | MIT |
| [Vulkan-Headers](https://github.com/KhronosGroup/Vulkan-Headers) 1.3.296 | `tools/get_vulkan_headers.ps1` / `tools/get_vulkan_headers.py` | The optional Vulkan presenter | Apache-2.0 / MIT |

## Methodology

- **[snesrev/zelda3](https://github.com/snesrev/zelda3)** -- the model this project follows: a C re-implementation
  checked frame by frame against the original running in an embedded emulator, with the CPU-timing artefacts removed on
  both sides (`zelda_cpu_infra.c`'s deterministic RNG and one main-loop iteration per frame). Our "rule" for timing is
  their approach, adopted literally ([docs/DECISIONS.md](docs/DECISIONS.md)).
- **[Ship of Harkinian](https://github.com/HarbourMasters/Shipwright)** -- the example for the name and for the shape of
  an opt-in enhancement layer on top of a faithful port.

## Reverse-engineering references

Everything taken from these was treated as a *lead* and verified against the ROM and the oracle before use
([docs/METHODOLOGY.md](docs/METHODOLOGY.md)); none of their text or code is copied here except where stated.

- **[CTViewer](https://github.com/GitExl/CTViewer)** by GitExl (MIT) -- the data formats of scenes, tilesets, maps,
  sprites, text and scene scripts. `assets/lz.py`, `assets/script.py`, `assets/text.py` and `src/lz.c` are ports of its
  decoders (`lz_decompress.rs`, `scene_script_decoder.rs`, `text_decoder.rs`), later corrected against the ROM.
- **[ChronoRET](https://github.com/ThisIsAkill/ChronoRET)** by ThisIsAkill (MIT) -- a byte-exact matching
  disassembly of the US ROM with labelled, commented 65816 source, documented on its companion wiki
  [Kajar](https://thisisakill.github.io/Kajar-site/). `tools/chronoret.py` downloads one pinned commit of it into
  `build/` (nothing of it is tracked here) and looks up its routine names and notes by address; `tools/romdis.py`
  prints those names beside its listings. Used as a reading aid: every name and note is confirmed on the ROM and the
  oracle before it shapes the engine.
- **Michael Springer ("Evil Peer")**, author of Temporal Flux -- the reverse-engineered LZ compression format.
- **[ctrando](https://github.com/Pseudoarc/ctrando)** by Pseudoarc (MIT) -- battle data layouts (techs, attack
  animations, PC stats, memory map), used as leads.
- **[Eternal Nightmare](https://github.com/abyssonym/eternalnightmare)** by abyssonym -- referenced as an older
  randomizer's view of the data.
- **[Data Crystal / TCRF](https://datacrystal.tcrf.net/wiki/Chrono_Trigger)** -- enemy AI, tech and attack
  documentation, the RAM map.
- **[Chrono Compendium](https://www.chronocompendium.com/)**, Geiger's offset documents on romhacking.net, and the
  StrategyWiki / GameFAQs mechanics guides -- battle formulas and AI, as leads.
- **Bisqwit** -- the text encoding.

The list of community sources consulted for the battle system, with what was taken from each, is
[disasm/notes/community_leads.md](disasm/notes/community_leads.md).

## Tools

Built and tested with Visual Studio 2022 Build Tools (MSVC), CMake and Ninja on Windows; gcc/clang build the same
sources on Linux and macOS, and the Android NDK builds the Android app. Python 3 runs the asset pipeline and the test suite. Much of the reverse engineering, the C and the
documentation was written with [Claude Code](https://claude.com/claude-code) (Anthropic) under the project owner's
direction; the decision log records which choices were the owner's.

## The menu's fonts: SIL Open Font License 1.1

```text
Balthasar Menu fonts

The Balthasar Menu's text is drawn with cut-down, renamed copies of two fonts, both under the SIL Open Font License 1.1
below. "Balthasar Title" is cut from Marcellus; "Balthasar Body" and "Balthasar Bold" are cut from Signika
(tools/gen_menu_fonts.py).

Marcellus: Copyright (c) 2012, Brian J. Bonislawsky DBA Astigmatic (AOETI) (astigma@astigmatic.com), with Reserved Font Names "Marcellus"
Signika: Copyright 2018 The Signika Project Authors (https://github.com/googlefonts/Signika).

This Font Software is licensed under the SIL Open Font License, Version 1.1.
This license is copied below, and is also available with a FAQ at:
http://scripts.sil.org/OFL


-----------------------------------------------------------
SIL OPEN FONT LICENSE Version 1.1 - 26 February 2007
-----------------------------------------------------------

PREAMBLE
The goals of the Open Font License (OFL) are to stimulate worldwide
development of collaborative font projects, to support the font creation
efforts of academic and linguistic communities, and to provide a free and
open framework in which fonts may be shared and improved in partnership
with others.

The OFL allows the licensed fonts to be used, studied, modified and
redistributed freely as long as they are not sold by themselves. The
fonts, including any derivative works, can be bundled, embedded, 
redistributed and/or sold with any software provided that any reserved
names are not used by derivative works. The fonts and derivatives,
however, cannot be released under any other type of license. The
requirement for fonts to remain under this license does not apply
to any document created using the fonts or their derivatives.

DEFINITIONS
"Font Software" refers to the set of files released by the Copyright
Holder(s) under this license and clearly marked as such. This may
include source files, build scripts and documentation.

"Reserved Font Name" refers to any names specified as such after the
copyright statement(s).

"Original Version" refers to the collection of Font Software components as
distributed by the Copyright Holder(s).

"Modified Version" refers to any derivative made by adding to, deleting,
or substituting -- in part or in whole -- any of the components of the
Original Version, by changing formats or by porting the Font Software to a
new environment.

"Author" refers to any designer, engineer, programmer, technical
writer or other person who contributed to the Font Software.

PERMISSION & CONDITIONS
Permission is hereby granted, free of charge, to any person obtaining
a copy of the Font Software, to use, study, copy, merge, embed, modify,
redistribute, and sell modified and unmodified copies of the Font
Software, subject to the following conditions:

1) Neither the Font Software nor any of its individual components,
in Original or Modified Versions, may be sold by itself.

2) Original or Modified Versions of the Font Software may be bundled,
redistributed and/or sold with any software, provided that each copy
contains the above copyright notice and this license. These can be
included either as stand-alone text files, human-readable headers or
in the appropriate machine-readable metadata fields within text or
binary files as long as those fields can be easily viewed by the user.

3) No Modified Version of the Font Software may use the Reserved Font
Name(s) unless explicit written permission is granted by the corresponding
Copyright Holder. This restriction only applies to the primary font name as
presented to the users.

4) The name(s) of the Copyright Holder(s) or the Author(s) of the Font
Software shall not be used to promote, endorse or advertise any
Modified Version, except to acknowledge the contribution(s) of the
Copyright Holder(s) and the Author(s) or with their explicit written
permission.

5) The Font Software, modified or unmodified, in part or in whole,
must be distributed entirely under this license, and must not be
distributed under any other license. The requirement for fonts to
remain under this license does not apply to any document created
using the Font Software.

TERMINATION
This license becomes null and void if any of the above conditions are
not met.

DISCLAIMER
THE FONT SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO ANY WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT
OF COPYRIGHT, PATENT, TRADEMARK, OR OTHER RIGHT. IN NO EVENT SHALL THE
COPYRIGHT HOLDER BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
INCLUDING ANY GENERAL, SPECIAL, INDIRECT, INCIDENTAL, OR CONSEQUENTIAL
DAMAGES, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
FROM, OUT OF THE USE OR INABILITY TO USE THE FONT SOFTWARE OR FROM
OTHER DEALINGS IN THE FONT SOFTWARE.
```
