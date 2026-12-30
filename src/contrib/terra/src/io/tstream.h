#ifndef __TSTREAM__
#define __TSTREAM__

#include "../tdefine.h"

// One interface for files, memory and network connections.
typedef struct _TStream TStream;
typedef TPtr TStreamContent;

typedef struct _TStreamOps {
	size_t (*size)(TStreamContent *);
	int (*seek)(TStreamContent *, TLInt, int8);
	TLInt (*tell)(TStreamContent *);
	unsigned char (*eof)(TStreamContent *);

	size_t (*read)(TStreamContent *, TPtr, size_t);
	size_t (*write)(TStreamContent *, TCPtr, size_t);

	int (*close)(TStreamContent *);
} TStreamOps;

#ifdef __cplusplus
extern "C" {
#endif

TStream *TStreamFromFile(const char *filename, const char *mode);
TStream *TStreamFromFilePointer(FILE *f, unsigned char autoclose);
TStream *TStreamFromMem(unsigned char **buffer, size_t size, unsigned char autofree);
TStream *TStreamFromContent(TStreamContent content, TStreamOps *ops, TFreeFunc clean);
void TStreamFree(TStream *context);

void TStreamSetOps(TStream *context, TStreamOps *ops);

size_t TStreamSize(TStream *context);
int TStreamEOF(TStream *context);

size_t TStreamReadBlock(TStream *context, unsigned char *buffer, size_t count);
int TStreamWriteBlock(TStream *context, const unsigned char *buffer, size_t size);

#ifdef __cplusplus
}
#endif

#endif
