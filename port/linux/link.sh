#!/bin/bash
# Links the game for players and the launcher. /objects holds the compiled game and its
# libraries, /port this repository's port directory, and
# /dialogs tinyfiledialogs, and /libraries what libraries.sh made. What a clean system may
# lack goes to /out/lib.
set -eu

build=/tmp/build
mkdir -p $build /out/lib /out/licences
gcc-7 -w -O2 -c /dialogs/tinyfiledialogs.c -o $build/dialogs.o
for name in owned/owned common/{places,zip,picture,files,sha1} game/start launcher/launcher; do
  g++-7 -std=c++17 -O2 -Wall -Wextra -Werror -I/port/owned -I/port/common -I/dialogs -I/tree/contrib/unrar \
    -c "/port/$name.cpp" -o "$build/$(basename "$name").o"
done
g++-7 -std=gnu++98 -O2 -w -I/port/compat/hash -I/tree/lib/mmgr -I/tree/lib/redshirt \
  -c /tree/lib/redshirt/hash.cpp -o $build/hash.o

# The game's own zlib serves libpng too. RPATH instead of RUNPATH: it counts for SDL as well.
g++-7 -s -L/libraries -Wl,--disable-new-dtags,-rpath,'$ORIGIN/lib' /objects/game/*.o /objects/libraries/*.o \
  $build/{start,owned,places,zip,picture,files,sha1,hash}.o -o /out/reconnected-game -lstdc++fs \
  -limage -lpng -lmixer -lmikmod -lvorbis -lsqlite3 /libraries/libSDL-1.2.so.0 -lGLU -lGL -lXrandr -lX11 -lpthread -ldl
g++-7 -s $build/{launcher,owned,places,zip,picture,files,dialogs}.o -o /out/uplink-reconnected -lstdc++fs

glu=$(ldd /out/reconnected-game | awk '$1 == "libGLU.so.1" { print $3 }')
cp -L "$glu" /libraries/*.so.0 /out/lib/
cp -L /usr/share/doc/libglu1-mesa/copyright /out/licences/GLU.txt
