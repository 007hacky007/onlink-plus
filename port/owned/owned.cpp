#include "owned.h"
#include "zip.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>

#if defined ( __has_include ) && __has_include ( <filesystem> )
#include <filesystem>
namespace fs = std::filesystem;
#else
#include <experimental/filesystem>
namespace fs = std::experimental::filesystem;
#endif

#ifdef _WIN32
#include <windows.h>
#endif

namespace
{

	struct Entry
	{
		char const *name;
		uint32_t checksum;
	};

#include "contents.inc"

	struct Archive
	{
		char const *name;
		Entry const *entries;
		size_t count;
	};

	const Archive ARCHIVES [] = {
		{ "graphics.dat", GRAPHICS, sizeof ( GRAPHICS ) / sizeof ( Entry ) },
		{ "sounds.dat", SOUNDS, sizeof ( SOUNDS ) / sizeof ( Entry ) },
		{ "loading.dat", LOADING, sizeof ( LOADING ) / sizeof ( Entry ) },
	};

	// The full game has it, the free demo does not. It is no ZIP file.
	char const *const WORLD = "world.dat";
	char const *const WORLD_START = "REDSHIRT";
	const uintmax_t LARGEST_ARCHIVE = 64 << 20;
	const uintmax_t SMALLEST_WORLD = 5000000;

	const uintmax_t SMALLEST_PROGRAM = 100000;

	std::ifstream open ( fs::path const &path )
	{
#ifdef _WIN32
		return std::ifstream ( path, std::ios::binary );
#else
		return std::ifstream ( path.string (), std::ios::binary );
#endif
	}

	std::vector<unsigned char> start ( fs::path const &path, size_t length )
	{
		std::vector<unsigned char> data ( length );
		std::ifstream file = open ( path );
		file.read ( (char *) data.data (), (std::streamsize) length );
		if ( !file ) data.clear ();
		return data;
	}

	// The contents count, not only the table: that alone could be written by hand
	bool same ( Archive const &archive, fs::path const &path )
	{
		std::error_code error;
		if ( fs::file_size ( path, error ) > LARGEST_ARCHIVE || error ) return false;
		zip::Archive const file ( zip::file ( path.u8string () ) );
		zip::Bytes data;
		size_t equal = 0;
		for ( size_t i = 0; i < archive.count; ++i ) {
			zip::Entry const *entry = file.find ( archive.entries [i].name );
			equal += entry && entry->checksum == archive.entries [i].checksum && file.read ( *entry, data );
		}
		return equal * 10 >= archive.count * 9;  // other releases may differ a little
	}

	std::vector<fs::path> list ( fs::path const &folder )
	{
		std::vector<fs::path> found;
		std::error_code error;
		fs::directory_iterator i ( folder, error ), end;
		while ( !error && i != end ) {
			found.push_back ( i->path () );
			i.increment ( error );
		}
		return found;
	}

	fs::path named ( std::vector<fs::path> const &files, char const *name )
	{
		for ( fs::path const &file : files )
			if ( zip::lower ( file.filename ().u8string () ) == name ) return file;
		return fs::path ();
	}

	// What Windows, Linux and macOS start, by its first bytes
	bool is_program ( fs::path const &path )
	{
		std::vector<unsigned char> first = start ( path, 4 );
		if ( first.empty () ) return false;
		if ( first [0] == 'M' && first [1] == 'Z' ) return true;
		uint32_t kind = zip::number ( first, 0, 4 );
		for ( uint32_t known : { 0x464c457fu, 0xfeedfaceu, 0xfeedfacfu, 0xcefaedfeu, 0xcffaedfeu, 0xbebafecau } )
			if ( kind == known ) return true;
		return false;
	}

	bool is_world ( fs::path const &path )
	{
		std::error_code error;
		if ( fs::file_size ( path, error ) < SMALLEST_WORLD || error ) return false;
		std::vector<unsigned char> first = start ( path, strlen ( WORLD_START ) );
		return !first.empty () && !memcmp ( first.data (), WORLD_START, first.size () );
	}

	bool has_program ( fs::path const &folder )
	{
		for ( fs::path const &file : list ( folder ) ) {
			std::error_code error;
			if ( zip::lower ( file.filename ().u8string () ).find ( "uplink" ) == std::string::npos ) continue;
			if ( zip::lower ( file.filename ().u8string () ).find ( "reconnected" ) != std::string::npos ) continue;  // this mod
			if ( !fs::is_regular_file ( file, error ) ) continue;
			if ( fs::file_size ( file, error ) >= SMALLEST_PROGRAM && !error && is_program ( file ) ) return true;
		}
		return false;
	}

	// Empty when the archives are in this folder and right
	std::string problem ( fs::path const &folder, bool mac )
	{
		std::vector<fs::path> files = list ( folder );
		for ( Archive const &archive : ARCHIVES ) {
			fs::path file = named ( files, archive.name );
			if ( file.empty () ) return std::string ( archive.name ) + " is missing";
			if ( !same ( archive, file ) ) return std::string ( archive.name ) + " is not Uplink's";
		}
		if ( mac ) return "";  // the Steam version for the Mac has no world.dat
		fs::path world = named ( files, WORLD );
		if ( world.empty () ) return "world.dat is missing, as in the demo of Uplink";
		if ( !is_world ( world ) ) return "world.dat is not Uplink's";
		return "";
	}

	std::string variable ( char const *name )
	{
#ifdef _WIN32
		std::wstring wide ( name, name + strlen ( name ) );
		wchar_t const *value = _wgetenv ( wide.c_str () );
		return value ? fs::path ( value ).u8string () : "";
#else
		char const *value = getenv ( name );
		return value ? value : "";
#endif
	}

	// Folders in this one that may hold Uplink, such as "Uplink Hacker Elite"
	std::vector<std::string> alike ( std::string const &folder )
	{
		std::vector<std::string> found;
		for ( fs::path const &path : list ( fs::u8path ( folder ) ) )
			if ( zip::lower ( path.filename ().u8string () ).find ( "uplink" ) != std::string::npos )
				found.push_back ( path.u8string () );
		return found;
	}

#ifdef _WIN32

	// Where GOG's installers and its Galaxy note the folder of each game
	std::vector<std::string> gog ()
	{
		std::vector<std::string> found;
		for ( REGSAM view : { KEY_WOW64_32KEY, KEY_WOW64_64KEY } ) {
			HKEY games;
			if ( RegOpenKeyExW ( HKEY_LOCAL_MACHINE, L"SOFTWARE\\GOG.com\\Games", 0, KEY_READ | view, &games ) ) continue;
			wchar_t name [256], folder [1024];
			for ( DWORD i = 0; RegEnumKeyW ( games, i, name, 256 ) == ERROR_SUCCESS; ++i ) {
				DWORD size = sizeof ( folder );
				if ( RegGetValueW ( games, name, L"path", RRF_RT_REG_SZ, NULL, folder, &size ) ) continue;
				std::string path = fs::path ( folder ).u8string ();
				if ( zip::lower ( path ).find ( "uplink" ) != std::string::npos ) found.push_back ( path );
			}
			RegCloseKey ( games );
		}
		return found;
	}

#endif

	// The libraries of a Steam installation, itself first
	std::vector<std::string> steam ( std::string const &folder )
	{
		std::vector<std::string> found ( 1, folder );
		fs::path path = fs::u8path ( folder ) / "steamapps" / "libraryfolders.vdf";
#ifdef _WIN32
		std::ifstream file ( path );
#else
		std::ifstream file ( path.string () );
#endif
		std::string line;
		while ( std::getline ( file, line ) ) {
			size_t key = line.find ( "\"path\"" );
			if ( key == std::string::npos ) continue;
			size_t from = line.find ( '"', key + 6 ), to = line.rfind ( '"' );
			if ( from == std::string::npos || to <= from ) continue;
			std::string library = line.substr ( from + 1, to - from - 1 );
			for ( size_t i = 0; ( i = library.find ( "\\\\", i ) ) != std::string::npos; ++i )
				library.erase ( i, 1 );
			found.push_back ( library );
		}
		for ( std::string &library : found ) library += "/steamapps/common/Uplink";
		return found;
	}

}

char const *const owned::MESSAGE =
	"Uplink: Reconnected is a mod and needs Uplink by Introversion Software.\n\n"
	"The licence of Uplink allows it only on a computer on which a purchased copy of Uplink is "
	"installed. No such copy was found.\n\n"
	"Uplink is sold here:\n"
	"Steam: https://store.steampowered.com/app/1510/\n"
	"GOG: https://www.gog.com/en/game/uplink_hacker_elite";

owned::Found owned::look ( std::string const &folder )
{

	fs::path path = fs::u8path ( folder );
	Found found = { folder, "", "" };

	// The archives, and where the program is that belongs to them
	struct Place
	{
		fs::path archives, program;
		bool mac;
	};
	std::vector<Place> places = {
		{ path, path, false },
		{ path / "lib", path / "lib", false },  // Introversion's installer for Linux
		{ path / "game", path / "game", false },
		{ path / "game" / "lib", path / "game" / "lib", false },
	};
	for ( fs::path const &inside : { path, path / "Uplink.app" } )
		places.push_back ( { inside / "Contents" / "Resources", inside / "Contents" / "MacOS", true } );

	for ( Place const &place : places ) {
		std::string here = problem ( place.archives, place.mac );
		if ( here.empty () && !has_program ( place.program ) && !has_program ( place.archives ) )
			here = "Uplink's program is missing";
		if ( here.empty () ) {
			found.problem = "";
			found.archives = place.archives.u8string ();
			return found;
		}
		// Of all places, the one where something was found has the better reason
		if ( found.problem.empty () || found.problem == "graphics.dat is missing" ) found.problem = here;
	}

	return found;

}

std::vector<std::string> owned::usual_places ()
{

	std::vector<std::string> found;
	auto add = [&] ( std::vector<std::string> const &more ) {
		found.insert ( found.end (), more.begin (), more.end () );
	};

#ifdef _WIN32

	wchar_t folder [1024];
	DWORD size = sizeof ( folder );
	if ( RegGetValueW ( HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", RRF_RT_REG_SZ,
			NULL, folder, &size ) == ERROR_SUCCESS )
		add ( steam ( fs::path ( folder ).u8string () ) );

	for ( char const *name : { "ProgramFiles(x86)", "ProgramFiles" } ) {
		std::string programs = variable ( name );
		if ( programs.empty () ) continue;
		add ( steam ( programs + "\\Steam" ) );
		add ( alike ( programs ) );
		add ( alike ( programs + "\\GOG Galaxy\\Games" ) );
	}

	add ( gog () );
	add ( alike ( "C:\\GOG Games" ) );

#else

	std::string home = variable ( "HOME" );

#ifdef __APPLE__
	add ( steam ( home + "/Library/Application Support/Steam" ) );
	add ( alike ( "/Applications" ) );
	add ( alike ( home + "/Applications" ) );
#else
	add ( steam ( home + "/.local/share/Steam" ) );
	add ( steam ( home + "/.steam/steam" ) );
	add ( alike ( home + "/GOG Games" ) );
	add ( { "/usr/local/games/uplink", "/opt/uplink", "/usr/games/uplink" } );
#endif

#endif

	return found;

}

owned::Found owned::search ( std::string const &remembered )
{

	std::vector<std::string> places = usual_places ();
	if ( !remembered.empty () ) places.insert ( places.begin (), remembered );

	for ( std::string const &place : places ) {
		Found found = look ( place );
		if ( found.problem.empty () ) return found;
	}

	Found none = { "", MESSAGE, "" };
	return none;

}
