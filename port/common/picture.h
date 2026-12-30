/* Uplink's pictures are TIFF, the game wants PNG. This turns one into the other in memory. */

#ifndef included_picture_h
#define included_picture_h

#include "zip.h"

struct Picture
{
	uint32_t width, height;
	int channels;       // 1 grey, 3 red green blue, 4 with alpha
	zip::Bytes pixels;  // from the top left, without gaps
};

bool read_tiff ( zip::Bytes const &data, Picture &picture );  // false for kinds that Uplink does not use
void recolour ( Picture &picture, int channels );             // to that many
zip::Bytes write_png ( Picture const &picture );              // not compressed, as it stays in memory

#endif
