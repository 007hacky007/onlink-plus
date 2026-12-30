#include "talloc.h"

#include <errno.h>
#include <stdlib.h>

TPtr allocDef(size_t size)
{
	TPtr d = malloc(size);
	if (!d) errno = ENOMEM;
	return d;
}

TPtr allocZeroDef(size_t size)
{
	TPtr d = calloc(1, size);
	if (!d) errno = ENOMEM;
	return d;
}

TPtr rAllocDef(TPtr ptr, size_t size)
{
	if (size) {
		TPtr d = realloc(ptr, size);
		if (!d) errno = ENOMEM;
		return d;
	}

	TFree(ptr);
	return 0;
}

TPtr (*TAlloc)(size_t) = allocDef;
TPtr (*TAllocZero)(size_t) = allocZeroDef;
TPtr (*TRAlloc)(TPtr, size_t) = rAllocDef;
void (*TFree)(TPtr) = free;
