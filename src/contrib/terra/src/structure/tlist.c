#include "tlist.h"

#include "../talloc.h"

#include <string.h>

TSListNode *TSListNodeNew(TCPtr data)
{
	TSListNode *node = TAllocZero(sizeof(TSListNode));
	if (node) node->data = data;
	return node;
}

static inline TSListNode *TSListFetch(TSList *context, size_t index)
{
	if (index >= context->len) return 0;

	if (index < context->previous.index) {
		context->previous.node = context->head;
		context->previous.index = index;
	} else {
		size_t distance = index - context->previous.index;
		context->previous.index = index;
		index = distance;
	}

	while (context->previous.node && index--) context->previous.node = context->previous.node->next;
	return context->previous.node;
}

TSList *TSListNew(void)
{
	return TAllocZero(sizeof(TSList));
}

void TSListInit(TSList *context)
{
	if (context) memset(context, 0, sizeof(TSList));
}

void TSListFree(TSList *context, TFreeFunc func)
{
	if (context) {
		TSListEmpty(context, func);
		TFree(context);
	}
}

void TSListEmpty(TSList *context, TFreeFunc func)
{
	if (context) {
		while (context->head) {
			TSListNode *remove = context->head;
			if (func) func((TPtr) remove->data);
			context->head = context->head->next;
			TFree(remove);
		}
		TSListInit(context);
	}
}

int TSListInsert(TSList *context, TCPtr data, size_t index)
{
	TSListNode *newnode = TSListNodeNew(data);
	if (!newnode) return 1;

	if (!context->head) {
		context->head = context->end = newnode;
		context->previous.index = 0;
	} else if (index >= context->len) {
		context->end->next = newnode;
		context->end = newnode;
		context->previous.index = context->len;
	} else if (index == 0) {
		newnode->next = context->head;
		context->head = newnode;
		context->previous.index = 0;
	} else {
		TSListFetch(context, index - 1);
		newnode->next = context->previous.node->next;
		context->previous.node->next = newnode;
		context->previous.index++;
	}

	context->previous.node = newnode;
	context->len++;
	return 0;
}

TPtr TSListForeachData(const TSList *context, TDataIterFunc func, TPtr userData)
{
	if (context && func) {
		TSListNode *cur = context->head;
		while (cur) {
			TPtr value = func((TPtr) cur->data, userData);
			if (value) return value;
			cur = cur->next;
		}
	}
	return 0;
}

static inline void TSListMergeInsert(TSList *mlist, TSList *sublist)
{
	if (!mlist->previous.node) {
		mlist->previous.node = mlist->end = mlist->head = sublist->head;
	} else {
		mlist->previous.node->next = sublist->head;
		mlist->previous.node = mlist->end = sublist->head;
		mlist->previous.index++;
	}
	mlist->len++;

	sublist->head = sublist->head->next;
	sublist->len--;
}

void TSListMerge(TSList *mlist, TSList *left, TSList *right, TCompareFunc func)
{
	while (left->len || right->len) {
		if (left->len && right->len)
			TSListMergeInsert(mlist, func(left->head->data, right->head->data) ? right : left);
		else if (left->len)
			TSListMergeInsert(mlist, left);
		else
			TSListMergeInsert(mlist, right);
	}
}

void TSListSort(TSList *context, TCompareFunc func)
{
	TSList left, right;
	size_t middle;

	if (!context || context->len <= 1) return;

	TSListInit(&left);
	TSListInit(&right);

	middle = left.len = context->len / 2;
	TSListFetch(context, middle - 1);
	left.end = context->previous.node;
	left.previous.node = left.head = context->head;

	right.previous.node = right.head = left.end->next;
	right.end = context->end;
	right.len = context->len - middle;
	left.end->next = 0;

	TSListInit(context);
	TSListSort(&left, func);
	TSListSort(&right, func);
	TSListMerge(context, &left, &right, func);
}

static void TSListRemovePtrFrom(TSList *context, TSListNode *origin)
{
	TSListNode *next;

	if (!origin) {
		if (context->end == context->head) context->end = 0;

		next = context->head->next;
		TFree(context->head);
		context->head = next;
		context->len--;

		if (!context->previous.index) context->previous.node = next;
		else context->previous.index--;
	} else {
		if (context->end == origin->next) context->end = origin;

		next = origin->next->next;
		TFree(origin->next);
		origin->next = next;
		context->len--;
	}
}

TPtr TSListPopIndex(TSList *context, size_t index)
{
	TCPtr data = 0;

	if (index == 0) {
		if (context->head) {
			data = context->head->data;
			TSListRemovePtrFrom(context, 0);
		}
	} else {
		TSListNode *n = TSListFetch(context, index - 1);
		if (n && n->next) {
			data = n->next->data;
			TSListRemovePtrFrom(context, n);
		}
	}
	return (TPtr) data;
}

int TSListRemove(TSList *context, TCPtr data)
{
	TSListNode *cur, *origin = 0;

	if (!context) return 0;

	for (cur = context->head; cur; origin = cur, cur = cur->next) {
		if (cur->data == data) {
			TSListRemovePtrFrom(context, origin);
			return 1;
		}
	}
	return 0;
}
