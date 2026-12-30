/*
 * Read before every file of the game on Windows. There size_t has 8 bytes and long 4.
 * The game reads numbers of rows into a size_t with "%lu", which would leave half of
 * it as it was.
 */

#ifdef __cplusplus

#include <cstddef>
#include <cstdio>

namespace port
{

	template <class T> struct Place
	{
		T *to;
		T *pointer () { return to; }
	};

	template <> struct Place<size_t>
	{
		size_t *to;
		unsigned long value;
		explicit Place ( size_t *place ) : to ( place ), value ( (unsigned long) *place ) {}
		Place ( Place const & ) = delete;
		~Place () { if ( value != (unsigned long) *to ) *to = value; }  // only what was read
		unsigned long *pointer () { return &value; }
	};

	template <class... T> int scan ( char const *text, char const *format, T *...to )
	{
		return sscanf ( text, format, Place<T> { to }.pointer ()... );
	}

}

#define sscanf port::scan

#endif
