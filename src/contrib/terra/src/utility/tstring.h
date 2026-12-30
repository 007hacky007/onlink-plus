#ifndef __TSTRING__
#define __TSTRING__

#include "../tdefine.h"

// Texts are UTF-8. New ones belong to the caller, who frees them with TFree.

#ifdef __cplusplus
extern "C" {
#endif

char *TStringLwr(const char *s);

char *TStringCopy(const char *text);
char *TStringNCopy(const char *text, int num);
char *TStringSCopy(const char *text, size_t size);

size_t TStringLen(const char *string);

size_t TStringNumOccurences(const char *target, const char *match);

uint8 TStringReplaceInplace(char *source, const char *match, const char *replacement, size_t limit);

char **TStringSplit(const char *string, const char *substr, size_t limit);

char *TStringAppendCharacter(const char *string, char character);

// Both end with a null pointer.
char *TStringConcat(const char *str, ...);
char *TStringConcatSeparator(const char *separator, const char *str, ...);

#ifdef __cplusplus
}
#endif

#endif
