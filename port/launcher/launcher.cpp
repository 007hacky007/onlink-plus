/*
 * Starts the game. It looks for Uplink, asks for its folder when it is not in a usual
 * place, remembers it, and says what went wrong when the game ends with an error.
 */

#include "owned.h"
#include "places.h"

#include "tinyfiledialogs.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#if defined ( __has_include ) && __has_include ( <filesystem> )
#include <filesystem>
namespace fs = std::filesystem;
#else
#include <experimental/filesystem>
namespace fs = std::experimental::filesystem;
#endif

using std::string;

namespace
{

	enum { WRONG_OPTION = 2, WITHOUT_UPLINK = 3, WITHOUT_DATA = 4, WITHOUT_GAME = 5, NOT_WRITTEN = 6 };

	char const *const OPTIONS =
		"uplink-reconnected [--uplink FOLDER] [--check] [--console] [-- WHAT THE GAME GETS]\n"
		"  --uplink FOLDER  the folder in which Uplink is installed, remembered for later\n"
		"  --check          only say what was found\n"
		"  --console        ask nothing and show no window, write to the command line";

	bool console = false;

	// The system's dialogs refuse text with quotes, because they go through a shell
	string harmless ( string text )
	{
		static char const *const OTHERS [] [2] = { { "'", "\u2019" }, { "\"", "\u201d" }, { "`", "\u2019" }, { "$", " " },
#ifndef _WIN32
			{ "\\", "/" },
#endif
		};
		for ( auto const &other : OTHERS )
			for ( size_t at = 0; ( at = text.find ( other [0], at ) ) != string::npos; at += strlen ( other [1] ) )
				text.replace ( at, 1, other [1] );
		return text;
	}

	void say ( string const &text, char const *icon )
	{
		bool error = !strcmp ( icon, "error" );
		fprintf ( error ? stderr : stdout, "%s\n", text.c_str () );
		if ( !console ) tinyfd_messageBox ( places::NAME, harmless ( text ).c_str (), "ok", icon, 1 );
	}

	bool ask ( string const &text )
	{
		if ( console ) {
			fprintf ( stderr, "%s\n", text.c_str () );
			return false;
		}
		// Not "okcancel": on a Mac the library takes OK there for a refusal
		return tinyfd_messageBox ( places::NAME, harmless ( text ).c_str (), "yesno", "question", 1 ) == 1;
	}

	// 0, or what to end with
	int find_uplink ( string const &folder, string const &given )
	{
		// Remembered for starts from other folders, so with the whole path
		string chosen = given.empty () ? "" : fs::absolute ( fs::u8path ( given ) ).u8string ();
		string file = folder + places::UPLINK, remembered = places::first_line ( file );
		owned::Found uplink = chosen.empty () ? owned::search ( remembered ) : owned::look ( chosen );

		while ( !uplink.problem.empty () ) {
			if ( !ask ( uplink.problem + ( console ? "" : "\n\nDo you want to choose the folder in which Uplink is installed?" ) ) )
				return WITHOUT_UPLINK;
			char const *picked = tinyfd_selectFolderDialog ( "The folder in which Uplink is installed", NULL );
			if ( !picked ) return WITHOUT_UPLINK;
			uplink = owned::look ( picked );
		}

		printf ( "Uplink: %s\n", uplink.folder.c_str () );
		if ( uplink.folder != remembered ) {
			std::ofstream out ( fs::u8path ( file ), std::ios::binary );
			out << uplink.folder << "\n";
			out.close ();
			if ( !out ) {  // the game would look there too, and find nothing
				say ( "Could not write the file\n" + file, "error" );
				return NOT_WRITTEN;
			}
		}
		return 0;
	}

	string last_lines ( string const &file, size_t count )
	{
		std::ifstream in ( fs::u8path ( file ) );
		std::deque<string> lines;
		for ( string line; std::getline ( in, line ); ) {
			while ( !line.empty () && line.back () == '\r' ) line.pop_back ();
			if ( line.empty () ) continue;
			lines.push_back ( line );
			if ( lines.size () > count ) lines.pop_front ();
		}
		string text;
		for ( string const &line : lines ) text += line + "\n";
		return text;
	}

#ifdef _WIN32

	std::wstring wide ( string const &text )
	{
		return fs::u8path ( text ).wstring ();
	}

	// As the C library of the other program takes it apart again
	std::wstring quoted ( string const &argument )
	{
		std::wstring text = L"\"";
		size_t slashes = 0;
		for ( wchar_t c : wide ( argument ) ) {
			if ( c == L'"' ) text.append ( slashes + 1, L'\\' );
			slashes = c == L'\\' ? slashes + 1 : 0;
			text += c;
		}
		return text.append ( slashes, L'\\' ) + L"\"";
	}

	bool run ( string const &program, std::vector<string> const &arguments, string const &log, int &result )
	{
		SECURITY_ATTRIBUTES inherited = { sizeof ( inherited ), NULL, TRUE };
		HANDLE out = CreateFileW ( wide ( log ).c_str (), GENERIC_WRITE, FILE_SHARE_READ, &inherited,
								   CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
		STARTUPINFOW start = {};
		start.cb = sizeof ( start );
		if ( out != INVALID_HANDLE_VALUE ) {
			start.dwFlags = STARTF_USESTDHANDLES;
			start.hStdOutput = start.hStdError = out;
		}
		std::wstring command = quoted ( program );
		for ( string const &argument : arguments ) command += L" " + quoted ( argument );

		SetEnvironmentVariableW ( L"MOD_LAUNCHER", L"1" );
		PROCESS_INFORMATION process = {};
		BOOL started = CreateProcessW ( wide ( program ).c_str (), &command [0], NULL, NULL, TRUE, 0, NULL, NULL, &start, &process );
		if ( out != INVALID_HANDLE_VALUE ) CloseHandle ( out );
		if ( !started ) return false;

		DWORD code = 1;
		WaitForSingleObject ( process.hProcess, INFINITE );
		GetExitCodeProcess ( process.hProcess, &code );
		CloseHandle ( process.hThread );
		CloseHandle ( process.hProcess );
		result = (int) code;
		return true;
	}

#else

	bool run ( string const &program, std::vector<string> const &arguments, string const &log, int &result )
	{
		std::vector<char *> list = { const_cast<char *> ( program.c_str () ) };
		for ( string const &argument : arguments ) list.push_back ( const_cast<char *> ( argument.c_str () ) );
		list.push_back ( NULL );

		setenv ( "MOD_LAUNCHER", "1", 1 );
		fflush ( NULL );
		pid_t child = fork ();
		if ( child < 0 ) return false;
		if ( child == 0 ) {
			int out = ::open ( log.c_str (), O_WRONLY | O_CREAT | O_TRUNC, 0644 );
			if ( out >= 0 ) {
				dup2 ( out, 1 );
				dup2 ( out, 2 );
			}
			execv ( program.c_str (), list.data () );
			_exit ( 127 );
		}
		int status = 0;
		while ( waitpid ( child, &status, 0 ) < 0 )
			if ( errno != EINTR ) return false;
		result = WIFEXITED ( status ) ? WEXITSTATUS ( status ) : 128 + WTERMSIG ( status );
		return true;
	}

#endif

	int start ( string const &folder, std::vector<string> const &arguments, bool check )
	{
#ifdef _WIN32
		string program = places::program_folder () + "reconnected-game.exe";
#else
		string program = places::program_folder () + "reconnected-game";
#endif
		string log = folder + "launcher.log";

		if ( !places::exists ( program ) ) {
			say ( "The game is missing:\n" + program, "error" );
			return WITHOUT_GAME;
		}
		if ( !places::exists ( places::package () ) ) {
			say ( "This file of the game is missing:\n" + places::package (), "error" );
			return WITHOUT_DATA;
		}
		if ( check ) return 0;

		// The game sends its errors into a log of its own as soon as it knows the folder
		string own = folder + "log";
		std::error_code error;
		auto before = fs::last_write_time ( fs::u8path ( own ), error );
		bool existed = !error;

		int code = 0;
		if ( !run ( program, arguments, log, code ) ) {
			say ( "The game could not be started:\n" + program, "error" );
			return WITHOUT_GAME;
		}
		if ( !code ) return 0;

		auto after = fs::last_write_time ( fs::u8path ( own ), error );
		string lines = !error && ( !existed || after != before ) ? last_lines ( own, 10 ) : "";
		if ( lines.empty () ) {
			lines = last_lines ( log, 10 );
			own = log;
		}
		char number [32];
		snprintf ( number, sizeof ( number ), code < 0 || code > 255 ? "0x%08X" : "%d", (unsigned) code );
		say ( string ( places::NAME ) + " ended with error " + string ( number ) + ".\n\n" + lines + "\nThe whole text is in " + own, "error" );
		return code;
	}

	int launch ( std::vector<string> const &given )
	{
		string uplink;
		std::vector<string> arguments;
		bool check = false;

		for ( size_t i = 0; i < given.size (); ++i ) {
			bool more = i + 1 < given.size ();
			if ( given [i] == "--console" ) console = true;
			else if ( given [i] == "--check" ) check = true;
			else if ( given [i] == "--uplink" && more ) uplink = given [++i];
			else if ( given [i] == "--" ) {
				arguments.assign ( given.begin () + i + 1, given.end () );
				break;
			}
#ifdef __APPLE__
			else if ( given [i].compare ( 0, 5, "-psn_" ) == 0 ) continue;	// from older Finders
#endif
			else {
				fprintf ( stderr, "Unknown or without its value: %s\n%s\n", given [i].c_str (), OPTIONS );
				return WRONG_OPTION;
			}
		}

		string folder = places::data_folder ();
		if ( int problem = find_uplink ( folder, uplink ) ) return problem;
		return start ( folder, arguments, check );
	}

}

#ifdef _WIN32

int main ()
{
	// A program with windows has no command line of its own, but may use the one it came from
	if ( !GetStdHandle ( STD_OUTPUT_HANDLE ) && AttachConsole ( ATTACH_PARENT_PROCESS ) ) {
		freopen ( "CONOUT$", "w", stdout );
		freopen ( "CONOUT$", "w", stderr );
	}
	SetConsoleOutputCP ( CP_UTF8 );

	int count = 0;
	wchar_t **list = CommandLineToArgvW ( GetCommandLineW (), &count );
	std::vector<string> given;
	for ( int i = 1; list && i < count; ++i ) given.push_back ( fs::path ( list [i] ).u8string () );
	LocalFree ( list );
	return launch ( given );
}

#else

int main ( int argc, char **argv )
{
	return launch ( std::vector<string> ( argv + 1, argv + argc ) );
}

#endif
