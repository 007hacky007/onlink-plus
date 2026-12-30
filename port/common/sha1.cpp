/* SHA-1 as FIPS 180-4 describes it, under the names that the game expects */

#include "../compat/hash/unrar/rar.hpp"

namespace
{

	uint32 turn ( uint32 value, int bits ) { return value << bits | value >> ( 32 - bits ); }

	void mix ( hash_context *c )
	{
		uint32 w [80];
		for ( int i = 0; i < 16; ++i ) {
			unsigned char const *p = c->block + i * 4;
			w [i] = (uint32) p [0] << 24 | (uint32) p [1] << 16 | (uint32) p [2] << 8 | p [3];
		}
		for ( int i = 16; i < 80; ++i ) w [i] = turn ( w [i - 3] ^ w [i - 8] ^ w [i - 14] ^ w [i - 16], 1 );
		uint32 a = c->state [0], b = c->state [1], d = c->state [2], e = c->state [3], f = c->state [4];
		for ( int i = 0; i < 80; ++i ) {
			uint32 mixed = i < 20 ? ( b & d ) | ( ~b & e ) : i >= 40 && i < 60 ? ( b & d ) | ( b & e ) | ( d & e ) : b ^ d ^ e;
			uint32 constant = i < 20 ? 0x5a827999 : i < 40 ? 0x6ed9eba1 : i < 60 ? 0x8f1bbcdc : 0xca62c1d6;
			uint32 next = turn ( a, 5 ) + mixed + f + constant + w [i];
			f = e;
			e = d;
			d = turn ( b, 30 );
			b = a;
			a = next;
		}
		c->state [0] += a;
		c->state [1] += b;
		c->state [2] += d;
		c->state [3] += e;
		c->state [4] += f;
	}

}

void hash_initial ( hash_context *c )
{

	uint32 const first [HW] = { 0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0 };
	memcpy ( c->state, first, sizeof ( first ) );
	c->length = 0;

}

void hash_process ( hash_context *c, unsigned char *data, size_t length, bool )
{

	for ( size_t i = 0; i < length; ++i ) {
		c->block [c->length++ % 64] = data [i];
		if ( c->length % 64 == 0 ) mix ( c );
	}

}

void hash_final ( hash_context *c, uint32 result [HW], bool )
{

	uint64_t bits = c->length * 8;
	unsigned char byte = 0x80;
	hash_process ( c, &byte, 1, false );
	for ( byte = 0; c->length % 64 != 56; ) hash_process ( c, &byte, 1, false );
	for ( int i = 56; i >= 0; i -= 8 ) {
		byte = (unsigned char) ( bits >> i );
		hash_process ( c, &byte, 1, false );
	}
	memcpy ( result, c->state, sizeof ( c->state ) );

}
