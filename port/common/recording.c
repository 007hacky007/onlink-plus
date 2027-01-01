/* SDL_mixer converts a recording piece by piece, and at the seams it crackles. These take the
   place of the functions of libvorbisfile with the same names: what SDL_mixer gets is already in
   stereo and at the rate of the mixer, converted in one go. Only one song plays at a time. */
/* The names are changed for the whole of SDL_mixer, here they are the real ones */
#undef ov_open_callbacks
#undef ov_info
#undef ov_read

#include <math.h>
#include <string.h>

#include <vorbis/vorbisfile.h>

int Mix_QuerySpec ( int *rate, unsigned short *format, int *channels ); /* of SDL_mixer */

#define PHASES 256
#define LONGEST 512 /* frames around one that count, enough for 192000 to 11025 Hz */
#define KEPT 16384
#define FASTEST 192000

int recording_open ( void *source, OggVorbis_File *file, char const *first, long size, ov_callbacks calls );
vorbis_info *recording_info ( OggVorbis_File *file, int link );
long recording_read ( OggVorbis_File *file, char *buffer, int length, int bigendian, int word, int sign, int *link );

static vorbis_info info;
static float left [KEPT], right [KEPT], table [PHASES + 1] [LONGEST];
static int count, half, ending, from; /* frames there, the reach to each side, the recording is over, the rate */
static double place;

static int mixer_rate ( void )
{
	int rate = 0, channels;
	unsigned short format = 0;
	Mix_QuerySpec ( &rate, &format, &channels );
	return rate ? rate : 22050;
}

static void prepare ( int rate )
{
	double const wide = rate > mixer_rate () ? (double) rate / mixer_rate () : 1.0, pi = 3.14159265358979323846;
	int p, i;
	half = (int) ceil ( 16 * wide );
	if ( half > LONGEST / 2 ) half = LONGEST / 2;
	for ( p = 0; p <= PHASES; ++p ) {
		double sum = 0;
		for ( i = 0; i < 2 * half; ++i ) {
			double const away = i - half + 1 - (double) p / PHASES, x = away * 0.94 / wide, w = away / half;
			double const value = fabs ( w ) >= 1 ? 0 : ( fabs ( x ) < 1e-9 ? 1 : sin ( pi * x ) / ( pi * x ) ) * ( 0.5 + 0.5 * cos ( pi * w ) );
			table [p] [i] = (float) value;
			sum += value;
		}
		for ( i = 0; i < 2 * half; ++i ) table [p] [i] = (float) ( table [p] [i] / sum );
	}
	from = rate;
}

static void start ( void )
{
	memset ( left, 0, sizeof ( left ) );
	memset ( right, 0, sizeof ( right ) );
	from = ending = 0;
}

int recording_open ( void *source, OggVorbis_File *file, char const *first, long size, ov_callbacks calls )
{
	start ();
	return ov_open_callbacks ( source, file, first, size, calls );
}

vorbis_info *recording_info ( OggVorbis_File *file, int link )
{
	vorbis_info const *real = ov_info ( file, link );
	if ( !real ) return NULL;
	info = *real;
	info.channels = 2;
	info.rate = mixer_rate ();
	return &info;
}

/* What a damaged file says can be anything. The song is over then: SDL_mixer asks again for ever after an error */

static int possible ( vorbis_info const *real )
{
	return real && real->rate > 0 && real->rate <= FASTEST && real->channels > 0;
}

static short whole ( float value )
{
	return (short) ( value > 32767 ? 32767 : value < -32768 ? -32768 : lrintf ( value ) );
}

long recording_read ( OggVorbis_File *file, char *buffer, int length, int bigendian, int word, int sign, int *link )
{
	short *out = (short *) buffer;
	int const room = length / 4;
	int made = 0, i;
	vorbis_info const *real = ov_info ( file, -1 );
	if ( !possible ( real ) ) return 0;
	if ( real->channels == 2 && real->rate == mixer_rate () ) return ov_read ( file, buffer, length, bigendian, word, sign, link );

	*link = 0;
	while ( made < room ) {

		if ( from && place + half + 1 < count ) {
			int const at = (int) place, phase = (int) ( ( place - at ) * PHASES + 0.5 );
			float const *weight = table [phase], *l = left + at - half + 1, *r = right + at - half + 1;
			float a = 0, b = 0;
			for ( i = 0; i < 2 * half; ++i ) {
				a += l [i] * weight [i];
				b += r [i] * weight [i];
			}
			out [2 * made] = whole ( a );
			out [2 * made + 1] = whole ( b );
			++made;
			place += (double) from / mixer_rate ();
			continue;
		}
		if ( ending ) break;

		/* More of it, behind what is still needed */
		if ( from && count > KEPT / 2 ) {
			int gone = (int) place - half;
			if ( gone < 0 ) gone = 0;
			if ( gone > count ) gone = count;
			memmove ( left, left + gone, ( count - gone ) * sizeof ( float ) );
			memmove ( right, right + gone, ( count - gone ) * sizeof ( float ) );
			count -= gone;
			place -= gone;
		}
		{
			short piece [4096];
			int part = 0;
			long const got = ov_read ( file, (char *) piece, sizeof ( piece ), 0, 2, 1, &part );
			if ( got < 0 ) return made ? made * 4L : got;
			if ( got == 0 ) {
				if ( !from ) return 0;
				for ( i = 0; i < half; ++i ) left [count + i] = right [count + i] = 0;
				count += half;
				ending = 1;
				continue;
			}
			real = ov_info ( file, part );
			if ( !possible ( real ) ) return made * 4L;
			if ( from != real->rate ) { /* the first piece, or another recording behind the first */
				prepare ( (int) real->rate );
				memset ( left, 0, half * sizeof ( float ) );
				memset ( right, 0, half * sizeof ( float ) );
				place = count = half;
			}
			{
				int const channels = real->channels, frames = (int) ( got / 2 / channels );
				int const second = channels == 1 ? 0 : channels == 2 || channels == 4 ? 1 : 2; /* the middle one comes second */
				for ( i = 0; i < frames; ++i ) {
					left [count + i] = piece [i * channels];
					right [count + i] = piece [i * channels + second];
				}
				count += frames;
			}
		}
	}
	return made * 4L;
}
