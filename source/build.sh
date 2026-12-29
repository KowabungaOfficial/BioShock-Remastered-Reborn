#!/bin/sh
# Builds out/d3d11.dll (the mod) for 32-bit Windows with MinGW-w64 (i686-w64-mingw32-g++, from any OS).
# Run ./get-deps.sh first.
set -e
cd "$(dirname "$0")"; HERE=$(pwd)
MH=${MH:-$HERE/deps/minhook}; SDL=${SDL:-$HERE/deps/sdl3}; GMH=${GMH:-$HERE/deps/gmh}
[ -f "$MH/src/hook.c" ] && [ -f "$SDL/lib/libSDL3.a" ] || { echo "Run ./get-deps.sh first"; exit 1; }
mkdir -p out/obj
CXX="i686-w64-mingw32-g++"
FLAGS="-O2 -std=c++17 -msse2 -mfpmath=sse -mincoming-stack-boundary=2 -fno-strict-aliasing -DNOMINMAX -DWIN32_LEAN_AND_MEAN -I$SDL/include -I$MH/include -I$GMH -Wall -Wno-unused-function -Wno-missing-field-initializers -Wno-invalid-offsetof -Wno-misleading-indentation -Wno-cast-function-type"
OBJS=""; NEW=$(ls -t src/*.h src/*.inc 2>/dev/null | head -1)
for f in src/*.cpp; do
  o=out/obj/$(basename $f .cpp).o
  if [ ! -f $o ] || [ $f -nt $o ] || [ "$NEW" -nt $o ]; then echo "$CXX $FLAGS -c $f -o $o"; fi
done | xargs -P 2 -I{} sh -c '{}'
for f in src/*.cpp; do OBJS="$OBJS out/obj/$(basename $f .cpp).o"; done
for f in $MH/src/buffer.c $MH/src/hook.c $MH/src/trampoline.c $MH/src/hde/hde32.c; do
  o=out/obj/mh_$(basename $f .c).o
  [ -f $o ] || i686-w64-mingw32-gcc -O2 -I$MH/include -c $f -o $o
  OBJS="$OBJS $o"
done
$CXX -shared -o out/d3d11-sym.dll $OBJS src/d3d11.def -static -static-libgcc -static-libstdc++ \
  -L$SDL/lib -lSDL3 -lsetupapi -lwinmm -limm32 -lole32 -loleaut32 -lversion -luuid -ladvapi32 -lshell32 -lshlwapi -luser32 -lgdi32 -ldwmapi -lpsapi -lcfgmgr32 -lhid -ldxguid \
  -Wl,--enable-stdcall-fixup -Wl,--kill-at
i686-w64-mingw32-strip -o out/d3d11.dll out/d3d11-sym.dll
ls -la out/d3d11.dll
