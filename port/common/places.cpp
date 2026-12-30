#include "places.h"
#include "files.h"

#include <cstdlib>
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
#else
#include <pwd.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#endif

char const *const places::NAME = "Uplink: Reconnected";
char const *const places::UPLINK = "uplink.txt";

namespace
{

#if defined ( _WIN32 ) || defined ( __APPLE__ )
	char const *const FOLDER = "Uplink Reconnected", *const BEFORE = "Onlink Plus";
#else
	char const *const FOLDER = ".uplink-reconnected", *const BEFORE = ".onlink-plus";
#endif

	// The mod had another name before. That folder is copied once, so that agents and settings are
	// still there, and stays as it is. When that fails the old one is used, and the next start tries again.
	fs::path with_old_agents ( fs::path const &base )
	{
		fs::path const folder = base / FOLDER, before = base / BEFORE;
		std::error_code error;
		if ( fs::exists ( folder, error ) || !fs::is_directory ( before, error ) ) return folder;
		fs::path part = folder;
		part += ".part";
		fs::remove_all ( part, error );
		error.clear ();
		fs::copy ( before, part, fs::copy_options::recursive, error );
		if ( !error ) fs::rename ( part, folder, error );
		if ( !error ) return folder;
		fs::remove_all ( part, error );
		return before;
	}

	std::ifstream open ( std::string const &file )
	{
#ifdef _WIN32
		return std::ifstream ( fs::u8path ( file ), std::ios::binary );
#else
		return std::ifstream ( file, std::ios::binary );
#endif
	}

}

std::string places::data_folder ()
{

#ifdef _WIN32
	wchar_t const *base = _wgetenv ( L"APPDATA" );
	fs::path const parent = base ? base : L".";
#else
	char const *base = getenv ( "HOME" );
	if ( !base || !*base ) {
		passwd const *user = getpwuid ( getuid () );
		base = user ? user->pw_dir : NULL;
	}
	fs::path parent = base ? base : ".";
#ifdef __APPLE__
	parent /= "Library/Application Support";
#endif
#endif

	fs::path const folder = with_old_agents ( parent );
	std::error_code error;
	fs::create_directories ( folder, error );
	return folder.u8string () + "/";

}

std::string places::program_folder ()
{

	fs::path program;

#ifdef _WIN32
	wchar_t name [4096];
	if ( GetModuleFileNameW ( NULL, name, 4096 ) ) program = name;
#elif defined ( __APPLE__ )
	char name [4096];
	uint32_t size = sizeof ( name );
	if ( _NSGetExecutablePath ( name, &size ) == 0 ) program = name;
#else
	std::error_code error;
	program = fs::read_symlink ( "/proc/self/exe", error );
#endif

	return program.parent_path ().u8string () + "/";

}

std::string places::package ()
{

	std::string folder = program_folder ();
#ifdef __APPLE__
	size_t inside = folder.rfind ( "/MacOS/" );
	if ( inside != std::string::npos && !exists ( folder + files::PACKAGE ) ) folder = folder.substr ( 0, inside ) + "/Resources/";
#endif
	return folder + files::PACKAGE;

}

std::string places::first_line ( std::string const &file )
{

	std::ifstream in = open ( file );
	std::string line;
	std::getline ( in, line );
	while ( !line.empty () && ( line.back () == '\r' || line.back () == '\n' ) ) line.pop_back ();
	return line;

}

bool places::exists ( std::string const &file )
{

	std::error_code error;
	return fs::is_regular_file ( fs::u8path ( file ), error );

}
