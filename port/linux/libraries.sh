#!/bin/bash
# Makes the libraries of the Linux version from the sources that port/libraries.txt
# names, the same as for the other systems. /lib-sources holds them by name, /mikmod is the
# source inside SDL_mixer, /zlib the one of the game. The results go to /out.
set -eu
jobs=6
flags=(-O2 -fPIC -w -fno-strict-aliasing)
work=/tmp/work
mkdir -p $work/headers/SDL $work/mikmod $work/png
cd $work

# SDL 2 opens the libraries for sound and windows when it needs them
cp -r /lib-sources/SDL2 sdl2 && cd sdl2
chmod +x configure build-scripts/*
CC=gcc-7 CXX=g++-7 ./configure --disable-static --enable-sdl2-config=no > configure.log || { tail -50 configure.log; exit 1; }
make -j$jobs > make.log 2>&1 || { tail -50 make.log; exit 1; }
cp -L build/.libs/libSDL2-2.0.so.0 /out/
cd ..

# RPATH, so that it finds SDL 2 beside itself
gcc-7 "${flags[@]}" -shared -D_REENTRANT -I/lib-sources/SDL2/include \
  /lib-sources/sdl12-compat/src/SDL12_compat.c -Wl,-soname,libSDL-1.2.so.0 \
  -Wl,--disable-new-dtags,-rpath,'$ORIGIN' -ldl -o /out/libSDL-1.2.so.0
strip --strip-unneeded /out/*.so.0

archive() { # NAME FLAG... -- FILE...
  local name=$1 own=()
  shift
  while [ "$1" != -- ]; do own+=("$1"); shift; done
  shift
  mkdir "$name.objects"
  for file; do echo "$file"; done | xargs -P $jobs -I{} bash -c \
    'gcc-7 "${@:3}" -c "$1" -o "$2/$(basename "$1").o"' _ {} "$name.objects" "${flags[@]}" "${own[@]}"
  ar rcs "/out/lib$name.a" "$name.objects"/*.o
}

cp /lib-sources/sdl12-compat/include/SDL/*.h /lib-sources/SDL_mixer/SDL_mixer.h \
  /lib-sources/SDL_image/SDL_image.h headers/SDL/
sdl=(-Iheaders -Iheaders/SDL)

for name in mikmod mikmod_build; do
  sed -e 's/@LIBMIKMOD_MAJOR_VERSION@/3/; s/@LIBMIKMOD_MINOR_VERSION@/1/; s/@LIBMIKMOD_MICRO_VERSION@/12/; s/@DOES_NOT_HAVE_SIGNED@//' \
    /mikmod/include/mikmod.h.in > mikmod/$name.h
done
archive mikmod -std=gnu89 -Imikmod -I/mikmod/include -DMIKMOD_H -DHAVE_UNISTD_H -DHAVE_FCNTL_H \
  -DHAVE_LIMITS_H -DHAVE_STRDUP -- /mikmod/{loaders,mmio,playercode}/*.c /mikmod/drivers/drv_nos.c
sources() { local folder=$1; shift; printf "$folder/%s.c\n" "$@"; }
# Recordings are Ogg Vorbis. Its configure would only write this header
mkdir -p ogg/ogg
echo '#include <stdint.h>
typedef int16_t ogg_int16_t; typedef uint16_t ogg_uint16_t; typedef int32_t ogg_int32_t;
typedef uint32_t ogg_uint32_t; typedef int64_t ogg_int64_t; typedef uint64_t ogg_uint64_t;' > ogg/ogg/config_types.h
vorbis=(-Iogg -I/lib-sources/libogg/include -I/lib-sources/libvorbis/include)
mapfile -t files < <(sources /lib-sources/libvorbis/lib mdct smallft block envelope window lsp lpc analysis \
  synthesis psy info floor1 floor0 res0 mapping0 registry codebook sharedbook lookup bitrate vorbisfile)
archive vorbis "${vorbis[@]}" -I/lib-sources/libvorbis/lib -- "${files[@]}" /lib-sources/libogg/src/{bitwise,framing}.c

mapfile -t files < <(sources /lib-sources/SDL_mixer mixer music music_mod dynamic_mod music_ogg dynamic_ogg load_aiff \
  load_voc load_ogg load_flac wavestream effects_internal effect_position effect_stereoreverse)
archive mixer -std=gnu89 "${sdl[@]}" -Imikmod "${vorbis[@]}" -DMOD_MUSIC -DWAV_MUSIC -DOGG_MUSIC \
  -Dov_open_callbacks=recording_open -Dov_info=recording_info -Dov_read=recording_read -- "${files[@]}" /tree/common/recording.c

cp /lib-sources/libpng/scripts/pnglibconf.h.prebuilt png/pnglibconf.h
mapfile -t files < <(ls /lib-sources/libpng/png*.c | grep -v pngtest)
archive png -I/lib-sources/libpng -Ipng -I/zlib -DPNG_INTEL_SSE_OPT=0 -- "${files[@]}"
mapfile -t files < <(ls /lib-sources/SDL_image/IMG*.c)
archive image -std=gnu89 "${sdl[@]}" -I/lib-sources/libpng -Ipng -I/zlib -DLOAD_PNG -DLOAD_BMP -DLOAD_TGA -- "${files[@]}"
archive sqlite3 -DSQLITE_OMIT_LOAD_EXTENSION -- /lib-sources/sqlite/sqlite3.c
