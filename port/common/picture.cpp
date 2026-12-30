#include "picture.h"

#include <algorithm>
#include <cstring>

namespace
{

	const uint32_t LARGEST_SIDE = 8192;

	class Tiff
	{
		zip::Bytes const &data;
		bool swapped;

	public:
		size_t directory = 0;
		uint32_t fields = 0;

		explicit Tiff ( zip::Bytes const &data ) : data ( data ), swapped ( false )
		{
			if ( data.size () < 8 ) return;
			if ( data [0] == 'M' && data [1] == 'M' ) swapped = true;
			else if ( data [0] != 'I' || data [1] != 'I' ) return;
			directory = value ( 4, 4 );
			if ( value ( 2, 2 ) != 42 || !inside ( directory, 2 ) ) {
				directory = 0;
				return;
			}
			fields = value ( directory, 2 );
			if ( !inside ( directory + 2, (size_t) fields * 12 ) ) fields = 0;
		}

		bool inside ( size_t at, size_t length ) const { return at <= data.size () && length <= data.size () - at; }

		uint32_t value ( size_t at, int bytes ) const
		{
			if ( !inside ( at, (size_t) bytes ) ) return 0;
			uint32_t found = 0;
			for ( int i = 0; i < bytes; ++i )
				found = found << 8 | data [at + (size_t) ( swapped ? i : bytes - 1 - i )];
			return found;
		}

		// All values of a field, or the one that counts when it is missing
		std::vector<uint32_t> field ( uint32_t tag, uint32_t missing ) const
		{
			for ( uint32_t i = 0; i < fields; ++i ) {
				size_t at = directory + 2 + (size_t) i * 12;
				if ( value ( at, 2 ) != tag ) continue;
				uint32_t type = value ( at + 2, 2 ), count = value ( at + 4, 4 );
				int bytes = type == 3 ? 2 : type == 4 ? 4 : type == 1 ? 1 : 0;
				if ( !bytes || !count || count > data.size () ) break;
				size_t from = (size_t) count * (size_t) bytes > 4 ? value ( at + 8, 4 ) : at + 8;
				if ( !inside ( from, (size_t) count * (size_t) bytes ) ) break;
				std::vector<uint32_t> found;
				for ( uint32_t n = 0; n < count; ++n ) found.push_back ( value ( from + (size_t) n * (size_t) bytes, bytes ) );
				return found;
			}
			return std::vector<uint32_t> ( 1, missing );
		}
	};

	// The compression of TIFF number 5, until enough bytes are there
	bool unpack ( unsigned char const *from, size_t length, size_t wanted, zip::Bytes &out )
	{
		struct Code { int before; unsigned char last, first; int length; };
		std::vector<Code> codes ( 4097 );
		for ( int i = 0; i < 256; ++i ) codes [(size_t) i] = { -1, (unsigned char) i, (unsigned char) i, 1 };
		size_t bit = 0;
		int next = 258, width = 9, before = -1;
		zip::Bytes text;
		while ( out.size () < wanted ) {
			if ( bit + (size_t) width > length * 8 ) return false;
			int code = 0;
			for ( int i = 0; i < width; ++i, ++bit ) code = code << 1 | ( from [bit / 8] >> ( 7 - bit % 8 ) & 1 );
			if ( code == 257 ) return false;
			if ( code == 256 ) {
				next = 258;
				width = 9;
				before = -1;
				continue;
			}
			if ( code > next || ( code == next && before < 0 ) || code == 256 || code == 257 || next > 4096 ) return false;
			int source = code == next ? before : code;
			if ( before >= 0 ) {
				if ( next >= 4096 ) return false;
				codes [(size_t) next] = { before, codes [(size_t) source].first, codes [(size_t) before].first, codes [(size_t) before].length + 1 };
				++next;
			}
			text.resize ( (size_t) codes [(size_t) code].length );
			int place = code;
			for ( size_t i = text.size (); i-- > 0; place = codes [(size_t) place].before ) text [i] = codes [(size_t) place].last;
			out.insert ( out.end (), text.begin (), text.end () );
			before = code;
			if ( next >= ( 1 << width ) - 1 && width < 12 ) ++width;
		}
		out.resize ( wanted );
		return true;
	}

	void add ( zip::Bytes &out, uint32_t value )
	{
		for ( int i = 24; i >= 0; i -= 8 ) out.push_back ( (unsigned char) ( value >> i ) );
	}

	void chunk ( zip::Bytes &out, char const *name, zip::Bytes const &data )
	{
		zip::Bytes checked ( name, name + 4 );
		checked.insert ( checked.end (), data.begin (), data.end () );
		add ( out, (uint32_t) data.size () );
		out.insert ( out.end (), checked.begin (), checked.end () );
		add ( out, zip::checksum ( checked ) );
	}

}

bool read_tiff ( zip::Bytes const &data, Picture &picture )
{

	Tiff const file ( data );
	uint32_t width = file.field ( 256, 0 ) [0], height = file.field ( 257, 0 ) [0];
	uint32_t bits = file.field ( 258, 1 ) [0], packing = file.field ( 259, 1 ) [0], kind = file.field ( 262, 9 ) [0];
	uint32_t samples = file.field ( 277, 1 ) [0], rows = file.field ( 278, height ) [0];
	bool differences = file.field ( 317, 1 ) [0] == 2;
	std::vector<uint32_t> places = file.field ( 273, 0 ), lengths = file.field ( 279, 0 ), palette;

	if ( !width || !height || width > LARGEST_SIDE || height > LARGEST_SIDE || bits != 8 || !rows ) return false;
	if ( packing != 1 && packing != 5 ) return false;
	if ( file.field ( 284, 1 ) [0] != 1 || file.field ( 274, 1 ) [0] != 1 ) return false;
	if ( kind == 3 && samples == 1 ) {
		palette = file.field ( 320, 0 );
		if ( palette.size () != 768 ) return false;
	}
	else if ( !( kind == 2 && ( samples == 3 || samples == 4 ) ) && !( kind == 1 && samples == 1 ) ) return false;

	size_t line = (size_t) width * samples;
	zip::Bytes pixels;
	for ( uint32_t strip = 0, top = 0; top < height; ++strip, top += rows ) {
		if ( strip >= places.size () || strip >= lengths.size () || !file.inside ( places [strip], lengths [strip] ) ) return false;
		size_t wanted = line * std::min ( rows, height - top );
		zip::Bytes part;
		if ( packing == 5 ) {
			if ( !lengths [strip] || !unpack ( &data [places [strip]], lengths [strip], wanted, part ) ) return false;
		}
		else {
			if ( lengths [strip] < wanted ) return false;
			part.assign ( data.begin () + (long) places [strip], data.begin () + (long) ( places [strip] + wanted ) );
		}
		if ( differences && packing == 5 )
			for ( size_t i = 0; i < part.size (); ++i )
				if ( i % line >= samples ) part [i] = (unsigned char) ( part [i] + part [i - samples] );
		pixels.insert ( pixels.end (), part.begin (), part.end () );
		if ( rows > height ) break;
	}

	if ( !palette.empty () ) {
		zip::Bytes coloured;
		for ( unsigned char pixel : pixels )
			for ( size_t i = 0; i < 3; ++i ) coloured.push_back ( (unsigned char) ( palette [i * 256 + pixel] >> 8 ) );
		pixels.swap ( coloured );
		samples = 3;
	}

	picture = { width, height, (int) samples, std::move ( pixels ) };
	return true;

}

void recolour ( Picture &picture, int channels )
{

	if ( channels == picture.channels ) return;
	zip::Bytes out;
	for ( size_t i = 0; i < picture.pixels.size (); i += (size_t) picture.channels ) {
		unsigned char const *pixel = &picture.pixels [i];
		int grey = picture.channels < 3;
		unsigned char red = pixel [0], green = pixel [grey ? 0 : 1], blue = pixel [grey ? 0 : 2];
		// The weights that every such program uses
		if ( channels == 1 ) out.push_back ( (unsigned char) ( ( red * 19595 + green * 38470 + blue * 7471 + 0x8000 ) >> 16 ) );
		else {
			out.insert ( out.end (), { red, green, blue } );
			if ( channels == 4 ) out.push_back ( 255 );
		}
	}
	picture.pixels.swap ( out );
	picture.channels = channels;

}

zip::Bytes write_png ( Picture const &picture )
{

	zip::Bytes head, lines, packed = { 0x78, 0x01 }, out = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };

	add ( head, picture.width );
	add ( head, picture.height );
	head.insert ( head.end (), { 8, (unsigned char) ( picture.channels == 1 ? 0 : picture.channels == 3 ? 2 : 6 ), 0, 0, 0 } );
	chunk ( out, "IHDR", head );

	size_t line = (size_t) picture.width * (size_t) picture.channels;
	for ( size_t y = 0; y < picture.height; ++y ) {
		lines.push_back ( 0 );
		lines.insert ( lines.end (), picture.pixels.begin () + (long) ( y * line ), picture.pixels.begin () + (long) ( ( y + 1 ) * line ) );
	}

	uint32_t a = 1, b = 0;
	for ( unsigned char byte : lines ) {
		a = ( a + byte ) % 65521;
		b = ( b + a ) % 65521;
	}

	for ( size_t at = 0; at < lines.size (); at += 65535 ) {
		size_t length = std::min<size_t> ( 65535, lines.size () - at );
		packed.push_back ( at + length == lines.size () );
		for ( size_t number : { length, length ^ 0xffff } ) {
			packed.push_back ( (unsigned char) ( number & 255 ) );
			packed.push_back ( (unsigned char) ( number >> 8 ) );
		}
		packed.insert ( packed.end (), lines.begin () + (long) at, lines.begin () + (long) ( at + length ) );
	}
	add ( packed, b << 16 | a );
	chunk ( out, "IDAT", packed );
	chunk ( out, "IEND", zip::Bytes () );
	return out;

}
