#ifndef __TTOKENIZER__
#define __TTOKENIZER__

#include "../tdefine.h"
#include "../io/tstream.h"

// Cuts a stream into parts at any of the separators.
typedef struct TTokenizer TTokenizer;

#ifdef __cplusplus
extern "C" {
#endif

TTokenizer *TTokenizerNew(TStream *input, int8 freeInput);
void TTokenizerFree(TTokenizer *context);

void TTokenizerSkipEmpty(TTokenizer *context, int8 skip);
void TTokenizerSetSeparators(TTokenizer *context, const char *separators);

// The next part, or 0 at the end. The tokenizer owns it until the next call.
const unsigned char *TTokenizerPrepareToken(TTokenizer *context, char *separator);
const unsigned char *TTokenizerNext(TTokenizer *context, char *separator);
const unsigned char *TTokenizerJump(TTokenizer *context, char separator);

// What was read from the stream and not used yet.
TBuffer TTokenizerGetBuffer(TTokenizer *context);

#ifdef __cplusplus
}
#endif

#endif
