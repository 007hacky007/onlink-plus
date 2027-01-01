#include "stdafx.h"

#include <ctype.h>
#include <string.h>

#include <algorithm>
#include <map>

#ifdef WIN32
#include "dirent.h"
#else
#include <dirent.h>
#endif

#include "soundgarden.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/file_utils.h"
#include "app/miscutils.h"
#include "app/resource.h"
#include "app/serialise.h"
#include "app/songs.h"

#include "options/options.h"

#include "mmgr.h"


static char const *const FOLDER = "music/";
static char const *const LIST = "main";
static char const *const OPTION = "playlist_";
static char const *const USER = " (user)";
static char const *const ENDINGS [] = { ".ogg", ".xm", ".uni", ".it", ".s3m", ".mod" };

// In the order of the list.  Without a title it is one of Uplink, which comes out of the player's copy

struct Song
{
	char const *name, *title, *artist, *licence, *address;
};

static Song const SONGS [] = {

	{ "nightmail",		"Night Mail",		"Uplink: Reconnected",	"", "" },
	{ "bluevalley" },
	{ "outbreak",		"Outbreak",			"Andreas Viklund",		"CC BY 4.0", "archive.org/details/andreas-viklund-retrospective-1996-2021" },
	{ "a94final" },
	{ "genertater",		"Genertater",		"OverCoat",				"CC BY 3.0", "archive.org/details/Overcoat-ACyberpunkAdventureEp" },
	{ "myst2" },
	{ "ambipur",		"AmbiPur",			"Prop",					"CC BY 3.0", "archive.org/details/jamendo-172745" },
	{ "mystique" },
	{ "laboratorious",	"Laboratorious",	"OverCoat",				"CC BY 3.0", "archive.org/details/Overcoat-ACyberpunkAdventureEp" },
	{ "serenity" },
	{ "swimmernation",	"Swimmer Nation",	"Prop",					"CC BY 3.0", "archive.org/details/jamendo-172745" },
	{ "symphonic" },
	{ "tira",			"Tira",				"Toni Keskitalo",		"CC BY 3.0", "archive.org/details/Anno_amini" },
	{ "listeningpost",	"Listening Post",	"Uplink: Reconnected",	"", "" }

};

static size_t const NUM_SONGS = sizeof ( SONGS ) / sizeof ( SONGS [0] );

// Songs of the versions before 1.4

static char const *const GONE [] = { "003", "clouds", "ingmae2", "myst3", "pink", "plugnfuk", "sas", "strange", "ultra" };

// ============================================================================
// Files


static bool EndsWith ( std::string const &text, std::string const &end )
{

	return text.size () > end.size () && text.compare ( text.size () - end.size (), end.size (), end ) == 0;

}

static bool IsSong ( std::string file )
{

	for ( size_t i = 0; i < file.size (); ++i ) file [i] = (char) tolower ( (unsigned char) file [i] );
	for ( size_t i = 0; i < sizeof ( ENDINGS ) / sizeof ( ENDINGS [0] ); ++i ) if ( EndsWith ( file, ENDINGS [i] ) ) return true;
	return false;

}

static bool IsUsers ( std::string const &file )							// "music/tira.ogg"
{

	return FileExists ( ( std::string ( app->GetApplicationSupportPath () ) + file ).c_str () );

}

static Song const *Find ( std::string const &name )
{

	for ( size_t i = 0; i < NUM_SONGS; ++i ) if ( name == SONGS [i].name ) return &(SONGS [i]);
	return NULL;

}

static bool IsGone ( std::string const &name )
{

	for ( size_t i = 0; i < sizeof ( GONE ) / sizeof ( GONE [0] ); ++i ) if ( name == GONE [i] ) return true;
	return false;

}

static bool Before ( std::string const &a, std::string const &b )
{

	Song const *first = Find ( Songs::Name ( a ) ), *second = Find ( Songs::Name ( b ) );
	if ( first && second ) return first < second;
	return first ? true : second ? false : a < b;

}

std::vector <std::string> Songs::Files ()
{

	std::vector <std::string> files;
	LList <char *> *mapped = app->resource.ListMappedFiles ( FOLDER, NULL );
	for ( size_t i = 0; i < mapped->size (); ++i ) {
		std::string const file = mapped->get (i);
		if ( file.compare ( 0, strlen ( FOLDER ), FOLDER ) == 0 && IsSong ( file ) && !IsGone ( Name ( file ) ) && !IsUsers ( file ) ) files.push_back ( file );
	}
	DeleteLListData ( mapped );
	delete mapped;

	// One with the name of ours in the folder of the player is that song, too

	for ( size_t i = 0; i < NUM_SONGS; ++i ) {
		bool found = false;
		for ( size_t j = 0; j < files.size (); ++j ) if ( Name ( files [j] ) == SONGS [i].name ) found = true;
		for ( size_t j = 0; j < sizeof ( ENDINGS ) / sizeof ( ENDINGS [0] ) && !found; ++j ) {
			std::string const file = std::string ( FOLDER ) + SONGS [i].name + ENDINGS [j];
			if ( ( found = IsUsers ( file ) ) ) files.push_back ( file );
		}
	}
	std::sort ( files.begin (), files.end (), Before );
	return files;

}

std::vector <std::string> Songs::UserFiles ()
{

	std::vector <std::string> files;
	DIR *folder = opendir ( ( std::string ( app->GetApplicationSupportPath () ) + "music" ).c_str () );
	if ( !folder ) return files;
	for ( struct dirent *entry = readdir ( folder ); entry; entry = readdir ( folder ) )
		if ( entry->d_name [0] != '.' && strlen ( entry->d_name ) < 100 && IsSong ( entry->d_name ) && !Find ( Name ( entry->d_name ) ) ) files.push_back ( entry->d_name );
	closedir ( folder );
	std::sort ( files.begin (), files.end () );
	return files;

}

std::vector <std::string> Songs::Names ( bool ours, bool uplinks )
{

	std::vector <std::string> names;
	for ( size_t i = 0; i < NUM_SONGS; ++i ) if ( SONGS [i].title ? ours : uplinks ) names.push_back ( SONGS [i].name );
	return names;

}

std::string Songs::File ( std::string const &name )
{

	if ( EndsWith ( name, USER ) ) {
		std::string const file = FOLDER + name.substr ( 0, name.size () - strlen ( USER ) );
		return IsSong ( file ) && IsUsers ( file ) ? file : "";
	}

	std::vector <std::string> const files = Files ();
	for ( size_t i = 0; i < files.size (); ++i ) if ( Name ( files [i] ) == name ) return files [i];
	return "";

}

std::string Songs::Name ( std::string const &file )
{

	std::string name = file;
	size_t const folder = name.find_last_of ( "/\\" );
	if ( folder != std::string::npos ) name.erase ( 0, folder + 1 );
	size_t const ending = name.rfind ( '.' );
	if ( ending != std::string::npos ) name.erase ( ending );
	return name;

}

// ============================================================================
// Whose they are


std::string Songs::Title ( std::string const &file )
{

	Song const *song = Find ( Name ( file ) );
	return song && song->title ? std::string ( song->title ) + " - " + song->artist : Name ( file );

}

std::string Songs::Credit ( std::string const &file )
{

	Song const *song = Find ( Name ( file ) );
	return song && song->title && *song->licence ? std::string ( song->artist ) + ", " + song->licence + ", " + song->address : "";

}

// ============================================================================
// Options and the list


static void Switch ( std::string const &name, int place )
{

	app->GetOptions ()->SetOptionValue ( ( OPTION + name ).c_str (), place, "Toggles this song.", true, true );

}

void Songs::TakeOver ()
{

	// Whoever heard songs that are gone gets the new ones for them.  Who wanted only those of Uplink keeps it that way

	Options *options = app->GetOptions ();
	bool known = false, heard = false;
	for ( size_t i = 0; i < NUM_SONGS; ++i ) if ( options->GetOption ( ( std::string ( OPTION ) + SONGS [i].name ).c_str () ) ) known = true;
	for ( size_t i = 0; i < sizeof ( GONE ) / sizeof ( GONE [0] ); ++i ) {
		Option *option = options->GetOption ( ( std::string ( OPTION ) + GONE [i] ).c_str () );
		if ( !option ) continue;
		known = true;
		if ( option->value ) heard = true;
		option->SetValue ( 0 );
	}
	if ( known && !heard ) return;
	for ( size_t i = 0; i < NUM_SONGS; ++i )
		if ( !options->GetOption ( ( std::string ( OPTION ) + SONGS [i].name ).c_str () ) ) Switch ( SONGS [i].name, (int) i + 1 );

}

void Songs::MakeList ()
{

	std::multimap <int, std::string> places;
	bool missing = false;
	LList <Option *> *options = app->GetOptions ()->GetAllOptions ( OPTION, false );
	for ( size_t i = 0; i < options->size (); ++i ) {
		Option *option = options->get (i);
		if ( !option || option->value <= 0 || strncmp ( option->name, OPTION, strlen ( OPTION ) ) != 0 ) continue;
		std::string const file = File ( option->name + strlen ( OPTION ) );
		if ( file.empty () )	missing = true;
		else					places.insert ( std::make_pair ( option->value, file ) );
	}
	delete options;

	// Nothing is left of what the player wanted to hear

	if ( places.empty () && missing )
		for ( size_t i = 0; i < NUM_SONGS; ++i ) {
			Switch ( SONGS [i].name, (int) i + 1 );
			std::string const file = File ( SONGS [i].name );
			if ( !file.empty () ) places.insert ( std::make_pair ( (int) i + 1, file ) );
		}

	for ( std::multimap <int, std::string>::const_iterator song = places.begin (); song != places.end (); ++song ) SgPlaylist_AddSong ( LIST, song->second.c_str (), false );

}
