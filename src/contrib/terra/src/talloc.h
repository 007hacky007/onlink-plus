#ifndef __TALLOC__
#define __TALLOC__

#include "tdefine.h"

// Every allocation goes through these, so that a program can replace them.
extern TPtr (*TAlloc)(size_t);
extern TPtr (*TAllocZero)(size_t);
extern TPtr (*TRAlloc)(TPtr, size_t);
extern void (*TFree)(TPtr);

#endif
