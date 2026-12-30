#ifndef __TARRAY__
#define __TARRAY__

#include "../tdefine.h"

// A growing array of pointers.
typedef struct _TArray {
	TPtr *data;
	size_t size;	// slots allocated
	size_t used;	// slots that hold something
	size_t len;		// slots up to the last one in use
} TArray;

#ifdef __cplusplus
extern "C" {
#endif

TArray *TArrayNew(size_t size);
void TArrayInit(TArray *context, size_t size);
void TArrayFree(TArray *context, TFreeFunc func);

int TArrayResize(TArray *context, size_t _size);

void TArrayEmpty(TArray *context, TFreeFunc func);

size_t TArrayAppend(TArray *context, TPtr data);
int TArrayInsert(TArray *context, TPtr data, size_t index);
int TArrayReplace(TArray *context, TPtr data, size_t index);

static inline TPtr TArrayGet(const TArray *context, size_t index)
{
	return index < context->len ? context->data[index] : 0;
}

TPtr TArrayRemove(TArray *context, size_t index);
TPtr TArrayRemoveClear(TArray *context, size_t index);

#ifdef __cplusplus
}
#endif

#endif
