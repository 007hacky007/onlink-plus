#include "files.h"
#include "picture.h"

#include <cstdlib>
#include <map>
#include <memory>
#include <sstream>

#if defined ( __has_include ) && __has_include ( <filesystem> )
#include <filesystem>
namespace fs = std::filesystem;
#else
#include <experimental/filesystem>
namespace fs = std::experimental::filesystem;
#endif

char const *const files::PACKAGE = "reconnected.dat";

namespace
{

	typedef std::vector<std::unique_ptr<zip::Archive>> Archives;

	// Later ones hold corrections of earlier ones
	Archives uplink ( std::string const &folder )
	{
		std::map<std::string, fs::path> sorted;
		std::error_code error;
		fs::directory_iterator i ( fs::u8path ( folder ), error ), end;
		while ( !error && i != end ) {
			std::string name = zip::lower ( i->path ().filename ().u8string () );
			if ( name.size () > 4 && name.substr ( name.size () - 4 ) == ".dat" && name != "world.dat" && name != files::PACKAGE )
				sorted [( name.compare ( 0, 5, "patch" ) ? "1" : "2" ) + name] = i->path ();
			i.increment ( error );
		}
		Archives found;
		for ( auto const &file : sorted )
			found.emplace_back ( new zip::Archive ( zip::file ( file.second.u8string () ) ) );
		return found;
	}

	// The file with this checksum, or the newest of the first name that is there
	bool find ( Archives const &archives, std::string const &names, std::string &name, uint32_t checksum, zip::Bytes &data, bool &exact )
	{
		exact = false;
		zip::Entry const *newest = NULL;
		zip::Archive const *where = NULL;
		std::istringstream all ( names );
		while ( !newest && std::getline ( all, name, '|' ) )
			for ( auto const &archive : archives ) {
				zip::Entry const *entry = archive->find ( name );
				if ( !entry ) continue;
				newest = entry;
				where = archive.get ();
				if ( ( exact = entry->checksum == checksum ) ) break;
			}
		return newest && where->read ( *newest, data );
	}

	bool ends ( std::string const &name, char const *with )
	{
		std::string end = with;
		return name.size () >= end.size () && !name.compare ( name.size () - end.size (), end.size (), end );
	}

	// "=FROM COUNT" repeats lines of the old text, "+COUNT" is followed by that many new ones,
	// "-" removes the last character
	bool edit ( zip::Bytes const &old, zip::Bytes const &steps, zip::Bytes &result )
	{
		auto split = [] ( zip::Bytes const &data, bool windows ) {
			std::vector<std::string> lines ( 1 );
			for ( size_t i = 0; i < data.size (); ++i ) {
				char c = (char) data [i];
				if ( windows && c == '\r' && i + 1 < data.size () && data [i + 1] == '\n' ) continue;
				lines.back () += c;
				if ( c == '\n' ) lines.emplace_back ();
			}
			return lines;
		};
		std::vector<std::string> before = split ( old, true ), todo = split ( steps, false );
		std::string text;
		for ( size_t i = 0; i < todo.size () && !todo [i].empty (); ++i ) {
			std::istringstream line ( todo [i].substr ( 1 ) );
			size_t from = 0, count = 0;
			if ( todo [i] [0] == '=' ) {
				line >> from >> count;
				if ( !line || from > before.size () || count > before.size () - from ) return false;
				while ( count-- > 0 ) text += before [from++];
			}
			else if ( todo [i] [0] == '+' ) {
				line >> count;
				if ( !line || count > todo.size () - i - 1 ) return false;
				while ( count-- > 0 ) text += todo [++i];
			}
			else if ( todo [i] [0] == '-' && !text.empty () ) text.pop_back ();
			else return false;
		}
		result.assign ( text.begin (), text.end () );
		return true;
	}

	std::vector<std::string> words ( std::string const &line )
	{
		std::vector<std::string> found ( 1 );
		for ( char c : line ) {
			if ( c == '\r' ) continue;
			if ( c == '\t' ) found.emplace_back ();
			else found.back () += c;
		}
		return found;
	}

}

std::vector<files::File> files::all ( std::string const &archives, std::string const &package, std::string &problem )
{

	std::vector<File> found;
	zip::Archive const own ( zip::file ( package ) );
	zip::Entry const *entry = own.find ( "list.txt" );
	zip::Bytes data;
	if ( !entry || !own.read ( *entry, data ) ) {
		problem = "This file of the mod is missing or damaged:\n" + package;
		return found;
	}

	Archives const theirs = uplink ( archives );
	std::istringstream list ( std::string ( data.begin (), data.end () ) );
	std::string line, missing;
	size_t lost = 0;

	// NAME KIND [UPLINK'S NAMES WITH | BETWEEN THEM, CHECKSUM, CHANNELS]
	while ( std::getline ( list, line ) ) {
		std::vector<std::string> const field = words ( line );
		if ( field.size () < 2 ) continue;
		std::string const &name = field [0], &kind = field [1];
		File file = { name, zip::Bytes () };
		zip::Bytes change;
		zip::Entry const *mine = own.find ( name );

		if ( kind == "own" || kind == "change" || kind == "edit" ) {
			if ( !mine || !own.read ( *mine, change ) ) {
				problem = "This file of the mod is damaged:\n" + package;
				return std::vector<File> ();
			}
		}
		if ( kind == "own" ) {
			file.data.swap ( change );
			found.push_back ( std::move ( file ) );
			continue;
		}

		bool exact = false;
		std::string base;
		if ( field.size () < 5 || !find ( theirs, field [2], base, (uint32_t) strtoul ( field [3].c_str (), NULL, 16 ), data, exact ) ) {
			if ( !lost++ ) missing = field.size () > 2 ? field [2] : name;
			continue;
		}

		// In another release a change does not fit, and Uplink's own file has to do
		if ( ends ( base, ".tif" ) && ends ( name, ".png" ) ) {
			Picture picture;
			if ( !read_tiff ( data, picture ) ) {
				if ( !lost++ ) missing = base;
				continue;
			}
			recolour ( picture, atoi ( field [4].c_str () ) );
			if ( kind == "change" && exact && change.size () == picture.pixels.size () )
				for ( size_t i = 0; i < change.size (); ++i )
					picture.pixels [i] = (unsigned char) ( picture.pixels [i] + change [i] );
			file.data = write_png ( picture );
		}
		else if ( kind != "edit" || !exact || !edit ( data, change, file.data ) ) file.data = data;
		found.push_back ( std::move ( file ) );
	}

	if ( lost )
		problem = "This version of Uplink lacks " + std::to_string ( lost ) + " files that the mod needs, the first is\n" + missing;
	return lost ? std::vector<File> () : found;

}
