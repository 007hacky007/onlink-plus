#include "zip.h"

#include <algorithm>
#include <csetjmp>
#include <cstring>
#include <fstream>
#include <utility>

#if defined ( __has_include ) && __has_include ( <filesystem> )
#include <filesystem>
namespace fs = std::filesystem;
#else
#include <experimental/filesystem>
namespace fs = std::experimental::filesystem;
#endif

namespace
{

#include "puff.inc"

	const size_t LARGEST_ENTRY = 32 << 20;

	// Uplink adds 128 to every byte of some archives and writes a word before them
	void undisguise ( zip::Bytes &data )
	{
		size_t head = 0;
		if ( data.size () > 9 && !memcmp ( data.data (), "REDSHIRT", 9 ) ) head = 9;
		if ( data.size () > 29 && !memcmp ( data.data (), "REDSHRT2", 9 ) ) head = 29;  // with a checksum
		if ( !head ) return;
		data.erase ( data.begin (), data.begin () + (long) head );
		for ( unsigned char &byte : data ) byte = (unsigned char) ( byte - 128 );
	}

}

std::string zip::lower ( std::string text )
{
	for ( char &c : text )
		if ( c >= 'A' && c <= 'Z' ) c += 'a' - 'A';
	return text;
}

uint32_t zip::number ( Bytes const &data, size_t at, int bytes )
{
	uint32_t value = 0;
	for ( int i = bytes; i-- > 0; ) value = value << 8 | data [at + i];
	return value;
}

uint32_t zip::checksum ( Bytes const &data )
{
	static std::vector<uint32_t> table;
	for ( uint32_t i = (uint32_t) table.size (); i < 256; ++i ) {
		uint32_t value = i;
		for ( int bit = 0; bit < 8; ++bit ) value = value >> 1 ^ ( value & 1 ? 0xedb88320u : 0 );
		table.push_back ( value );
	}
	uint32_t value = 0xffffffffu;
	for ( unsigned char byte : data ) value = value >> 8 ^ table [( value ^ byte ) & 255];
	return ~value;
}

zip::Bytes zip::file ( std::string const &path )
{
#ifdef _WIN32
	std::ifstream in ( fs::u8path ( path ), std::ios::binary | std::ios::ate );
#else
	std::ifstream in ( path, std::ios::binary | std::ios::ate );
#endif
	std::streamoff size = in ? (std::streamoff) in.tellg () : 0;
	if ( size <= 0 ) return Bytes ();
	Bytes data ( (size_t) size );
	in.seekg ( 0 );
	in.read ( (char *) data.data (), (std::streamsize) size );
	if ( !in ) data.clear ();
	return data;
}

zip::Archive::Archive ( Bytes contents ) : data ( std::move ( contents ) )
{

	undisguise ( data );
	size_t size = data.size ();
	if ( size < 22 ) return;

	// The end record stands before a comment of up to 65535 bytes
	size_t end = size - 21, last = size > 22 + 65535 ? size - 22 - 65535 : 0;
	while ( end-- > last )
		if ( number ( data, end, 4 ) == 0x06054b50 ) break;
	if ( end == (size_t) -1 || number ( data, end, 4 ) != 0x06054b50 ) return;

	uint32_t count = number ( data, end + 10, 2 ), length = number ( data, end + 12, 4 ),
			 at = number ( data, end + 16, 4 );
	if ( at > size || length > size - at ) return;

	size_t stop = (size_t) at + length;
	std::vector<Entry> found;

	for ( size_t place = at; count-- > 0; ) {
		if ( stop - place < 46 || number ( data, place, 4 ) != 0x02014b50 ) return;
		size_t name = number ( data, place + 28, 2 );
		size_t rest = number ( data, place + 30, 2 ) + number ( data, place + 32, 2 );
		if ( stop - place - 46 < name + rest ) return;
		Entry entry;
		entry.name = lower ( std::string ( (char const *) &data [place] + 46, name ) );
		entry.method = (int) number ( data, place + 10, 2 );
		entry.checksum = number ( data, place + 16, 4 );
		entry.packed = number ( data, place + 20, 4 );
		entry.size = number ( data, place + 24, 4 );
		entry.from = number ( data, place + 42, 4 );
		found.push_back ( entry );
		place += 46 + name + rest;
	}

	std::sort ( found.begin (), found.end (), [] ( Entry const &a, Entry const &b ) { return a.name < b.name; } );
	entries.swap ( found );

}

zip::Entry const *zip::Archive::find ( std::string const &name ) const
{

	auto place = std::lower_bound ( entries.begin (), entries.end (), name,
									[] ( Entry const &a, std::string const &b ) { return a.name < b; } );
	return place != entries.end () && place->name == name ? &*place : NULL;

}

bool zip::Archive::read ( Entry const &entry, Bytes &contents ) const
{

	size_t size = data.size ();
	if ( entry.from > size || size - entry.from < 30 || entry.size > LARGEST_ENTRY ) return false;
	if ( number ( data, entry.from, 4 ) != 0x04034b50 ) return false;
	size_t from = (size_t) entry.from + 30 + number ( data, entry.from + 26, 2 ) + number ( data, entry.from + 28, 2 );
	if ( from > size || entry.packed > size - from || !entry.packed ) return false;

	if ( entry.method == 0 ) {
		if ( entry.size != entry.packed ) return false;
		contents.assign ( data.begin () + (long) from, data.begin () + (long) ( from + entry.size ) );
	}
	else if ( entry.method == 8 ) {
		contents.resize ( entry.size + 1 );
		unsigned long length = entry.size, used = entry.packed;
		if ( puff ( contents.data (), &length, &data [from], &used ) || length != entry.size ) return false;
		contents.resize ( length );
	}
	else return false;

	return checksum ( contents ) == entry.checksum;

}
