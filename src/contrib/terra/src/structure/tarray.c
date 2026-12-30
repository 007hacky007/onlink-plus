#include "tarray.h"

#include "../talloc.h"
#include "../utility/tinteger.h"

#include <errno.h>
#include <string.h>

#define TARRAY_FULL 0x97

static inline int TArrayGrow(TArray *context, size_t minsize)
{
	size_t newSize;

	if (context->size == (size_t) -1) {
		errno = TARRAY_FULL;
		return TARRAY_FULL;
	}

	newSize = TIntegerUpperPowerOfTwo(minsize);
	newSize = newSize < context->size ? (size_t) -1 : newSize;

	TArrayResize(context, newSize);
	return 0;
}

static inline void TArrayShrink(TArray *context)
{
	if (context->len <= context->size >> 2 && context->len)
		TArrayResize(context, TIntegerUpperPowerOfTwo(context->len));
}

TArray *TArrayNew(size_t size)
{
	TArray *context = TAlloc(sizeof(TArray));
	if (context) TArrayInit(context, size);
	return context;
}

void TArrayInit(TArray *context, size_t size)
{
	memset(context, 0, sizeof(TArray));
	if (size) TArrayResize(context, size);
}

void TArrayFree(TArray *context, TFreeFunc func)
{
	if (context) {
		TArrayEmpty(context, func);
		TFree(context->data);
		TFree(context);
	}
}

int TArrayResize(TArray *context, size_t _size)
{
	if (!context) return 0;

	if (_size) {
		if (context->size != _size) {
			TPtr nptr = TRAlloc(context->data, _size * sizeof(TPtr));
			if (!nptr) return ENOMEM;
			context->data = (TPtr *) nptr;

			if (_size > context->size)
				memset(context->data + context->size, 0, (_size - context->size) * sizeof(TPtr));
			else
				context->len = context->len < _size ? context->len : _size;

			context->size = _size;
		}
	} else {
		TFree(context->data);
		context->size = context->used = context->len = 0;
		context->data = 0;
	}

	return 0;
}

void TArrayEmpty(TArray *context, TFreeFunc func)
{
	if (func) {
		size_t i;
		for (i = 0; i < context->len && context->used; i++) {
			if (context->data[i]) {
				context->used--;
				func(context->data[i]);
				context->data[i] = 0;
			}
		}
	}

	context->len = 0;
}

size_t TArrayAppend(TArray *context, TPtr data)
{
	return TArrayInsert(context, data, context->len) ? (size_t) -1 : context->len - 1;
}

int TArrayInsert(TArray *context, TPtr data, size_t index)
{
	if (index + 1 > context->len) {
		if (index >= context->size) {
			int error = TArrayGrow(context, index + 1);
			if (error) return error;
		}
		context->len = index + 1;
	} else {
		context->len++;
		if (context->len > context->size) {
			int error = TArrayGrow(context, context->len);
			if (error) return error;
		}
		memmove(context->data + index + 1, context->data + index, (context->len - index - 1) * sizeof(TPtr));
	}

	context->used++;
	context->data[index] = data;
	return 0;
}

int TArrayReplace(TArray *context, TPtr data, size_t index)
{
	if (index + 1 > context->len) {
		if (index >= context->size) {
			int error = TArrayGrow(context, index + 1);
			if (error) return error;
		}
		context->len = index + 1;
		context->used++;
	} else if (!context->data[index])
		context->used++;

	context->data[index] = data;
	return 0;
}

TPtr TArrayRemove(TArray *context, size_t index)
{
	TPtr data;

	if (index >= context->len) return 0;

	data = context->data[index];
	if (data) context->used--;

	context->len--;
	if (index != context->len)
		memcpy(context->data + index, context->data + index + 1, (context->len - index) * sizeof(TPtr));

	TArrayShrink(context);
	return data;
}

TPtr TArrayRemoveClear(TArray *context, size_t index)
{
	TPtr data;

	if (index >= context->len) return 0;

	data = context->data[index];
	if (data) context->used--;
	context->data[index] = 0;
	return data;
}
