#include "tencoding.h"

#include "talloc.h"
#include "io/tstream.h"

#include <ctype.h>
#include <errno.h>
#include <string.h>

static inline int TEncodingGetUTF8CodeLength(unsigned char byte)
{
	if (!(byte & 0x80)) return 1;
	if ((byte & 0xE0) == 0xC0) return 2;
	if ((byte & 0xF0) == 0xE0) return 3;
	if ((byte & 0xF8) == 0xF0) return 4;

	return 0;
}

static inline int TEncodingGetUTF8CodeLengthCharacter(uint32 ch)
{
	if (ch < 0x80) return 1;
	if (ch < 0x800) return 2;
	if (ch < 0x10000) return 3;
	if (ch < 0x110000) return 4;

	errno = T_ENCODING_ERROR_INVALID;
	return 0;
}

static inline uint32 TEncodingGetUTF8Firstbyte(unsigned char byte, int codeLength)
{
	switch (codeLength) {
	case 1: return byte;
	case 2: return byte & 0x1F;
	case 3: return byte & 0x0F;
	case 4: return byte & 0x07;
	}
	return 0;
}

uint32 TEncodingUTF8GetChrInternal(const unsigned char **data, size_t *size)
{
	unsigned char byte;
	uint8 codeLength, i;
	uint32 ch;
	const unsigned char *ptr = *data;

	byte = *ptr;
	codeLength = TEncodingGetUTF8CodeLength(byte);
	if (!codeLength) {
		errno = T_ENCODING_ERROR_INVALID;
		return 0;
	}

	ch = TEncodingGetUTF8Firstbyte(byte, codeLength);

	if (*size < codeLength) {
		errno = T_ENCODING_ERROR_TRUNCATED;
		return 0;
	}

	ptr++;
	for (i = 1; i < codeLength; i++, ptr++)
		ch = (ch << 6) | (*ptr & 0x3F);

	*data += codeLength;
	*size -= codeLength;
	return ch;
}

static inline void TEncodingCodePointToBufferUTF8(unsigned char *buffer, uint8 size, int32 codePoint)
{
	switch (size) {
	case 1:
		buffer[0] = codePoint;
		break;
	case 2:
		buffer[0] = 0xC0 | (codePoint >> 6);
		buffer[1] = 0x80 | (codePoint & 0x3F);
		break;
	case 3:
		buffer[0] = 0xE0 | (codePoint >> 12);
		buffer[1] = 0x80 | ((codePoint >> 6) & 0x3F);
		buffer[2] = 0x80 | (codePoint & 0x3F);
		break;
	case 4:
		buffer[0] = 0xF0 | (codePoint >> 18);
		buffer[1] = 0x80 | ((codePoint >> 12) & 0x3F);
		buffer[2] = 0x80 | ((codePoint >> 6) & 0x3F);
		buffer[3] = 0x80 | (codePoint & 0x3F);
		break;
	}
}

size_t TEncodingUTF8Strlen(const unsigned char *data, size_t size)
{
	unsigned char byte;
	uint8 codeLength;
	size_t count = 0;

	if (!data || !size) return 0;

	while (size) {
		byte = *data;
		codeLength = TEncodingGetUTF8CodeLength(byte);
		if (!codeLength) {
			errno = T_ENCODING_ERROR_INVALID;
			return 0;
		}

		if (size < codeLength) {
			errno = T_ENCODING_ERROR_TRUNCATED;
			return 0;
		}

		size -= codeLength;
		data += codeLength;
		count++;
	}

	return count;
}

unsigned char *TEncodingUTF8LowerCase(const unsigned char *data, size_t size, size_t *sizeOut)
{
	unsigned char *lcdata;
	TStream *buffer;
	uint32 ch;
	uint8 codeLength;

	if (!data || !size || !sizeOut) {
		errno = EFAULT;
		return 0;
	}

	lcdata = TAlloc(size);
	if (!lcdata) return 0;

	buffer = TStreamFromMem(&lcdata, size, 0);
	if (!buffer) {
		TFree(lcdata);
		return 0;
	}

	while (size) {
		unsigned char encoding[4];

		ch = TEncodingUTF8GetChrInternal(&data, &size);
		ch = tolower(ch);
		codeLength = TEncodingGetUTF8CodeLengthCharacter(ch);
		if (!codeLength) goto error;

		TEncodingCodePointToBufferUTF8(encoding, codeLength, ch);
		if (!TStreamWriteBlock(buffer, encoding, codeLength)) goto error;

		*sizeOut += codeLength;
	}

	TStreamFree(buffer);
	return TRAlloc(lcdata, *sizeOut);

error:
	TStreamFree(buffer);
	TFree(lcdata);
	return 0;
}

int TEncodingUTF8Increment(const unsigned char **data, size_t *size, TLInt numCharacters)
{
	unsigned char byte;
	uint8 codeLength;

	if (!data || !size) {
		errno = EFAULT;
		return 0;
	}

	if (!numCharacters) return 0;
	if (numCharacters < 0) {
		while (numCharacters++) {
			do {
				(*data)--;
				(*size)++;
			} while ((**data & 0xC0) == 0x80);
		}
	} else {
		while (numCharacters-- && *size) {
			byte = **data;
			codeLength = TEncodingGetUTF8CodeLength(byte);
			if (!codeLength) return 1;

			if (*size < codeLength) return 1;

			*data += codeLength;
			*size -= codeLength;
		}
	}

	return 0;
}
