# The game for macOS and Windows. `modtools port build` calls this and writes the file
# with the names of all sources (MOD_SOURCES). Linux is built with `modtools link`.
cmake_minimum_required ( VERSION 3.24 )
set ( CMAKE_OSX_DEPLOYMENT_TARGET 11.0 CACHE STRING "" )
project ( UplinkReconnected LANGUAGES C CXX )
if ( APPLE )
	enable_language ( OBJC )
	set ( CMAKE_BUILD_WITH_INSTALL_RPATH ON )
	set ( CMAKE_INSTALL_RPATH "@executable_path/../Frameworks" )
else ()
	enable_language ( RC )
endif ()

set ( CMAKE_CXX_STANDARD 17 )
set ( CMAKE_CXX_EXTENSIONS ON )
set ( CMAKE_POSITION_INDEPENDENT_CODE ON )
include ( ${MOD_SOURCES} )

# The code of the game counts on these flags
add_compile_options ( -O2 -fno-strict-aliasing )
# No path of the computer it was built on may stand in the program
add_compile_options ( $<$<NOT:$<COMPILE_LANGUAGE:RC>>:-ffile-prefix-map=${WORKSPACE}/=> )

# What GCC 7 only warned about is an error today
set ( OLD_C -Wno-implicit-int -Wno-implicit-function-declaration -Wno-int-conversion
	-Wno-incompatible-pointer-types -Wno-return-mismatch )

# SDL 2, and the functions of SDL 1.2 on top of it. They are found at run time.
set ( SDL_STATIC OFF CACHE BOOL "" )
set ( SDL_TEST OFF CACHE BOOL "" )
set ( SDL2_DISABLE_INSTALL ON CACHE BOOL "" )
add_subdirectory ( ${LIB_SDL2} sdl2 EXCLUDE_FROM_ALL )
set ( SDL2_INCLUDE_DIR ${LIB_SDL2}/include CACHE PATH "" )
set ( SDL2_INCLUDE_DIRS ${LIB_SDL2}/include )
set ( CMAKE_DISABLE_FIND_PACKAGE_SDL2 ON )  # never the one of the system
set ( SDL12TESTS OFF CACHE BOOL "" )
set ( SDL12DEVEL OFF CACHE BOOL "" )
add_subdirectory ( ${LIB_sdl12-compat} sdl12 EXCLUDE_FROM_ALL )

add_library ( sdl12_headers INTERFACE )
target_include_directories ( sdl12_headers INTERFACE ${CMAKE_BINARY_DIR}/headers ${CMAKE_BINARY_DIR}/headers/SDL )
file ( GLOB HEADERS ${LIB_sdl12-compat}/include/SDL/*.h )
foreach ( HEADER ${HEADERS} ${LIB_SDL_mixer}/SDL_mixer.h ${LIB_SDL_image}/SDL_image.h )
	get_filename_component ( NAME ${HEADER} NAME )
	configure_file ( ${HEADER} ${CMAKE_BINARY_DIR}/headers/SDL/${NAME} COPYONLY )
endforeach ()

# Music: Uplink's songs are UNI files, which MikMod plays
set ( LIBMIKMOD_MAJOR_VERSION 3 )
set ( LIBMIKMOD_MINOR_VERSION 1 )
set ( LIBMIKMOD_MICRO_VERSION 12 )
set ( DOES_NOT_HAVE_SIGNED "" )
# It is part of the program here, no DLL, and needs nothing of windows.h
file ( READ ${MIKMOD}/include/mikmod.h.in MIKMOD_HEADER )
string ( REPLACE "defined WIN32 && defined _DLL" "0" MIKMOD_HEADER "${MIKMOD_HEADER}" )
string ( REPLACE "#ifdef WIN32\n#define WIN32_LEAN_AND_MEAN" "#if 0\n#define WIN32_LEAN_AND_MEAN" MIKMOD_HEADER "${MIKMOD_HEADER}" )
string ( CONFIGURE "${MIKMOD_HEADER}" MIKMOD_HEADER @ONLY )
file ( CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/mikmod/mikmod.h CONTENT "${MIKMOD_HEADER}" @ONLY )
file ( CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/mikmod/mikmod_build.h CONTENT "${MIKMOD_HEADER}" @ONLY )
file ( GLOB MIKMOD_FILES ${MIKMOD}/loaders/*.c ${MIKMOD}/mmio/*.c ${MIKMOD}/playercode/*.c )
add_library ( mikmod STATIC ${MIKMOD_FILES} ${MIKMOD}/drivers/drv_nos.c )
target_include_directories ( mikmod PUBLIC ${CMAKE_BINARY_DIR}/mikmod PRIVATE ${MIKMOD}/include )
target_compile_definitions ( mikmod PUBLIC MIKMOD_STATIC PRIVATE MIKMOD_H HAVE_UNISTD_H HAVE_FCNTL_H HAVE_LIMITS_H HAVE_STRDUP
	_MM_MALLOC_H_INCLUDED )  # it has a function with the name of the compiler's _mm_malloc
target_compile_options ( mikmod PRIVATE -w -UWIN32 -std=gnu89 ${OLD_C} )

# Recordings are Ogg Vorbis. Only what decodes them
set ( VORBIS ${LIB_libvorbis}/lib )
set ( VORBIS_FILES mdct smallft block envelope window lsp lpc analysis synthesis psy info floor1 floor0 res0 mapping0
	registry codebook sharedbook lookup bitrate vorbisfile )
list ( TRANSFORM VORBIS_FILES PREPEND ${VORBIS}/ )
list ( TRANSFORM VORBIS_FILES APPEND .c )
add_library ( vorbis STATIC ${VORBIS_FILES} ${LIB_libogg}/src/bitwise.c ${LIB_libogg}/src/framing.c )
target_include_directories ( vorbis PUBLIC ${LIB_libogg}/include ${LIB_libvorbis}/include PRIVATE ${VORBIS} )
target_compile_options ( vorbis PRIVATE -w ${OLD_C} )

set ( MIXER ${LIB_SDL_mixer} )
add_library ( mixer STATIC ${MIXER}/mixer.c ${MIXER}/music.c ${MIXER}/music_mod.c ${MIXER}/dynamic_mod.c
	${MIXER}/music_ogg.c ${MIXER}/dynamic_ogg.c ${CMAKE_SOURCE_DIR}/common/recording.c
	${MIXER}/load_aiff.c ${MIXER}/load_voc.c ${MIXER}/load_ogg.c ${MIXER}/load_flac.c ${MIXER}/wavestream.c
	${MIXER}/effects_internal.c ${MIXER}/effect_position.c ${MIXER}/effect_stereoreverse.c )
target_compile_definitions ( mixer PRIVATE MOD_MUSIC WAV_MUSIC OGG_MUSIC
	ov_open_callbacks=recording_open ov_info=recording_info ov_read=recording_read )  # see common/recording.c
target_compile_options ( mixer PRIVATE -w -std=gnu89 ${OLD_C} )
target_link_libraries ( mixer PUBLIC sdl12_headers mikmod vorbis )

# This zlib takes every Mac for Mac OS 9 and removes fdopen, unless the name is defined
if ( APPLE )
	add_compile_definitions ( fdopen=fdopen )
endif ()

# The libraries inside the game. modtools/libraries.py has the lists.
foreach ( LIBRARY ${MOD_LIBRARIES} )
	add_library ( ${LIBRARY} STATIC ${${LIBRARY}_FILES} )
	target_include_directories ( ${LIBRARY} PRIVATE ${${LIBRARY}_INCLUDES} )
	target_compile_options ( ${LIBRARY} PRIVATE ${${LIBRARY}_FLAGS} $<$<COMPILE_LANGUAGE:C>:-std=gnu11> $<$<COMPILE_LANGUAGE:C>:${OLD_C}> )
	if ( APPLE )
		target_include_directories ( ${LIBRARY} PRIVATE compat/mac )
	else ()
		target_include_directories ( ${LIBRARY} PRIVATE compat/windows )
	endif ()
endforeach ()

target_link_libraries ( FTGL PRIVATE freetype )

file ( COPY ${LIB_libpng}/scripts/pnglibconf.h.prebuilt DESTINATION ${CMAKE_BINARY_DIR}/png )
file ( RENAME ${CMAKE_BINARY_DIR}/png/pnglibconf.h.prebuilt ${CMAKE_BINARY_DIR}/png/pnglibconf.h )
file ( GLOB PNG_FILES ${LIB_libpng}/png*.c )
list ( FILTER PNG_FILES EXCLUDE REGEX "pngtest.c$" )
add_library ( png STATIC ${PNG_FILES} )
target_include_directories ( png PUBLIC ${LIB_libpng} ${CMAKE_BINARY_DIR}/png PRIVATE ${ZLIB_SOURCE} )
target_compile_definitions ( png PRIVATE PNG_ARM_NEON_OPT=0 PNG_INTEL_SSE_OPT=0 )
target_link_libraries ( png PUBLIC zlib )

add_library ( image STATIC ${LIB_SDL_image}/IMG.c ${LIB_SDL_image}/IMG_png.c ${LIB_SDL_image}/IMG_bmp.c
	${LIB_SDL_image}/IMG_gif.c ${LIB_SDL_image}/IMG_jpg.c ${LIB_SDL_image}/IMG_lbm.c ${LIB_SDL_image}/IMG_pcx.c
	${LIB_SDL_image}/IMG_pnm.c ${LIB_SDL_image}/IMG_tga.c ${LIB_SDL_image}/IMG_tif.c ${LIB_SDL_image}/IMG_webp.c
	${LIB_SDL_image}/IMG_xcf.c ${LIB_SDL_image}/IMG_xpm.c ${LIB_SDL_image}/IMG_xv.c )
target_compile_definitions ( image PRIVATE LOAD_PNG LOAD_BMP LOAD_TGA SDL_IMAGE_USE_COMMON_BACKEND )
target_compile_options ( image PRIVATE -w -std=gnu89 ${OLD_C} )
target_link_libraries ( image PUBLIC sdl12_headers png )

add_library ( sqlite STATIC ${LIB_sqlite}/sqlite3.c )
target_include_directories ( sqlite PUBLIC ${LIB_sqlite} )
target_compile_definitions ( sqlite PRIVATE SQLITE_OMIT_LOAD_EXTENSION )

# The check for Uplink and the folders, for the game and the launcher
add_library ( common STATIC owned/owned.cpp common/places.cpp common/zip.cpp
	common/picture.cpp common/files.cpp common/sha1.cpp )
target_include_directories ( common PUBLIC owned common )

# The game
add_executable ( reconnected-game ${MOD_GAME_FILES} game/start.cpp compat/screens.c )
add_dependencies ( reconnected-game SDL2 )
target_include_directories ( reconnected-game BEFORE PRIVATE ${MOD_GAME_INCLUDES} )
target_compile_definitions ( reconnected-game PRIVATE ${MOD_GAME_DEFINITIONS} MOD_PORT )
target_compile_options ( reconnected-game PRIVATE -w $<$<COMPILE_LANGUAGE:CXX>:-std=gnu++14> )
set_source_files_properties ( game/start.cpp PROPERTIES COMPILE_OPTIONS "-std=gnu++17" )
target_link_libraries ( reconnected-game PRIVATE common ${MOD_LIBRARIES} mixer image sqlite SDL )

if ( APPLE )
	target_include_directories ( reconnected-game BEFORE PRIVATE compat/mac )
	target_compile_definitions ( reconnected-game PRIVATE GL_SILENCE_DEPRECATION )
	target_link_libraries ( reconnected-game PRIVATE "-framework OpenGL" )
else ()
	target_include_directories ( reconnected-game BEFORE PRIVATE compat/windows )
	target_compile_definitions ( reconnected-game PRIVATE WIN32 )
	target_compile_options ( reconnected-game PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-fpermissive>
		"SHELL:-include ${CMAKE_CURRENT_SOURCE_DIR}/compat/windows_game.h" )
	target_link_libraries ( reconnected-game PRIVATE opengl32 glu32 ws2_32 winmm gdi32 advapi32 pthread -static )
endif ()

# Instead of UnRAR's header, which only the check of saved games wants
target_include_directories ( reconnected-game BEFORE PRIVATE compat/hash )

# The launcher
add_library ( dialogs STATIC ${LIB_tinyfiledialogs}/tinyfiledialogs.c )
target_include_directories ( dialogs PUBLIC ${LIB_tinyfiledialogs} )
target_compile_options ( dialogs PRIVATE -w )
if ( WIN32 )
	target_include_directories ( dialogs BEFORE PRIVATE compat/spelling )
endif ()
add_executable ( launcher launcher/launcher.cpp )
set_target_properties ( launcher PROPERTIES OUTPUT_NAME uplink-reconnected )
target_compile_options ( launcher PRIVATE -Wall -Wextra )
target_link_libraries ( launcher PRIVATE common dialogs )

if ( WIN32 )
	target_sources ( launcher PRIVATE launcher/launcher.rc )
	target_sources ( reconnected-game PRIVATE launcher/launcher.rc )
	target_link_libraries ( launcher PRIVATE ole32 comdlg32 shell32 uuid -static -mwindows )
	target_link_libraries ( reconnected-game PRIVATE -mwindows )
endif ()
