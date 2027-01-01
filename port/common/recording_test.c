/* Plays a tone through recording.c and compares it with the same tone at the rate of the mixer. Arguments: rate, channels */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include <vorbis/vorbisfile.h>

int recording_open ( void *source, OggVorbis_File *file, char const *first, long size, ov_callbacks calls );
vorbis_info *recording_info ( OggVorbis_File *file, int link );
long recording_read ( OggVorbis_File *file, char *buffer, int length, int bigendian, int word, int sign, int *link );

static vorbis_info real;
static long told, all;

int Mix_QuerySpec ( int *rate, unsigned short *format, int *channels ) { *rate = 22050; *format = 0; *channels = 2; return 1; }
int ov_open_callbacks ( void *a, OggVorbis_File *b, char const *c, long d, ov_callbacks e ) { (void) a; (void) b; (void) c; (void) d; (void) e; return 0; }
vorbis_info *ov_info ( OggVorbis_File *file, int link ) { (void) file; (void) link; return &real; }

static double tone ( double second ) { return 20000 * sin ( second * 440 * 6.283185307179586 ); }

long ov_read ( OggVorbis_File *file, char *buffer, int length, int a, int b, int c, int *link )
{
	short *out = (short *) buffer;
	int frames = length / 2 / real.channels, i, j;
	(void) file; (void) a; (void) b; (void) c; (void) link;
	if ( frames > 333 ) frames = 333;								/* pieces of an odd size */
	if ( frames > all - told ) frames = (int) ( all - told );
	for ( i = 0; i < frames; ++i, ++told ) for ( j = 0; j < real.channels; ++j ) *out++ = (short) tone ( (double) told / real.rate );
	return frames * 2L * real.channels;
}

int main ( int number, char **words )
{
	ov_callbacks none = { 0, 0, 0, 0 };
	short piece [2048];
	long got, frames = 0;
	double worst = 0;
	int link, i;
	if ( number < 3 ) return 2;
	real.rate = atoi ( words [1] );
	real.channels = atoi ( words [2] );
	all = real.rate > 0 && real.rate < 1000000 ? 3 * real.rate : 300000;
	recording_open ( NULL, NULL, NULL, 0, none );
	if ( recording_info ( NULL, -1 )->rate != 22050 || recording_info ( NULL, -1 )->channels != 2 ) return 3;
	while ( ( got = recording_read ( NULL, (char *) piece, sizeof ( piece ), 0, 2, 1, &link ) ) > 0 )
		for ( i = 0; i < got / 4; ++i, ++frames )
			if ( frames > 100 && frames < 3 * 22050 - 100 ) {			/* not where it begins and ends */
				double const left = fabs ( piece [2 * i] - tone ( frames / 22050.0 ) ), right = fabs ( piece [2 * i + 1] - tone ( frames / 22050.0 ) );
				if ( left > worst ) worst = left;
				if ( right > worst ) worst = right;
			}
	if ( got < 0 ) return 4;									/* SDL_mixer would ask for ever */
	printf ( "%ld frames, %.0f off\n", frames, worst );
	return 0;
}
