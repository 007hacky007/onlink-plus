#include "ttokenizer.h"

#include "tstring.h"
#include "../talloc.h"

#include <errno.h>
#include <string.h>

#define TTOKENIZER_BUFFER 512

enum TTOKENIZER_FLAGS {
	TTOKENIZER_FREE_INPUT = 1,
	TTOKENIZER_SKIP_EMPTY = 2,
	TTOKENIZER_EMPTY = 4,		// the stream gave nothing more
	TTOKENIZER_OVERFLOW = 8,	// a part may be longer than the buffer
	TTOKENIZER_FREE_TOKEN = 0x80
};

struct TTokenizer {
	TStream *content;
	uint8 flags;

	const char *separators;
	char escapeChar;
	char *control;

	const char *leadStrip;
	const char *trailStrip;

	unsigned char *buffer;
	const unsigned char *token;
	size_t bSize;
	size_t used;
	size_t offset;
};

static inline void TTokenizerBufferize(TTokenizer *context, size_t remainingSize)
{
	size_t size = context->bSize - remainingSize - 1;

	context->used = TStreamReadBlock(context->content, context->buffer + remainingSize, size);
	if (context->used) context->flags &= ~TTOKENIZER_EMPTY;
	else context->flags |= TTOKENIZER_EMPTY;

	context->used += remainingSize;
	context->buffer[context->used] = 0;
}

static inline char TTokenizerSetupBuffer(TTokenizer *context)
{
	if (!context->buffer) {
		size_t tSize = TStreamSize(context->content);

		context->bSize = TTOKENIZER_BUFFER;
		if (tSize && tSize + 1 < context->bSize) context->bSize = tSize + 1;

		context->buffer = TAlloc(context->bSize);
		TTokenizerBufferize(context, 0);
		context->buffer[context->bSize - 1] = 0;
		return context->bSize != 0;
	}

	return 1;
}

TTokenizer *TTokenizerNew(TStream *input, int8 freeInput)
{
	TTokenizer *tokenizer;

	if (!input) {
		errno = EFAULT;
		return 0;
	}

	tokenizer = TAllocZero(sizeof(TTokenizer));
	if (tokenizer) {
		tokenizer->content = input;
		tokenizer->flags |= freeInput ? TTOKENIZER_FREE_INPUT : 0;
	}
	return tokenizer;
}

void TTokenizerFree(TTokenizer *context)
{
	if (context) {
		if (context->flags & TTOKENIZER_FREE_INPUT) TStreamFree(context->content);
		if (context->flags & TTOKENIZER_FREE_TOKEN) TFree((TPtr) context->token);
		TFree(context->control);
		TFree(context->buffer);
		TFree(context);
	}
}

void TTokenizerSkipEmpty(TTokenizer *context, int8 skip)
{
	if (!context) {
		errno = EFAULT;
		return;
	}

	context->flags &= ~TTOKENIZER_SKIP_EMPTY;
	if (skip) context->flags |= TTOKENIZER_SKIP_EMPTY;
}

void TTokenizerSetSeparators(TTokenizer *context, const char *separators)
{
	if (!context) errno = EFAULT;
	else context->separators = separators;
}

static inline void TTokenizerStrip(TTokenizer *context, unsigned char **ptr, unsigned char *next)
{
	if (context->leadStrip) while (**ptr && strchr(context->leadStrip, **ptr)) (*ptr)++;
	if (context->trailStrip) do *next-- = 0; while (next > *ptr && *next && strchr(context->trailStrip, *next));
}

const unsigned char *TTokenizerPrepareToken(TTokenizer *context, char *separator)
{
	unsigned char *ptr, *next;
	size_t acc;	// only set, and only used, once a part has overflowed

	ptr = context->buffer + context->offset;

	if (context->flags & TTOKENIZER_SKIP_EMPTY) {
		while (*ptr && strchr(context->separators, *ptr)) {
			ptr++;
			context->offset++;
		}
	}

	next = ptr;

	while (1) {
		unsigned char *found = (unsigned char *) strpbrk((char *) next, context->control);
		if (!found) {
			next = context->buffer + context->used;
			if (TStreamEOF(context->content)) {
				context->flags |= TTOKENIZER_EMPTY;
				context->offset = context->used + 1;

				if (context->flags & TTOKENIZER_FREE_TOKEN) goto overflow_return;
				if (*ptr) {
					TTokenizerStrip(context, &ptr, next);
					return ptr;
				}
				return 0;
			}

			if (!context->offset) {
				context->offset = context->used + 1;

				if (context->flags & TTOKENIZER_OVERFLOW) {
					if (context->flags & TTOKENIZER_FREE_TOKEN) {
						size_t position = acc;
						acc = next - ptr;
						context->token = TRAlloc((TPtr) context->token, position + acc);
						memcpy((TPtr) (context->token + position), ptr, acc);
					} else {
						if (context->leadStrip) while (*ptr && strchr(context->leadStrip, *ptr)) ptr++;
						acc = next - ptr;
						context->token = TRAlloc(0, acc);
						memcpy((TPtr) context->token, ptr, acc);
						context->flags |= TTOKENIZER_FREE_TOKEN;
					}
				} else {
					TTokenizerStrip(context, &ptr, next);
					return ptr;
				}
			}

			{
				size_t remainingSize = 0;

				if (context->offset < context->used) {
					remainingSize = context->used - context->offset;
					memcpy(context->buffer, ptr, remainingSize);
				}

				TTokenizerBufferize(context, remainingSize);

				ptr = context->buffer;
				next = ptr + remainingSize;
				context->offset = 0;
			}
		} else if (*found == context->escapeChar) {
			size_t shiftSize = context->buffer + context->used - found;

			next = found + 1;
			memcpy(found, next, shiftSize);
			context->buffer[context->used - 1] = 0;
			context->used--;
		} else {
			next = found;
			*separator = *next;
			*next = 0;
			context->offset += next - ptr + 1;

			if (context->flags & TTOKENIZER_FREE_TOKEN) goto overflow_return;
			TTokenizerStrip(context, &ptr, next);
			return ptr;
		}
	}

overflow_return:
	if (*ptr) {
		size_t position;

		if (context->trailStrip) {
			*next = 0;
			while (next - 1 > ptr && next[-1] && strchr(context->trailStrip, next[-1])) *--next = 0;
		}

		position = acc;
		acc += next - ptr + 1;
		context->token = TRAlloc((TPtr) context->token, acc);
		memcpy((TPtr) (context->token + position), ptr, next - ptr + 1);
	}
	return context->token;
}

const unsigned char *TTokenizerNext(TTokenizer *context, char *separator)
{
	char dummy;

	if (!context) {
		errno = EFAULT;
		return 0;
	}

	if (!separator) separator = &dummy;
	*separator = 0;

	if (context->flags & TTOKENIZER_FREE_TOKEN) {
		TFree((TPtr) context->token);
		context->flags &= ~TTOKENIZER_FREE_TOKEN;
	}

	if (context->flags & TTOKENIZER_EMPTY) {
		if (TStreamEOF(context->content)) return 0;
		TTokenizerBufferize(context, 0);
		context->offset = 0;
	}

	if (!TTokenizerSetupBuffer(context)) return 0;

	if (!context->control) {
		if (context->separators) {
			if (context->escapeChar) context->control = TStringAppendCharacter(context->separators, context->escapeChar);
			else context->control = TStringCopy(context->separators);
		} else
			context->control = TStringCopy("");
	}

	context->token = TTokenizerPrepareToken(context, separator);
	return context->token;
}

const unsigned char *TTokenizerJump(TTokenizer *context, char separator)
{
	char control[3] = {0};
	char *tmp;

	if (!context) {
		errno = EFAULT;
		return 0;
	}

	if (context->flags & TTOKENIZER_FREE_TOKEN) {
		TFree((TPtr) context->token);
		context->flags &= ~TTOKENIZER_FREE_TOKEN;
	}

	if (context->flags & TTOKENIZER_EMPTY) {
		if (TStreamEOF(context->content)) return 0;
		TTokenizerBufferize(context, 0);
		context->offset = 0;
	}

	if (!TTokenizerSetupBuffer(context)) return 0;

	control[0] = separator;
	control[1] = context->escapeChar;

	tmp = context->control;
	context->control = control;
	context->token = TTokenizerPrepareToken(context, &separator);
	context->control = tmp;
	return context->token;
}

TBuffer TTokenizerGetBuffer(TTokenizer *context)
{
	TBuffer result = {0, 0};

	if (!context) {
		errno = EFAULT;
		return result;
	}

	result.data = context->buffer + context->offset;
	result.size = context->used - context->offset;
	return result;
}
