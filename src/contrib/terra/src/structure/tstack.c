#include "tstack.h"

#include "../talloc.h"
#include "../utility/tinteger.h"

struct TStack {
	TPtr *bottom;
	TPtr *top;		// the first free slot
	size_t size;
};

void TStackGrow(TStack *stack)
{
	size_t newsize = 2;

	if (stack->size) newsize = TIntegerUpperPowerOfTwo(stack->size + 1);
	TStackResize(stack, newsize);
}

void TStackShrink(TStack *stack)
{
	if (stack->top - stack->bottom > 1)
		TStackResize(stack, TIntegerUpperPowerOfTwo(stack->top - stack->bottom));
}

TStack *TStackNew(void)
{
	return TAllocZero(sizeof(TStack));
}

void TStackFree(TStack *stack, TFreeFunc func)
{
	if (stack) {
		TStackEmpty(stack, func);
		TFree(stack);
	}
}

void TStackEmpty(TStack *stack, TFreeFunc func)
{
	if (func)
		while (stack->top - stack->bottom > 0) func(TStackPop(stack));

	TFree(stack->bottom);
	stack->bottom = stack->top = 0;
	stack->size = 0;
}

void TStackPush(TStack *stack, TPtr data)
{
	if (TStackCount(stack) >= stack->size) TStackGrow(stack);
	*stack->top = data;
	stack->top++;
}

TPtr TStackPop(TStack *stack)
{
	if (stack->top != stack->bottom) {
		TPtr data = *--stack->top;
		if ((size_t) (stack->top - stack->bottom) <= stack->size >> 2) TStackShrink(stack);
		return data;
	}

	return 0;
}

void TStackResize(TStack *stack, size_t _size)
{
	if (_size > stack->size) {
		size_t len = stack->top - stack->bottom;
		void *nptr = TRAlloc(stack->bottom, _size * sizeof(TPtr));
		if (nptr) {
			stack->bottom = (TPtr *) nptr;
			stack->top = stack->bottom + len;
			stack->size = _size;
		}
	} else if (_size < stack->size) {
		void *nptr;
		size_t len = stack->top - stack->bottom;
		if (len > _size) return;
		nptr = TRAlloc(stack->bottom, _size * sizeof(TPtr));
		if (nptr) {
			stack->bottom = (TPtr *) nptr;
			stack->top = stack->bottom + len;
			stack->size = _size;
		}
	}
}

size_t TStackCount(TStack *stack)
{
	return stack->top - stack->bottom;
}
