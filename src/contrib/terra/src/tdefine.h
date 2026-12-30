#ifndef __TDEFINE__
#define __TDEFINE__

// Basic types of terra, used by every other file.

#include <stdio.h>
#include <unistd.h>
#include <math.h>

typedef void *TPtr;
typedef const void *TCPtr;

typedef signed char int8;
typedef unsigned char uint8;
typedef unsigned short uint16;
typedef unsigned int uint32;
typedef int int32;
typedef long long int64;
typedef unsigned long long uint64;

typedef int64 TLInt;

typedef void (*TFreeFunc)(TPtr);
typedef TPtr (*TCopyFunc)(TCPtr);
typedef void (*TCopyInPlaceFunc)(TCPtr, TPtr);
typedef void (*TIterFunc)(TPtr);
typedef TPtr (*TDataIterFunc)(TPtr, TPtr);
typedef int32 (*TCompareFunc)(TCPtr, TCPtr);

typedef struct {
	unsigned char *data;
	size_t size;
} TBuffer;

#endif
