#define _GNU_SOURCE
#include "targparser.h"

#include "../talloc.h"
#include "../structure/tarray.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

typedef struct {
	const char *name;
	uint8 type;
	uint8 amount;
	uint8 def;
	const char *help;
	unsigned char used : 1;
} TArg;

typedef struct {
	TPtr param;
	size_t remainingParams;
	char paramtype;
	char paramdef;
} TParamHolder;

static struct {
	TArray *argFormat;
	TParamHolder ph;
	const char **argv;
	int argc;
	int idx;
} TArgParser;

void TArgParserInit(int argc, const char **argv)
{
	memset(&TArgParser, 0, sizeof(TArgParser));
	TArgParser.argFormat = TArrayNew(1);
	TArgParser.argc = argc - 1;
	TArgParser.argv = argv + 1;
}

void TArgParserDestroy(void)
{
	TArrayFree(TArgParser.argFormat, TFree);
	TFree(TArgParser.ph.param);
}

uint8 TArgParserAddArgument(const char *name, uint8 type, uint8 amount, uint8 def, const char *help)
{
	TArg *arg;

	if (TArgParser.argFormat->len >= 0xFE) {
		errno = 0x97;
		return 0xFF;
	}

	arg = TAlloc(sizeof(TArg));
	if (!arg) return 0xFF;

	arg->name = name;
	arg->type = type;
	arg->amount = amount;
	arg->def = def;
	arg->help = help;
	arg->used = 0;

	return TArrayAppend(TArgParser.argFormat, arg);
}

static inline unsigned char TArgParserIsSwitch(const char *arg)
{
	return *arg == '-';
}

static inline TArg *TArgParserMatchSwitch(const char *pattern, uint8 *index)
{
	TArg *c;
	void **data = TArgParser.argFormat->data;
	uint8 len = TArgParser.argFormat->len;
	uint8 idx;

	for (idx = 0; idx < len; idx++) {
		c = (TArg *) data[idx];
		if (c->name && !strcmp(c->name, pattern)) {
			*index = idx;
			return c;
		}
	}

	return 0;
}

static inline TArg *TArgParserMatchNonSwitch(uint8 *index)
{
	TArg *c;
	void **data = TArgParser.argFormat->data;
	uint8 len = TArgParser.argFormat->len;
	uint8 idx;

	for (idx = 0; idx < len; idx++) {
		c = (TArg *) data[idx];
		if (c->name && !TArgParserIsSwitch(c->name)) {
			*index = idx;
			return c;
		}
	}

	return 0;
}

static inline uint32 TArgParserNumData(int idx, uint32 limit)
{
	int peek = idx;
	uint32 amount = 0;

	while (peek < TArgParser.argc) {
		if (TArgParserIsSwitch(TArgParser.argv[peek])) break;
		amount++;
		peek++;
		if (amount >= limit) break;
	}

	return amount;
}

uint32 TArgParserAmountLimit(const char format)
{
	if (!format || format == '0') return 0;
	if (format == '?') return 1;
	if (format >= '0' && format <= '9') return format - '0';
	return TArgParser.argc - TArgParser.idx;
}

static inline unsigned char TArgParserIsAmountValid(const char format, uint32 amount)
{
	uint32 limit = TArgParserAmountLimit(format);

	if (format >= '0' && format <= '9') return amount == limit;
	return amount <= limit;
}

static inline unsigned char TArgParserIsTypeValid(const char type, const char *arg)
{
	if (type == 'd' || type == 'i') {
		if (*arg == '-') arg++;
		for (; *arg; arg++)
			if (*arg < '0' || *arg > '9') return 0;
	} else if (type == 'u') {
		for (; *arg; arg++)
			if (*arg < '0' || *arg > '9') return 0;
	} else if (type == 'x') {
		for (; *arg; arg++)
			if ((*arg < 'a' || *arg > 'f') && (*arg < '0' || *arg > '9')) return 0;
	} else if (type == 'X') {
		for (; *arg; arg++)
			if ((*arg < '0' || *arg > '9') && (*arg < 'A' || *arg > 'F')) return 0;
	} else if (type == 'f' || type == 'F') {
		unsigned char hasdot = 0;
		for (; *arg; arg++) {
			if ((*arg < '0' || *arg > '9') && (*arg != '.' || hasdot)) return 0;
			if (*arg == '.') hasdot = 1;
		}
	} else if (type == 'c') {
		if (!*arg || arg[1]) return 0;
	}

	return 1;
}

static inline unsigned char TArgParserCheck(TArg *pat, const char *arg)
{
	size_t i, ndata;
	size_t limit;

	if (pat->used) {
		errno = T_ARGPARSER_SWITCH_PATTERN_ALREADY_USED;
		return 0;
	}
	pat->used = 1;

	limit = TArgParserAmountLimit(pat->amount);
	ndata = TArgParserNumData(TArgParser.idx, limit);

	if (!TArgParserIsAmountValid(pat->amount, ndata)) {
		errno = T_ARGPARSER_INVALID_NUMBER_OF_ARGUMENTS;
		return 0;
	}

	for (i = 0; i < ndata; i++) {
		if (!TArgParserIsTypeValid(pat->type, TArgParser.argv[TArgParser.idx + i])) {
			errno = T_ARGPARSER_INVALID_ARGUMENTS;
			return 0;
		}
	}

	return 1;
}

static inline void TArgParserStoreParam(char type, char def, size_t amount)
{
	TFree(TArgParser.ph.param);
	TArgParser.ph.param = 0;
	TArgParser.ph.paramtype = type;
	TArgParser.ph.paramdef = def;
	TArgParser.ph.remainingParams = amount;
}

uint8 TArgParserNext(void)
{
	uint8 arg = 0;

	if (!TArgParser.argv || TArgParser.idx >= TArgParser.argc) {
		if (TArgParser.ph.param) {
			TFree(TArgParser.ph.param);
			TArgParser.ph.param = 0;
		}
		return 0xFF;
	}

	if (TArgParser.ph.remainingParams) {
		TArgParser.idx += TArgParser.ph.remainingParams;
		TArgParserStoreParam(0, 0, 0);
		if (TArgParser.idx >= TArgParser.argc) return arg;
	}

	{
		TArg *pat;
		const char *next = TArgParser.argv[TArgParser.idx];

		if (!next) {
			errno = EFAULT;
			return 0xFF;
		}

		if (TArgParserIsSwitch(next)) {
			pat = TArgParserMatchSwitch(next, &arg);
			TArgParser.idx++;
		} else
			pat = TArgParserMatchNonSwitch(&arg);

		if (!pat || !TArgParserCheck(pat, next)) return 0xFF;

		{
			size_t limit = TArgParserAmountLimit(pat->amount);
			size_t amount = TArgParserNumData(TArgParser.idx, limit);
			if (amount) TArgParserStoreParam(pat->type, pat->def, amount);
		}
	}

	return arg;
}

TCPtr TArgParserNextParameter(void)
{
	TCPtr data;
	const char *arg;
	char type = TArgParser.ph.paramtype;

	if (!TArgParser.ph.remainingParams) return 0;

	TFree(TArgParser.ph.param);
	arg = TArgParser.argv[TArgParser.idx];

	if (type == 'd' || type == 'i') {
		int *p = TAlloc(sizeof(int));
		TArgParser.ph.param = p;
		sscanf(arg, "%d", p);
		data = TArgParser.ph.param;
	} else if (type == 'u') {
		unsigned int *p = TAlloc(sizeof(unsigned int));
		TArgParser.ph.param = p;
		sscanf(arg, "%u", p);
		data = TArgParser.ph.param;
	} else if (type == 'x' || type == 'X') {
		unsigned int *p = TAlloc(sizeof(unsigned int));
		TArgParser.ph.param = p;
		sscanf(arg, type == 'x' ? "%x" : "%X", p);
		data = TArgParser.ph.param;
	} else if (type == 'f' || type == 'F') {
		double *p = TAlloc(sizeof(double));
		TArgParser.ph.param = p;
		sscanf(arg, "%lf", p);
		data = TArgParser.ph.param;
	} else if (type == 'c') {
		char *p = TAlloc(sizeof(char));
		TArgParser.ph.param = p;
		sscanf(arg, "%c", p);
		data = TArgParser.ph.param;
	} else {
		TArgParser.ph.param = 0;
		data = arg;
	}

	TArgParser.ph.remainingParams--;
	TArgParser.idx++;
	return data;
}
