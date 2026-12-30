#include "tstream.h"

#include "../talloc.h"
#include "../utility/tfilesys.h"
#include "../utility/tinteger.h"

#include <errno.h>
#include <string.h>

#define TSTREAM_NOT_SUPPORTED 0x96
#define TMin(a, b) ((a) <= (b) ? (a) : (b))

/*---------------------- Operations of an incomplete stream ----------------------*/

static size_t TStreamNullSize(TStreamContent *content) { errno = TSTREAM_NOT_SUPPORTED; return 0; }

static int TStreamNullSeek(TStreamContent *content, TLInt offset, int8 origin) { errno = TSTREAM_NOT_SUPPORTED; return 0; }

static TLInt TStreamNullTell(TStreamContent *content) { errno = TSTREAM_NOT_SUPPORTED; return 0; }

static unsigned char TStreamNullEOF(TStreamContent *content) { errno = TSTREAM_NOT_SUPPORTED; return 0; }

static size_t TStreamNullRead(TStreamContent *content, TPtr buffer, size_t size) { errno = TSTREAM_NOT_SUPPORTED; return 0; }

static size_t TStreamNullWrite(TStreamContent *content, TCPtr buffer, size_t size) { errno = TSTREAM_NOT_SUPPORTED; return 0; }

static int TStreamNullClose(TStreamContent *content) { return 0; }

struct _TStream {
	TStreamOps *operations;
	TStreamContent content;
	TFreeFunc clean;
};

/*---------------------- Files ----------------------*/

struct TStreamFile {
	struct {
		uint8 autoclose : 1;
		uint8 readOnly : 1;
		uint8 binary : 1;
	} flags;
	FILE *f;
	size_t offset;
	size_t size;
};

static size_t TStreamFileSize(TStreamContent *content)
{
	struct TStreamFile *streamFile = (struct TStreamFile *) content;

	if (!streamFile->size) return 0;
	return streamFile->size - streamFile->offset;
}

static int TStreamFileSeek(TStreamContent *content, TLInt offset, int8 origin)
{
	struct TStreamFile *streamFile = (struct TStreamFile *) content;

	size_t position;

	if (origin == SEEK_CUR)
		position = streamFile->offset + offset;
	else if (origin == SEEK_END) {
		if ((size_t) offset > streamFile->size) {
			position = 0;
			offset = streamFile->size;
		} else
			position = streamFile->size - offset;
	} else
		position = offset;

	streamFile->offset = TMin(position, streamFile->size);
	return fseeko(streamFile->f, offset, origin);
}

static TLInt TStreamFileTell(TStreamContent *content)
{
	struct TStreamFile *streamFile = (struct TStreamFile *) content;

	return ftello(streamFile->f);
}

static unsigned char TStreamFileEOF(TStreamContent *content)
{
	int read;
	unsigned char buffer;
	struct TStreamFile *streamFile = (struct TStreamFile *) content;

	read = fread(&buffer, 1, 1, streamFile->f);
	if (read) fseeko(streamFile->f, -1, SEEK_CUR);

	return read == 0;
}

static size_t TStreamFileRead(TStreamContent *content, TPtr buffer, size_t size)
{
	int read;
	struct TStreamFile *streamFile = (struct TStreamFile *) content;

	read = fread(buffer, 1, size, streamFile->f);
	streamFile->offset += read;
	return read;
}

static size_t TStreamFileWrite(TStreamContent *content, TCPtr buffer, size_t size)
{
	int written;
	struct TStreamFile *streamFile = (struct TStreamFile *) content;

	if (streamFile->flags.readOnly) {
		errno = TSTREAM_NOT_SUPPORTED;
		return 0;
	}

	written = fwrite(buffer, 1, size, streamFile->f);
	if (!written) return 0;

	streamFile->offset += written;
	if (streamFile->offset > streamFile->size) streamFile->size = streamFile->offset;
	return written;
}

static int TStreamFileClose(TStreamContent *content)
{
	struct TStreamFile *streamFile = (struct TStreamFile *) content;

	if (streamFile->flags.autoclose) return fclose(streamFile->f);
	return 0;
}

static TStreamOps TStreamFileOps = {
	TStreamFileSize,
	TStreamFileSeek,
	TStreamFileTell,
	TStreamFileEOF,
	TStreamFileRead,
	TStreamFileWrite,
	TStreamFileClose
};

/*---------------------- Memory ----------------------*/

struct TStreamBuffer {
	struct {
		uint8 autofree : 1;
		uint8 readOnly : 1;
	} flags;
	unsigned char *buffer;
	unsigned char **bufPtr;	// the owner's pointer, which follows the buffer
	size_t size;
	size_t offset;
};

static size_t TStreamBufferSize(TStreamContent *content)
{
	struct TStreamBuffer *streamBuffer = (struct TStreamBuffer *) content;

	return streamBuffer->size - streamBuffer->offset;
}

static int TStreamBufferSeek(TStreamContent *content, TLInt offset, int8 origin)
{
	struct TStreamBuffer *streamBuffer = (struct TStreamBuffer *) content;

	size_t position;

	if (origin == SEEK_CUR)
		position = streamBuffer->offset + offset;
	else if (origin == SEEK_END)
		position = (size_t) offset > streamBuffer->size ? 0 : streamBuffer->size - offset;
	else
		position = offset;

	streamBuffer->offset = TMin(position, streamBuffer->size);
	return 0;
}

static TLInt TStreamBufferTell(TStreamContent *content)
{
	struct TStreamBuffer *streamBuffer = (struct TStreamBuffer *) content;

	return streamBuffer->offset;
}

static unsigned char TStreamBufferEOF(TStreamContent *content)
{
	struct TStreamBuffer *streamBuffer = (struct TStreamBuffer *) content;

	return streamBuffer->offset >= streamBuffer->size;
}

static size_t TStreamBufferRead(TStreamContent *content, TPtr buffer, size_t size)
{
	size_t cpysize;
	struct TStreamBuffer *streamBuffer = (struct TStreamBuffer *) content;

	if (streamBuffer->offset >= streamBuffer->size) return 0;

	cpysize = streamBuffer->size - streamBuffer->offset > size ? size : streamBuffer->size - streamBuffer->offset;
	memcpy(buffer, streamBuffer->buffer + streamBuffer->offset, cpysize);
	streamBuffer->offset += cpysize;
	return cpysize;
}

static size_t TStreamBufferWrite(TStreamContent *content, TCPtr buffer, size_t size)
{
	struct TStreamBuffer *streamBuffer = (struct TStreamBuffer *) content;

	if (streamBuffer->flags.readOnly) {
		errno = TSTREAM_NOT_SUPPORTED;
		return 0;
	}

	if (streamBuffer->offset + size > streamBuffer->size) {
		unsigned char *newBuffer;
		size_t newSize = TIntegerUpperPowerOfTwo(streamBuffer->offset + size);

		newBuffer = TRAlloc(streamBuffer->buffer, newSize);
		if (newBuffer) {
			streamBuffer->buffer = newBuffer;
			if (streamBuffer->bufPtr) *streamBuffer->bufPtr = newBuffer;
			streamBuffer->size = newSize;
		} else
			size = streamBuffer->size - streamBuffer->offset;
	}

	memcpy(streamBuffer->buffer + streamBuffer->offset, buffer, size);
	streamBuffer->offset += size;
	return size;
}

static int TStreamBufferClose(TStreamContent *content)
{
	struct TStreamBuffer *streamBuffer = (struct TStreamBuffer *) content;

	if (streamBuffer->flags.autofree) {
		TFree(streamBuffer->buffer);
		if (streamBuffer->bufPtr) *streamBuffer->bufPtr = 0;
	}

	return 0;
}

static TStreamOps TStreamBufferOps = {
	TStreamBufferSize,
	TStreamBufferSeek,
	TStreamBufferTell,
	TStreamBufferEOF,
	TStreamBufferRead,
	TStreamBufferWrite,
	TStreamBufferClose
};

/*---------------------- Making streams ----------------------*/

TStream *TStreamFromFile(const char *filename, const char *mode)
{
	FILE *f;
	TStream *stream;

	if (!filename || !mode) return 0;

	f = TFileSysOpen(filename, mode);
	if (!f) return 0;

	stream = TStreamFromFilePointer(f, 1);
	if (!stream) fclose(f);
	return stream;
}

TStream *TStreamFromFilePointer(FILE *f, unsigned char autoclose)
{
	struct TStreamFile *file;
	TStream *trw;

	if (!f) return 0;

	trw = TAlloc(sizeof(TStream));
	if (!trw) return 0;

	file = TAlloc(sizeof(struct TStreamFile));
	if (!file) {
		TFree(trw);
		return 0;
	}

	file->f = f;
	file->flags.autoclose = autoclose;
	file->flags.readOnly = TFileSysIsReadOnly(f);
	file->offset = 0;
	file->size = TFileSysGetFileSizeFP(f);

	trw->content = file;
	trw->operations = &TStreamFileOps;
	trw->clean = TFree;
	return trw;
}

TStream *TStreamFromMem(unsigned char **buffer, size_t size, unsigned char autofree)
{
	TStream *trw;
	struct TStreamBuffer *buf;

	if (!buffer) return 0;

	trw = TAlloc(sizeof(TStream));
	if (!trw) return 0;

	buf = TAlloc(sizeof(struct TStreamBuffer));
	if (!buf) {
		TFree(trw);
		return 0;
	}

	memset(buf, 0, sizeof(struct TStreamBuffer));
	buf->buffer = *buffer;
	buf->bufPtr = buffer;
	buf->size = size;
	buf->flags.autofree = autofree;

	trw->content = buf;
	trw->operations = &TStreamBufferOps;
	trw->clean = TFree;
	return trw;
}

TStream *TStreamFromContent(TStreamContent content, TStreamOps *ops, TFreeFunc clean)
{
	TStream *trw;

	if (!content) return 0;

	trw = TAlloc(sizeof(TStream));
	if (!trw) return 0;

	trw->content = content;
	trw->clean = clean;
	TStreamSetOps(trw, ops);
	return trw;
}

void TStreamFree(TStream *context)
{
	if (context) {
		context->operations->close(context->content);
		if (context->clean) context->clean(context->content);
		TFree(context);
	}
}

void TStreamSetOps(TStream *context, TStreamOps *ops)
{
	if (context) {
		context->operations = ops;
		if (!context->operations->size) context->operations->size = TStreamNullSize;
		if (!context->operations->seek) context->operations->seek = TStreamNullSeek;
		if (!context->operations->tell) context->operations->tell = TStreamNullTell;
		if (!context->operations->eof) context->operations->eof = TStreamNullEOF;
		if (!context->operations->read) context->operations->read = TStreamNullRead;
		if (!context->operations->write) context->operations->write = TStreamNullWrite;
		if (!context->operations->close) context->operations->close = TStreamNullClose;
	}
}

/*---------------------- Using streams ----------------------*/

size_t TStreamSize(TStream *context)
{
	if (!context) {
		errno = EFAULT;
		return 0;
	}
	return context->operations->size(context->content);
}

int TStreamEOF(TStream *context)
{
	if (!context) {
		errno = EFAULT;
		return 0;
	}
	return context->operations->eof(context->content);
}

size_t TStreamReadBlock(TStream *context, unsigned char *buffer, size_t count)
{
	if (context && buffer && count)
		return context->operations->read(context->content, buffer, count);

	errno = EFAULT;
	return 0;
}

int TStreamWriteBlock(TStream *context, const unsigned char *buffer, size_t size)
{
	if (context && buffer && size)
		return context->operations->write(context->content, buffer, size);

	errno = EFAULT;
	return 0;
}
