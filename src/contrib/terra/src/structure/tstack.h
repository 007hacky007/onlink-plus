#ifndef __TSTACK__
#define __TSTACK__

#include "../tdefine.h"

typedef struct TStack TStack;

#ifdef __cplusplus
extern "C" {
#endif

TStack *TStackNew(void);
void TStackFree(TStack *stack, TFreeFunc func);
void TStackEmpty(TStack *stack, TFreeFunc func);

void TStackPush(TStack *stack, TPtr data);
TPtr TStackPop(TStack *stack);

void TStackResize(TStack *stack, size_t _size);
void TStackGrow(TStack *stack);
void TStackShrink(TStack *stack);

size_t TStackCount(TStack *stack);

#ifdef __cplusplus
}
#endif

#endif
