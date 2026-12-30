
/*

	The hash functions of the game: MD2 and MD5, and what the game calls
	MD4 and SHA, which are MD2 and MD5 used twice.

  */

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include <iostream>

#include "app/app.h"
#include "app/globals.h"

#include "hasher.h"

using namespace std;


// ============================================================================
// State of MD5


typedef unsigned char uint1;

unsigned int state [4];
unsigned int cc_cont [2];						// Bits so far, low word first
unsigned char buffer [64];
unsigned char digest [16];
bool finalized;


// ============================================================================
// State of MD2


unsigned char m1 [48];							// Work space
unsigned char m2 [16];							// Checksum
unsigned char m3 [16];							// Input that does not fill a block yet
unsigned int m4;								// Bytes in m3
unsigned char digestmd2 [16];

static const unsigned char MD2_S [256] = {
	 41,  46,  67, 201, 162, 216, 124,   1,  61,  54,  84, 161, 236, 240,   6,  19,
	 98, 167,   5, 243, 192, 199, 115, 140, 152, 147,  43, 217, 188,  76, 130, 202,
	 30, 155,  87,  60, 253, 212, 224,  22, 103,  66, 111,  24, 138,  23, 229,  18,
	190,  78, 196, 214, 218, 158, 222,  73, 160, 251, 245, 142, 187,  47, 238, 122,
	169, 104, 121, 145,  21, 178,   7,  63, 148, 194,  16, 137,  11,  34,  95,  33,
	128, 127,  93, 154,  90, 144,  50,  39,  53,  62, 204, 231, 191, 247, 151,   3,
	255,  25,  48, 179,  72, 165, 181, 209, 215,  94, 146,  42, 172,  86, 170, 198,
	 79, 184,  56, 210, 150, 164, 125, 182, 118, 252, 107, 226, 156, 116,   4, 241,
	 69, 157, 112,  89, 100, 113, 135,  32, 134,  91, 207, 101, 230,  45, 168,   2,
	 27,  96,  37, 173, 174, 176, 185, 246,  28,  70,  97, 105,  52,  64, 126,  15,
	 85,  71, 163,  35, 221,  81, 175,  58, 195,  92, 249, 206, 186, 197, 234,  38,
	 44,  83,  13, 110, 133,  40, 132,   9, 211, 223, 205, 244,  65, 129,  77,  82,
	106, 220,  55, 200, 108, 193, 171, 250,  36, 225, 123,   8,  12, 189, 177,  74,
	120, 136, 149, 139, 227,  99, 232, 109, 233, 203, 213, 254,  59,   0,  29,  57,
	242, 239, 183,  14, 102,  88, 208, 228, 166, 119, 114, 248, 235, 117,  75,  10,
	 49,  68,  80, 180, 143, 237,  31,  26, 219, 153, 141,  51, 159,  17, 131,  20
};


void encode ( unsigned char *output, unsigned int *input, unsigned int len )
{

	unsigned int i = 0;
	size_t j = 0;

	do {

		output [(unsigned int) j] = (unsigned char) ( input [i] & 0xff );
		output [j + 1] = (unsigned char) ( ( input [i] >> 8 ) & 0xff );
		output [j + 2] = (unsigned char) ( ( input [i] >> 16 ) & 0xff );
		output [j + 3] = (unsigned char) ( ( input [i] >> 24 ) & 0xff );

		++i;
		j += 4;

	} while ( (unsigned int) j < len );

}


// ============================================================================
// MD2


char *hex_digestmd2 ()
{

	char *s = new char [33];

	for ( int i = 0; i < 16; ++i )
		sprintf ( s + i * 2, "%02x", digestmd2 [i] );

	s [32] = '\0';

	return s;

}

void initmd2 ()
{

	m4 = 0;
	memset ( m1, 0, sizeof ( m1 ) );
	memset ( m2, 0, sizeof ( m2 ) );
	memset ( m3, 0, sizeof ( m3 ) );

}

void updatemd2 ( unsigned char const *input, unsigned int length )
{

	while ( length ) {

		unsigned int part = ( length < 16 - m4 ) ? length : 16 - m4;

		memcpy ( m3 + m4, input, part );
		m4 += part;
		input += part;
		length -= part;

		if ( m4 == 16 ) {

			m4 = 0;
			memcpy ( m1 + 16, m3, 16 );

			unsigned char t = m2 [15];

			for ( int i = 0; i < 16; ++i ) {
				m1 [32 + i] = m1 [16 + i] ^ m1 [i];
				t = m2 [i] ^= MD2_S [m3 [i] ^ t];
			}

			t = 0;

			for ( int i = 0; i < 18; ++i ) {

				for ( int j = 0; j < 48; ++j )
					t = m1 [j] ^= MD2_S [t];

				t = ( t + i ) & 0xff;

			}

		}

	}

}

void TruncatedFinal ( unsigned char *hash, unsigned int size )
{

	unsigned char padding [16];
	unsigned int padlen = 16 - m4;

	for ( unsigned int i = 0; i < padlen; ++i )
		padding [i] = (unsigned char) padlen;

	updatemd2 ( padding, padlen );
	updatemd2 ( m2, 16 );

	memcpy ( hash, m1, size );

}

char *getMd2Hash ( char const *text )
{

	unsigned int length = strlen ( text );

	initmd2 ();
	updatemd2 ( (unsigned char const *) text, length );
	TruncatedFinal ( digestmd2, 16 );
	return hex_digestmd2 ();

}

char *getMd4Hash ( char const *text )
{

	return getMd2Hash ( getMd2Hash ( text ) );

}

char *getMd2Hash ( FILE *file )
{

	initmd2 ();
	updatemd2 ( (unsigned char const *) file, 9 );
	TruncatedFinal ( digestmd2, 16 );
	return hex_digestmd2 ();

}

char *getMd4Hash ( FILE *file )
{

	return getMd2Hash ( getMd2Hash ( file ) );

}


// ============================================================================
// MD5


void initmd5 ()
{

	finalized = false;

	cc_cont [0] = 0;
	cc_cont [1] = 0;

	state [0] = 0x67452301;
	state [1] = 0xefcdab89;
	state [2] = 0x98badcfe;
	state [3] = 0x10325476;

}

char *hex_digestmd5 ()
{

	char *s = new char [33];

	if ( !finalized ) {
		cerr << "MD5::hex_digest:  Can't get digest if you haven't " << "finalized the digest!" << endl;
		return "";
	}

	for ( int i = 0; i < 16; ++i )
		sprintf ( s + i * 2, "%02x", digest [i] );

	s [32] = '\0';

	return s;

}

static inline unsigned int rotate_left ( unsigned int x, unsigned int n )
{

	return ( x << n ) | ( x >> ( 32 - n ) );

}

static inline void FF ( unsigned int &a, unsigned int b, unsigned int c, unsigned int d, unsigned int x, unsigned int s, unsigned int k )
{

	a = rotate_left ( a + ( ( b & c ) | ( ~b & d ) ) + x + k, s ) + b;

}

static inline void GG ( unsigned int &a, unsigned int b, unsigned int c, unsigned int d, unsigned int x, unsigned int s, unsigned int k )
{

	a = rotate_left ( a + ( ( b & d ) | ( c & ~d ) ) + x + k, s ) + b;

}

static inline void HH ( unsigned int &a, unsigned int b, unsigned int c, unsigned int d, unsigned int x, unsigned int s, unsigned int k )
{

	a = rotate_left ( a + ( b ^ c ^ d ) + x + k, s ) + b;

}

static inline void II ( unsigned int &a, unsigned int b, unsigned int c, unsigned int d, unsigned int x, unsigned int s, unsigned int k )
{

	a = rotate_left ( a + ( c ^ ( b | ~d ) ) + x + k, s ) + b;

}

static inline void decode ( unsigned int *output, unsigned char *input, unsigned int len )
{

	for ( unsigned int i = 0, j = 0; j < len; ++i, j += 4 )
		output [i] = (unsigned int) input [j] | ( (unsigned int) input [j + 1] << 8 ) |
					 ( (unsigned int) input [j + 2] << 16 ) | ( (unsigned int) input [j + 3] << 24 );

}

void transform ( uint1 *block )
{

	unsigned int a = state [0], b = state [1], c = state [2], d = state [3];
	unsigned int x [16];

	decode ( x, block, 64 );

	assert ( !finalized );

	// Round 1

	FF ( a, b, c, d, x[ 0],  7, 0xd76aa478 );
	FF ( d, a, b, c, x[ 1], 12, 0xe8c7b756 );
	FF ( c, d, a, b, x[ 2], 17, 0x242070db );
	FF ( b, c, d, a, x[ 3], 22, 0xc1bdceee );
	FF ( a, b, c, d, x[ 4],  7, 0xf57c0faf );
	FF ( d, a, b, c, x[ 5], 12, 0x4787c62a );
	FF ( c, d, a, b, x[ 6], 17, 0xa8304613 );
	FF ( b, c, d, a, x[ 7], 22, 0xfd469501 );
	FF ( a, b, c, d, x[ 8],  7, 0x698098d8 );
	FF ( d, a, b, c, x[ 9], 12, 0x8b44f7af );
	FF ( c, d, a, b, x[10], 17, 0xffff5bb1 );
	FF ( b, c, d, a, x[11], 22, 0x895cd7be );
	FF ( a, b, c, d, x[12],  7, 0x6b901122 );
	FF ( d, a, b, c, x[13], 12, 0xfd987193 );
	FF ( c, d, a, b, x[14], 17, 0xa679438e );
	FF ( b, c, d, a, x[15], 22, 0x49b40821 );

	// Round 2

	GG ( a, b, c, d, x[ 1],  5, 0xf61e2562 );
	GG ( d, a, b, c, x[ 6],  9, 0xc040b340 );
	GG ( c, d, a, b, x[11], 14, 0x265e5a51 );
	GG ( b, c, d, a, x[ 0], 20, 0xe9b6c7aa );
	GG ( a, b, c, d, x[ 5],  5, 0xd62f105d );
	GG ( d, a, b, c, x[10],  9, 0x02441453 );
	GG ( c, d, a, b, x[15], 14, 0xd8a1e681 );
	GG ( b, c, d, a, x[ 4], 20, 0xe7d3fbc8 );
	GG ( a, b, c, d, x[ 9],  5, 0x21e1cde6 );
	GG ( d, a, b, c, x[14],  9, 0xc33707d6 );
	GG ( c, d, a, b, x[ 3], 14, 0xf4d50d87 );
	GG ( b, c, d, a, x[ 8], 20, 0x455a14ed );
	GG ( a, b, c, d, x[13],  5, 0xa9e3e905 );
	GG ( d, a, b, c, x[ 2],  9, 0xfcefa3f8 );
	GG ( c, d, a, b, x[ 7], 14, 0x676f02d9 );
	GG ( b, c, d, a, x[12], 20, 0x8d2a4c8a );

	// Round 3

	HH ( a, b, c, d, x[ 5],  4, 0xfffa3942 );
	HH ( d, a, b, c, x[ 8], 11, 0x8771f681 );
	HH ( c, d, a, b, x[11], 16, 0x6d9d6122 );
	HH ( b, c, d, a, x[14], 23, 0xfde5380c );
	HH ( a, b, c, d, x[ 1],  4, 0xa4beea44 );
	HH ( d, a, b, c, x[ 4], 11, 0x4bdecfa9 );
	HH ( c, d, a, b, x[ 7], 16, 0xf6bb4b60 );
	HH ( b, c, d, a, x[10], 23, 0xbebfbc70 );
	HH ( a, b, c, d, x[13],  4, 0x289b7ec6 );
	HH ( d, a, b, c, x[ 0], 11, 0xeaa127fa );
	HH ( c, d, a, b, x[ 3], 16, 0xd4ef3085 );
	HH ( b, c, d, a, x[ 6], 23, 0x04881d05 );
	HH ( a, b, c, d, x[ 9],  4, 0xd9d4d039 );
	HH ( d, a, b, c, x[12], 11, 0xe6db99e5 );
	HH ( c, d, a, b, x[15], 16, 0x1fa27cf8 );
	HH ( b, c, d, a, x[ 2], 23, 0xc4ac5665 );

	// Round 4

	II ( a, b, c, d, x[ 0],  6, 0xf4292244 );
	II ( d, a, b, c, x[ 7], 10, 0x432aff97 );
	II ( c, d, a, b, x[14], 15, 0xab9423a7 );
	II ( b, c, d, a, x[ 5], 21, 0xfc93a039 );
	II ( a, b, c, d, x[12],  6, 0x655b59c3 );
	II ( d, a, b, c, x[ 3], 10, 0x8f0ccc92 );
	II ( c, d, a, b, x[10], 15, 0xffeff47d );
	II ( b, c, d, a, x[ 1], 21, 0x85845dd1 );
	II ( a, b, c, d, x[ 8],  6, 0x6fa87e4f );
	II ( d, a, b, c, x[15], 10, 0xfe2ce6e0 );
	II ( c, d, a, b, x[ 6], 15, 0xa3014314 );
	II ( b, c, d, a, x[13], 21, 0x4e0811a1 );
	II ( a, b, c, d, x[ 4],  6, 0xf7537e82 );
	II ( d, a, b, c, x[11], 10, 0xbd3af235 );
	II ( c, d, a, b, x[ 2], 15, 0x2ad7d2bb );
	II ( b, c, d, a, x[ 9], 21, 0xeb86d391 );

	state [0] += a;
	state [1] += b;
	state [2] += c;
	state [3] += d;

}

static inline void copy ( unsigned char *output, unsigned char *input, unsigned int len )
{

	for ( unsigned int i = 0; i < len; ++i )
		output [i] = input [i];

}

void updatemd5 ( unsigned char *input, unsigned int length )
{

	if ( finalized ) {
		cerr << "MD5::update:  Can't update a finalized digest!" << endl;
		return;
	}

	unsigned int index = ( cc_cont [0] >> 3 ) & 0x3f;

	if ( ( cc_cont [0] += length << 3 ) < ( length << 3 ) )
		++cc_cont [1];

	cc_cont [1] += length >> 29;

	unsigned int space = 64 - index;
	unsigned int done;

	if ( length >= space ) {

		copy ( buffer + index, input, space );

		transform ( buffer );

		for ( done = space; done + 63 < length; done += 64 )
			transform ( input + done );

		index = 0;

	}
	else
		done = 0;

	copy ( buffer + index, input + done, length - done );

}

void finalize ()
{

	static unsigned char PADDING [64] = { 0x80 };

	unsigned char bits [8];

	if ( finalized ) {
		cerr << "MD5::finalize:  Already finalized this digest!" << endl;
		return;
	}

	encode ( bits, cc_cont, 8 );

	unsigned int index = ( cc_cont [0] >> 3 ) & 0x3f;
	unsigned int padlen = ( index < 56 ) ? ( 56 - index ) : ( 120 - index );
	updatemd5 ( PADDING, padlen );

	updatemd5 ( bits, 8 );

	encode ( digest, state, 16 );

	memset ( buffer, 0, sizeof ( *buffer ) );

	finalized = true;

}

char *getMd5Hash ( char const *text )
{

	unsigned int length = strlen ( text );

	initmd5 ();
	updatemd5 ( (unsigned char *) text, length );
	finalize ();
	return hex_digestmd5 ();

}

char *getShaHash ( char const *text )
{

	return getMd5Hash ( getMd5Hash ( text ) );

}

char *getMd5Hash ( FILE *file )
{

	initmd5 ();
	app->Output ( "%s\n", file );
	updatemd5 ( (unsigned char *) file, 9 );
	finalize ();
	return hex_digestmd5 ();

}

char *getShaHash ( FILE *file )
{

	return getMd5Hash ( getMd5Hash ( file ) );

}
