#ifndef __TINTEGER__
#define __TINTEGER__

#include "../tdefine.h"

static inline size_t TIntegerUpperPowerOfTwo(size_t v)
{
	v--;
	v |= v >> 1;
	v |= v >> 2;
	v |= v >> 4;
	v |= v >> 8;
	v |= v >> 16;
	v |= v >> 32;
	return v + 1;
}

#endif
