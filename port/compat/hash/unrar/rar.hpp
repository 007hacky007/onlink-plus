/* In place of UnRAR's header: the game takes only SHA-1 from there, for its saved games. */

#ifndef included_port_rar_hpp
#define included_port_rar_hpp

#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef uint32_t uint32;

#define HW 5

struct hash_context
{
	uint32 state [HW];
	uint64_t length;  // in bytes
	unsigned char block [64];
};

void hash_initial ( hash_context *c );
void hash_process ( hash_context *c, unsigned char *data, size_t length, bool handsoff );
void hash_final ( hash_context *c, uint32 result [HW], bool handsoff );  // as numbers, not as bytes

#endif
