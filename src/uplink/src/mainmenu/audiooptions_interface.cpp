
#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>
#include <GL/glu.h>


#include <string>

#include "soundgarden.h"
#include "redshirt.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/opengl.h"
#include "app/opengl_interface.h"
#include "app/songs.h"
#include "app/serialise.h"

#include "options/options.h"

#include "mainmenu/mainmenu.h"
#include "mainmenu/audiooptions_interface.h"

#include "mmgr.h"


LList <char *> *AudioOptionsInterface::coreSongs = NULL;
DArray <char *> *AudioOptionsInterface::userSongs = NULL;
int AudioOptionsInterface::songcount = 0;


AudioOptionsInterface::AudioOptionsInterface ()
{
}

AudioOptionsInterface::~AudioOptionsInterface ()
{
}

void AudioOptionsInterface::ReturnToMainMenuClick ( EclButton *button )
{

	app->GetMainMenu ()->RunScreen ( MAINMENU_OPTIONS );

}

void AudioOptionsInterface::ChangeVolume ( EclButton *button )
{

	SgSetModVolume ( atoi ( button->caption ), true );
	app->GetOptions ()->SetOptionValue ( "sound_volume", SgGetModVolume () );

}

void AudioOptionsInterface::ToggleBoxDraw ( EclButton *button, bool highlighted, bool clicked )
{

	UplinkAssert (button);

	if ( button->caption [0] == '0' )
		imagebutton_draw ( button, false, false );

	else
		imagebutton_draw ( button, true, true );

}

void AudioOptionsInterface::ToggleBoxClick ( EclButton *button )
{

	UplinkAssert (button);

	// Get the button index
	int buttonindex;
	sscanf ( button->name, "%*s %d", &buttonindex );

	// Grab the appropriate button
	char name2 [64];
	UplinkSnprintf ( name2, sizeof ( name2 ), "sound_value %d", buttonindex );
	EclButton *button2 = EclGetButton ( name2 );
	UplinkAssert (button2);

	// Read the value from the button

	if ( button2->caption [0] == '0' ) 
		button2->SetCaption ( "1" );

	else
		button2->SetCaption ( "0" );

}

void AudioOptionsInterface::SetOptionTYPE ( char const *newtype )
{

	UplinkStrncpy ( optionTYPE, newtype, sizeof ( optionTYPE ) );

	//
	// Build a list of all options of this type
	//

	LList <Option *> *options = app->GetOptions ()->GetAllOptions ( newtype, false );

	//
	// Create Title
	//

	int screenw = app->GetOptions ()->GetOptionValue ("graphics_screenwidth");
	int screenh = app->GetOptions ()->GetOptionValue ("graphics_screenheight");

	char title [64];
	UplinkSnprintf ( title, sizeof ( title ), "%s options", optionTYPE );
	RegisterButton ( screenw - 210, screenh - 40, 200, 15, title, "Close this options screen", "sound_title" );
	EclRegisterButtonCallback ( "sound_title", ReturnToMainMenuClick );
	EclRegisterMovement ( "sound_title", screenw - 210, screenh - 100 - options->size () * 20, 500 );

	//
	// Create Each option name and text edit box
	//

	for ( size_t i = 0; i < options->size (); i++ ) {

		Option *option = options->get ( i );
		UplinkAssert (option);

		char name1 [64];
		char name2 [64];
		UplinkSnprintf ( name1, sizeof ( name1 ), "sound_option %lu", i );
		UplinkSnprintf ( name2, sizeof ( name2 ), "sound_value %lu", i );

		char *optionname = strchr ( option->name, '_' ) + 1;

		char value [8];
		UplinkSnprintf ( value, sizeof ( value ), "%d", option->value );

		RegisterButton ( screenw - 210, screenh - 40, 150, 15, optionname, option->tooltip, name1 );
		EclRegisterButtonCallbacks ( name1, button_draw, ToggleBoxClick, button_click, button_highlight );

		if ( option->yesorno ) {

			RegisterButton ( screenw - 60, screenh - 40, 15, 15, value, "click to Enable or Disable this option", name2 );
			button_assignbitmaps ( name2, "mainmenu/optionno.png", "mainmenu/optionyes.png", "mainmenu/optionyes.png" );
			EclRegisterButtonCallbacks ( name2, ToggleBoxDraw, ToggleBoxClick, button_click, button_highlight );

		}
		else if ( strcmp ( option->name, "sound_volume" ) == 0 ) {

			UplinkSnprintf ( value, sizeof ( value ), "%d", SgGetModVolume () );
			RegisterButton ( screenw - 60, screenh - 40, 50, 15, value, "enter the new value here", name2 );
			EclRegisterButtonCallbacks ( name2, textbutton_draw, ChangeVolume, button_click, button_highlight );
			EclMakeButtonEditable ( name2, EclButton::EDITABLE_NUMBER, 3 );

		}
		else {

			RegisterButton ( screenw - 60, screenh - 40, 50, 15, value, "enter the new value here", name2 );
			EclRegisterButtonCallbacks ( name2, textbutton_draw, NULL, button_click, button_highlight );
			EclMakeButtonEditable ( name2 );

		}

		int timems = (int) ( 500 * ((float) (i + 1) / (float) options->size ()) );

		EclRegisterMovement ( name1, screenw - 210, screenh - 90 - i * 20, timems );
		EclRegisterMovement ( name2, screenw - 60, screenh - 90 - i * 20, timems );

	}

	delete options;

	// 
	// Create "Apply" button
	//

	RegisterButton ( screenw - 210, screenh - 40, 145, 15, "Apply Changes", "Apply all changes", "sound_apply" );
	EclRegisterButtonCallback ( "sound_apply", ApplyClick );

}

void AudioOptionsInterface::ApplyClick ( EclButton *button )
{

	AudioOptionsInterface *thisint = (AudioOptionsInterface *) app->GetMainMenu ()->GetMenuScreen ();
	UplinkAssert (thisint);

	int index = 0;
	char name1 [64];
	UplinkSnprintf ( name1, sizeof ( name1 ), "sound_option %d", index );

	while ( EclGetButton ( name1 ) != NULL ) {

		// Look up the next option button

		char name2 [64];
		UplinkSnprintf ( name2, sizeof ( name2 ), "sound_value %d", index );

		EclButton *namebutton = EclGetButton ( name1 );
		EclButton *valuebutton = EclGetButton ( name2 );
		UplinkAssert (namebutton);
		UplinkAssert (valuebutton);

		// Extract the values

		char optionname [64];
		int newvalue;
		UplinkSnprintf ( optionname, sizeof ( optionname ), "%s_%s", thisint->optionTYPE, namebutton->caption );
		sscanf ( valuebutton->caption, "%d", &newvalue );

		// If they've changed, update them

		Option *thisoption = app->GetOptions ()->GetOption (optionname);

		if ( thisoption && thisoption->value != newvalue ) {

			if ( strcmp ( optionname, "sound_volume" ) == 0 )
				ChangeVolume ( valuebutton );

			else {

				thisint->ChangeOptionValue ( optionname, newvalue );

				SgStfu ( app->GetOptions ()->IsOptionEqualTo ( "sound_soundenabled", 0 ) );

				if ( strcmp ( "sound_musicenabled", optionname ) == 0 ) {

					if ( newvalue == 1 )	SgPlaylist_Play ("main");
					else					SgPlaylist_Stop ();

				}

			}

		}

		// Next button

		++index;
		UplinkSnprintf ( name1, sizeof ( name1 ), "sound_option %d", index );

	}

}

bool AudioOptionsInterface::ChangeOptionValue ( char const *option, int newvalue )
{

	app->GetOptions ()->SetOptionValue ( option, newvalue );

	return false;

}

static void Copy ( std::string const &text, char *&copy )
{

	copy = new char [text.size () + 1];
	strcpy ( copy, text.c_str () );

}

LList <char *> *AudioOptionsInterface::ListCoreSongs ()
{

	if ( !coreSongs ) {
		coreSongs = new LList <char *> ();
		std::vector <std::string> const files = Songs::Files ();
		for ( size_t i = 0; i < files.size (); ++i ) {
			char *name;
			Copy ( files [i], name );
			coreSongs->insert_back ( name );
		}
	}

	return coreSongs;

}

DArray <char *> *AudioOptionsInterface::ListUserSongs ()
{

	DArray <char *> *songs = new DArray <char *> ();

	std::vector <std::string> const files = Songs::UserFiles ();
	for ( size_t i = 0; i < files.size (); ++i ) {
		char *name;
		Copy ( files [i], name );
		songs->insert ( name );
	}

	return songs;

}

void AudioOptionsInterface::activeSongs ()
{

	LList <Option *> *options = app->GetOptions ()->GetAllOptions ( "playlist", false );

	for ( int i = 0; i < options->size (); i++ ) {

		Option *option = options->get ( i );
		UplinkAssert (option);

		if ( option->value != 0 && strncmp ( option->name, "playlist_", 9 ) == 0 && !Songs::File ( option->name + 9 ).empty () )
			songcount++;

	}

	delete options;

}

void AudioOptionsInterface::CreatePlaylistButtons ()
{

	int screenh = app->GetOptions ()->GetOptionValue ("graphics_screenheight");

	// Songs that come with the game

	RegisterButton ( 10, screenh - 40, 220, 15, "CORE SONGS", "CORE SONGS" );
	EclRegisterButtonCallbacks ( "CORE SONGS", button_draw, NULL, button_click, button_highlight );
	EclRegisterMovement ( "CORE SONGS", 10, 200, 500 );

	int ypos = 217;

	for ( size_t i = 0; i < coreSongs->size (); i++ ) {

		std::string const file = coreSongs->get ( i ), plain = Songs::Name ( file ), credit = Songs::Credit ( file );
		char const *songname = plain.c_str ();

		RegisterButton ( 10, screenh - 40, 200, 15, Songs::Title ( file ).c_str (), credit.c_str (), songname );
		EclRegisterButtonCallbacks ( songname, button_draw, SongToggleClick, button_click, button_highlight );
		EclRegisterMovement ( songname, 10, ypos, 500 );

		std::string togglename ( songname );
		togglename += " toggle";

		std::string optionname ( "playlist_" );
		optionname += songname;

		char const *enabled = ( app->GetOptions ()->GetOption ( optionname.c_str () ) && app->GetOptions ()->GetOptionValue ( optionname.c_str () ) ) ? "1" : "0";
		RegisterButton ( 215, screenh - 40, 15, 15, enabled, togglename.c_str () );
		button_assignbitmaps ( togglename.c_str (), "mainmenu/optionno.png", "mainmenu/optionyes.png", "mainmenu/optionyes.png" );
		EclRegisterButtonCallbacks ( togglename.c_str (), ToggleBoxDraw, SongToggleClick, button_click, button_highlight );
		EclRegisterMovement ( togglename.c_str (), 215, ypos, 500 );

		ypos += 17;

	}

	// Songs of the user

	RegisterButton ( 240, screenh - 40, 220, 15, "USER SONGS", "USER SONGS" );
	EclRegisterButtonCallbacks ( "USER SONGS", button_draw, NULL, button_click, button_highlight );
	EclRegisterMovement ( "USER SONGS", 240, 200, 500 );

	ypos = 217;

	for ( size_t i = 0; i < userSongs->size (); i++ ) {

		if ( !userSongs->valid ( i ) ) continue;

		char const *songname = userSongs->get ( i );

		std::string buttonname ( songname );
		buttonname += " (user)";

		RegisterButton ( 240, screenh - 40, 200, 15, buttonname.c_str (), buttonname.c_str () );
		EclRegisterButtonCallbacks ( buttonname.c_str (), button_draw, SongToggleClick, button_click, button_highlight );
		EclRegisterMovement ( buttonname.c_str (), 240, ypos, 500 );

		std::string togglename ( buttonname );
		togglename += " toggle";

		std::string optionname ( "playlist_" );
		optionname += songname;
		optionname += " (user)";

		char const *enabled = ( app->GetOptions ()->GetOption ( optionname.c_str () ) && app->GetOptions ()->GetOptionValue ( optionname.c_str () ) ) ? "1" : "0";
		RegisterButton ( 445, screenh - 40, 15, 15, enabled, togglename.c_str () );
		button_assignbitmaps ( togglename.c_str (), "mainmenu/optionno.png", "mainmenu/optionyes.png", "mainmenu/optionyes.png" );
		EclRegisterButtonCallbacks ( togglename.c_str (), ToggleBoxDraw, SongToggleClick, button_click, button_highlight );
		EclRegisterMovement ( togglename.c_str (), 445, ypos, 500 );

		ypos += 17;

	}

	// Presets

	RegisterButton ( 470, screenh - 40, 150, 15, "PRESETS", "PRESETS" );
	EclRegisterButtonCallbacks ( "PRESETS", button_draw, NULL, button_click, button_highlight );
	EclRegisterMovement ( "PRESETS", 470, 200, 500 );

	RegisterButton ( 470, screenh - 40, 150, 15, "All", "preset_all" );
	EclRegisterButtonCallbacks ( "preset_all", button_draw, SongPresetClick, button_click, button_highlight );
	EclRegisterMovement ( "preset_all", 470, 217, 500 );

	RegisterButton ( 470, screenh - 40, 150, 15, "Default", "preset_default" );
	EclRegisterButtonCallbacks ( "preset_default", button_draw, SongPresetClick, button_click, button_highlight );
	EclRegisterMovement ( "preset_default", 470, 234, 500 );

	RegisterButton ( 470, screenh - 40, 150, 15, "Classic", "preset_classic" );
	EclRegisterButtonCallbacks ( "preset_classic", button_draw, SongPresetClick, button_click, button_highlight );
	EclRegisterMovement ( "preset_classic", 470, 251, 500 );

	RegisterButton ( 470, screenh - 40, 150, 15, "The Mod", "preset_themod" );
	EclRegisterButtonCallbacks ( "preset_themod", button_draw, SongPresetClick, button_click, button_highlight );
	EclRegisterMovement ( "preset_themod", 470, 268, 500 );

}

void AudioOptionsInterface::SongToggleClick ( EclButton *button )
{

	// This is either the song or the box next to it

	char *songname = button->name;

	char *toggle = strstr ( songname, " toggle" );
	if ( toggle ) *toggle = '\0';

	int length = strlen ( songname );

	char *optionname = new char [length + sizeof ( "playlist_" ) + 1];
	sprintf ( optionname, "playlist_%s", songname );
	Option *opt = app->GetOptions ()->GetOption ( optionname );

	std::string const filename = Songs::File ( songname );

	EclButton *toggleButton;

	if ( toggle ) {

		*toggle = ' ';
		toggleButton = button;

	}
	else {

		char *togglename = new char [length + sizeof ( " toggle" ) + 1];
		sprintf ( togglename, "%s toggle", songname );
		toggleButton = EclGetButton ( togglename );
		delete [] togglename;

	}

	UplinkAssert (toggleButton);

	if ( toggleButton->caption [0] == '0' ) {

		toggleButton->SetCaption ( "1" );

		SgPlaylist_AddSong ( "main", filename.c_str (), false );
		if ( songcount == 0 ) SgPlaylist_Play ( "main" );
		songcount++;

		if ( opt )
			opt->SetValue ( songcount );
		else
			app->GetOptions ()->SetOptionValue ( optionname, songcount, "Toggles this song.", true, true );

	}
	else {

		toggleButton->SetCaption ( "0" );

		SgPlaylist_RemSong ( "main", filename.c_str () );

		UplinkAssert (opt);

		if ( opt->value < songcount ) {

			// The later songs move up

			LList <Option *> *options = app->GetOptions ()->GetAllOptions ( "playlist", false );

			for ( int i = options->size () - 1; i >= 0; i-- ) {

				Option *option = options->get ( i );
				UplinkAssert (option);

				if ( option->value > opt->value )
					option->SetValue ( --option->value );

			}

			delete options;

		}

		opt->SetValue ( 0 );
		songcount--;

	}

	delete [] optionname;

}

void AudioOptionsInterface::SongPresetClick ( EclButton *button )
{

	Options *options = app->GetOptions ();
	std::vector <std::string> songs;

	if ( strcmp ( "preset_all", button->name ) == 0 ) {

		songs = Songs::Names ( true, true );
		for ( size_t i = 0; i < userSongs->size (); ++i ) if ( userSongs->valid ( i ) ) songs.push_back ( std::string ( userSongs->get ( i ) ) + " (user)" );

	}
	else if ( strcmp ( "preset_default", button->name ) == 0 )		songs = Songs::Names ( true, true );
	else if ( strcmp ( "preset_classic", button->name ) == 0 )		songs = Songs::Names ( false, true );
	else if ( strcmp ( "preset_themod", button->name ) == 0 )		songs = Songs::Names ( true, false );
	else															UplinkAbort ( "Preset not implemented yet! How'd you get here?\n" );

	SgPlaylist_Stop ();

	// Switch everything off

	for ( size_t i = 0; i < coreSongs->size (); i++ ) {

		std::string const plain = Songs::Name ( coreSongs->get ( i ) );
		char const *songname = plain.c_str ();

		char optionname [512];
		UplinkSnprintf ( optionname, sizeof ( optionname ), "playlist_%s", songname );

		if ( options->GetOption ( optionname ) )
			options->SetOptionValue ( optionname, 0 );
		else
			options->SetOptionValue ( optionname, 0, "Toggles this song.", true, true );

		char buttonname [512];
		UplinkSnprintf ( buttonname, sizeof ( buttonname ), "%s toggle", songname );
		EclButton *butt = EclGetButton ( buttonname );
		UplinkAssert (butt);
		butt->SetCaption ( "0" );

		SgPlaylist_RemSong ( "main", coreSongs->get ( i ) );

	}

	for ( size_t i = 0; i < userSongs->size (); i++ ) {

		if ( userSongs->valid ( i ) ) {

			char *songname = userSongs->get ( i );

			char optionname [512];
			UplinkSnprintf ( optionname, sizeof ( optionname ), "playlist_%s (user)", songname );

			if ( options->GetOption ( optionname ) )
				options->SetOptionValue ( optionname, 0 );
			else
				options->SetOptionValue ( optionname, 0, "Toggles this song.", true, true );

			char buttonname [512];
			UplinkSnprintf ( buttonname, sizeof ( buttonname ), "%s (user) toggle", songname );
			EclButton *butt = EclGetButton ( buttonname );
			UplinkAssert (butt);
			butt->SetCaption ( "0" );

			SgPlaylist_RemSong ( "main", ( std::string ( "music/" ) + songname ).c_str () );

		}

	}

	// Switch the songs of the preset on

	songcount = 0;

	for ( size_t i = 0; i < songs.size (); i++ ) {

		// A song that is not in the archives has no button

		char buttonname [512];
		UplinkSnprintf ( buttonname, sizeof ( buttonname ), "%s toggle", songs [i].c_str () );
		EclButton *butt = EclGetButton ( buttonname );
		if ( !butt ) continue;
		butt->SetCaption ( "1" );

		songcount++;

		char optionname [512];
		UplinkSnprintf ( optionname, sizeof ( optionname ), "playlist_%s", songs [i].c_str () );
		options->SetOptionValue ( optionname, songcount, "Toggles this song.", true, true );

		SgPlaylist_AddSong ( "main", Songs::File ( songs [i] ).c_str (), false );

	}

	SgPlaylist_Play ( "main" );

}

void AudioOptionsInterface::Create ()
{

	if ( !IsVisible () ) {

		MainMenuScreen::Create ();

		int screenw = app->GetOptions ()->GetOptionValue ("graphics_screenwidth");
		int screenh = app->GetOptions ()->GetOptionValue ("graphics_screenheight");

		// Close button
		RegisterButton ( screenw - 60, screenh - 40, 50, 15, "Close", "Return to Options menu", "audio_return" );
		EclRegisterButtonCallback ( "audio_return", ReturnToMainMenuClick );

		SetOptionTYPE ( "sound" );

		ListCoreSongs ();
		userSongs = ListUserSongs ();

		if ( songcount == 0 ) activeSongs ();

		CreatePlaylistButtons ();

	}

}

void AudioOptionsInterface::Remove ()
{

	if ( IsVisible () ) {

		MainMenuScreen::Remove ();

		DeleteLListData ( coreSongs );
		delete coreSongs;
		coreSongs = NULL;

		DeleteDArrayData ( userSongs );
		delete userSongs;
		userSongs = NULL;

	}

}

void AudioOptionsInterface::Update ()
{
}

bool AudioOptionsInterface::IsVisible () const
{

	return ( EclGetButton ( "audio_return" ) != NULL );

}

int  AudioOptionsInterface::ScreenID () const
{

	return MAINMENU_AUDIOOPTIONS;

}
