set ( CMAKE_SYSTEM_NAME Windows )
set ( CMAKE_SYSTEM_PROCESSOR x86_64 )
# Debian and Ubuntu have two kinds, the one with threads is not the usual one
find_program ( CMAKE_C_COMPILER NAMES x86_64-w64-mingw32-gcc-posix x86_64-w64-mingw32-gcc REQUIRED )
find_program ( CMAKE_CXX_COMPILER NAMES x86_64-w64-mingw32-g++-posix x86_64-w64-mingw32-g++ REQUIRED )
set ( CMAKE_RC_COMPILER x86_64-w64-mingw32-windres )
set ( CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER )
set ( CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY )
set ( CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY )
