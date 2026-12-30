#ifndef __TENCODING__
#define __TENCODING__

#include "tdefine.h"

enum T_ENCODING_ERROR {
	T_ENCODING_ERROR_TRUNCATED = 200,
	T_ENCODING_ERROR_INVALID
};

#ifdef __cplusplus
extern "C" {
#endif

// Reads one character and moves on to the next one.
uint32 TEncodingUTF8GetChrInternal(const unsigned char **data, size_t *size);

size_t TEncodingUTF8Strlen(const unsigned char *data, size_t size);

unsigned char *TEncodingUTF8LowerCase(const unsigned char *data, size_t size, size_t *sizeOut);

int TEncodingUTF8Increment(const unsigned char **data, size_t *size, TLInt numCharacters);

#ifdef __cplusplus
}
#endif

#endif
