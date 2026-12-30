#ifndef __TLIST__
#define __TLIST__

#include "../tdefine.h"

typedef struct _TSListNode {
	struct _TSListNode *next;
	TCPtr data;
} TSListNode;

typedef struct TSListPosition {
	TSListNode *node;
	size_t index;
} TSListPosition;

// A list with links in one direction. It remembers the last place it looked at.
typedef struct _TSList {
	TSListNode *head;
	TSListNode *end;
	size_t len;
	TSListPosition previous;
} TSList;

#ifdef __cplusplus
extern "C" {
#endif

TSList *TSListNew(void);
void TSListInit(TSList *context);
void TSListFree(TSList *context, TFreeFunc func);
void TSListEmpty(TSList *context, TFreeFunc func);

int TSListInsert(TSList *context, TCPtr data, size_t index);

TPtr TSListForeachData(const TSList *context, TDataIterFunc func, TPtr userData);

void TSListMerge(TSList *mlist, TSList *left, TSList *right, TCompareFunc func);
void TSListSort(TSList *context, TCompareFunc func);

TPtr TSListPopIndex(TSList *context, size_t index);
int TSListRemove(TSList *context, TCPtr data);

#ifdef __cplusplus
}
#endif

#endif
