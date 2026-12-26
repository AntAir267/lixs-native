#!/bin/bash
# tools/release/build.sh TARGET STAGE: LEGO Island Xtreme Stunts' hook for the AntTools packager (AntTools release/hooks/antistatic.sh)
set -euo pipefail
TK=third_party/antistatic
DM=$TK/third_party/dmusic
PROGRAM=lixs
DXVK=lixs
RT_OBJS=("build/obj/rt_*.o" "build/obj/at_*.o" "build/obj/dm/src/*.o" "build/obj/dm/src/*/*.o" "build/obj/dm/vendor/*/*.o")
HEADERS=($TK/runtime/cpu/*.h $TK/runtime/win32/runtime.h runtime/port.h)
BUILDS=(builds/lixs.py)
INCLUDES=(runtime $TK/runtime/win32 $TK/runtime/cpu $TK/runtime/rewrite)
GEN_FLAGS="-frounding-math -O2 -w -DCPU_FAST_MEM"
MAKE_ARGS=()
LINK_LIBS=(-lz)
. "$ANT_REL_HOOKS/antistatic.sh"
mkdir -p "$B/licenses"
TSF=$DM/LICENSE.TinySoundFont; [ -f "$TSF" ] || TSF=tools/release/LICENSE.TinySoundFont        # (AntiStatic has it from v0.2.71 on)
{ cat "$DM/LICENSE.md"; printf '\n\n'; cat "$TSF"; } > "$B/licenses/dmusic-LICENSE.txt"   # (GothicKit dmusic, with its TinySoundFont)
