/* Reads ZIP files, the form of Uplink's archives and of reconnected.dat, and undoes the disguise of some. */

#ifndef included_zip_h
#define included_zip_h

#include <cstdint>
#include <string>
#include <vector>

namespace zip
{

	typedef std::vector<unsigned char> Bytes;

	struct Entry
	{
		std::string name;  // in lower case
		uint32_t checksum, packed, size, from;
		int method;
	};

	class Archive
	{
		Bytes data;

	public:
		std::vector<Entry> entries;  // sorted by name, empty when the file makes no sense

		explicit Archive ( Bytes contents );
		Entry const *find ( std::string const &name ) const;
		bool read ( Entry const &entry, Bytes &contents ) const;  // false unless the checksum is right
	};

	Bytes file ( std::string const &path );  // UTF-8, empty when it cannot be read
	uint32_t checksum ( Bytes const &data );
	uint32_t number ( Bytes const &data, size_t at, int bytes );  // smallest byte first
	std::string lower ( std::string text );

}

#endif
