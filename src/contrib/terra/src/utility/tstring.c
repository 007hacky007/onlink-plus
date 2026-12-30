#include "tstring.h"

#include "../talloc.h"
#include "../tencoding.h"

#include <errno.h>
#include <stdarg.h>
#include <string.h>

char *TStringLwr(const char *s)
{
	size_t size = strlen(s) + 1;
	return (char *) TEncodingUTF8LowerCase((const unsigned char *) s, size, &size);
}

char *TStringCopy(const char *text)
{
	char *cpy = 0;

	if (text) {
		size_t size = strlen(text) + 1;
		cpy = TAlloc(size);
		memcpy(cpy, text, size);
	}

	return cpy;
}

char *TStringNCopy(const char *text, int num)
{
	char *cpy;
	const char *ptr;
	size_t size;

	if (!num || !text) return 0;

	size = strlen(text) + 1;
	ptr = text;
	TEncodingUTF8Increment((const unsigned char **) &ptr, &size, num);
	if (!*ptr) return TStringCopy(text);

	size = ptr - text + 1;
	cpy = TAlloc(size);
	memcpy(cpy, text, size - 1);
	cpy[size - 1] = 0;
	return cpy;
}

char *TStringSCopy(const char *text, size_t size)
{
	char *cpy = 0;

	if (text) {
		cpy = TAlloc(size);
		memcpy(cpy, text, size - 1);
		cpy[size - 1] = 0;
	}

	return cpy;
}

size_t TStringLen(const char *string)
{
	size_t size = strlen(string) + 1;
	return TEncodingUTF8Strlen((const unsigned char *) string, size);
}

size_t TStringNumOccurences(const char *target, const char *match)
{
	const char *curptr = target;
	size_t matchlen = strlen(match);
	size_t counter = 0;

	do {
		curptr = strstr(curptr, match);
		if (curptr) {
			counter++;
			curptr += matchlen;
		}
	} while (curptr);

	return counter;
}

static inline void TStringReplaceOp(char *source, const char *match, const char *replacement, size_t matchlen, size_t limit)
{
	char *curptr = source;
	size_t i = 0;

	if (limit) {
		do {
			curptr = strstr(curptr, match);
			if (curptr) {
				memcpy(curptr, replacement, matchlen);
				curptr += matchlen;
				i++;
			}
		} while (curptr && i < limit);
	} else {
		do {
			curptr = strstr(curptr, match);
			if (curptr) {
				memcpy(curptr, replacement, matchlen);
				curptr += matchlen;
			}
		} while (curptr);
	}
}

// Only for a replacement of the same length. Gives 0 when it worked.
uint8 TStringReplaceInplace(char *source, const char *match, const char *replacement, size_t limit)
{
	size_t repllen;

	if (!source || !match || !replacement) return 1;

	repllen = strlen(replacement);
	if (strlen(match) != repllen) return 2;

	TStringReplaceOp(source, match, replacement, repllen, limit);
	return 0;
}

char **TStringSplit(const char *string, const char *substr, size_t limit)
{
	char **sto;
	char *str, *ptr;
	size_t size, len, i;

	if (!string || !substr || !*substr) return 0;

	str = TStringCopy(string);
	len = strlen(substr);
	size = 2;
	i = 0;

	ptr = str;
	while ((ptr = strstr(ptr, substr)) && (!limit || i++ < limit)) {
		*ptr = 0;
		ptr += len;
		size++;
	}

	sto = TAllocZero(size * sizeof(char *));
	if (sto) {
		size_t i;
		sto[0] = str;
		for (i = 1; i < size - 1; i++)
			sto[i] = sto[i - 1] + strlen(sto[i - 1]) + len;
	} else
		TFree(str);

	return sto;
}

char *TStringAppendCharacter(const char *string, char character)
{
	size_t size;
	char *result;

	if (!string) {
		errno = EFAULT;
		return 0;
	}

	size = strlen(string);
	result = TAlloc(size + 2);
	memcpy(result, string, size);
	result[size] = character;
	result[size + 1] = 0;
	return result;
}

char *TStringConcat(const char *str, ...)
{
	const char *component;
	va_list components;
	size_t bufferlen;
	char *buffer;

	if (!str) return 0;

	buffer = TStringCopy(str);
	bufferlen = strlen(buffer);

	va_start(components, str);
	while ((component = va_arg(components, const char *))) {
		size_t llen = strlen(component);
		buffer = TRAlloc(buffer, bufferlen + llen + 1);
		memcpy(buffer + bufferlen, component, llen + 1);
		bufferlen += llen;
	}
	va_end(components);

	return buffer;
}

char *TStringConcatSeparator(const char *separator, const char *str, ...)
{
	unsigned int bufferlen, seplen;
	const char *component;
	va_list components;
	char *buffer;

	seplen = strlen(separator);
	buffer = TStringCopy(str);
	bufferlen = strlen(buffer);

	va_start(components, str);
	while ((component = va_arg(components, const char *))) {
		size_t llen = strlen(component) + seplen;
		buffer = TRAlloc(buffer, bufferlen + llen + 1);
		snprintf(buffer + bufferlen, llen + 1, "%s%s", separator, component);
		bufferlen += llen;
	}
	va_end(components);

	return buffer;
}
