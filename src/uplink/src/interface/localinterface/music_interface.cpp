#ifdef WIN32
#include <windows.h>
#endif

#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <string>

#include <GL/gl.h>

#include "eclipse.h"
#include "gucci.h"
#include "soundgarden.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"

#include "options/options.h"

#include "interface/interface.h"
#include "interface/scrollbox.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/music_interface.h"

#include "mmgr.h"

static char const *const PLAYLIST = "main";
static int const ROW = 17;
static int const VOLUMESTEPS = 10;

int MusicInterface::baseoffset = 0;


MusicInterface::MusicInterface ()
{

	lastupdate = 0;

}

MusicInterface::~MusicInterface ()
{
}

int MusicInterface::NumRows ()
{

	return std::max ( 1, ( screenh - ( paneltop + 200 ) ) / ROW );

}

// "music/clouds.uni" is "clouds"

static std::string Title ( char const *song )
{

	std::string title = song;
	size_t const folder = title.rfind ( '/' );
	if ( folder != std::string::npos ) title.erase ( 0, folder + 1 );
	size_t const ending = title.rfind ( '.' );
	if ( ending != std::string::npos ) title.erase ( ending );
	return title;

}

void MusicInterface::TitleClick ( EclButton *button )
{

	game->GetInterface ()->GetLocalInterface ()->RunScreen ( SCREEN_NONE );

}

void MusicInterface::SongDraw ( EclButton *button, bool highlighted, bool clicked )
{

	UplinkAssert ( button );

	int index = 0;
	sscanf ( button->name, "%*s %d", &index );
	char const *song = SgPlaylist_GetSong ( PLAYLIST, index + baseoffset );
	char const *current = SgPlaylist_CurrentSong ();

	// The one that plays is grey, like the account in use

	if ( song && current && strcmp ( song, current ) == 0 ) {
		glBegin ( GL_QUADS );
			glColor4f ( 0.6f, 0.6f, 0.6f, ALPHA );		glVertex2i ( button->x, button->y );
			glColor4f ( 0.4f, 0.4f, 0.4f, ALPHA );		glVertex2i ( button->x + button->width, button->y );
			glColor4f ( 0.6f, 0.6f, 0.6f, ALPHA );		glVertex2i ( button->x + button->width, button->y + button->height );
			glColor4f ( 0.4f, 0.4f, 0.4f, ALPHA );		glVertex2i ( button->x, button->y + button->height );
		glEnd ();
	}
	else
		clear_draw ( button->x, button->y, button->width, button->height );

	int const screenheight = app->GetOptions ()->GetOptionValue ( "graphics_screenheight" );
	glScissor ( button->x, screenheight - ( button->y + button->height ), button->width, button->height );
	glEnable ( GL_SCISSOR_TEST );
	text_draw ( button, highlighted, clicked );
	glDisable ( GL_SCISSOR_TEST );

	if ( highlighted || clicked ) {
		glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );
		border_draw ( button );
	}

}

void MusicInterface::SongClick ( EclButton *button )
{

	int index = 0;
	sscanf ( button->name, "%*s %d", &index );
	char const *song = SgPlaylist_GetSong ( PLAYLIST, index + baseoffset );
	if ( song ) SgPlaylist_PlaySong ( song );
	Refresh ();

}

// After "Stop" there is no playlist in use, so both start it again

void MusicInterface::PreviousClick ( EclButton *button )
{

	if ( SgPlaylist_CurrentSong () ) SgPlaylist_PreviousSong ();
	else SgPlaylist_Play ( PLAYLIST );
	Refresh ();

}

void MusicInterface::NextClick ( EclButton *button )
{

	if ( SgPlaylist_CurrentSong () ) SgPlaylist_NextSong ();
	else SgPlaylist_Play ( PLAYLIST );
	Refresh ();

}

void MusicInterface::StopClick ( EclButton *button )
{

	SgPlaylist_Stop ();
	Refresh ();

}

void MusicInterface::VolumeDraw ( EclButton *button, bool highlighted, bool clicked )
{

	int volume = 0;
	sscanf ( button->name, "%*s %d", &volume );
	bool const on = SgGetModVolume () >= volume && SgGetModVolume () > 0;

	clear_draw ( button->x, button->y, button->width, button->height );

	glBegin ( GL_QUADS );
		glColor4f ( 0.2f, on ? 0.6f : 0.2f, on ? 0.9f : 0.3f, ALPHA );
		int const height = 3 + ( button->height - 3 ) * volume / 100;
		glVertex2i ( button->x, button->y + button->height - height );
		glVertex2i ( button->x + button->width, button->y + button->height - height );
		glVertex2i ( button->x + button->width, button->y + button->height );
		glVertex2i ( button->x, button->y + button->height );
	glEnd ();

	if ( highlighted || clicked ) {
		glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );
		border_draw ( button );
	}

}

void MusicInterface::VolumeClick ( EclButton *button )
{

	// The same as in the options of the main menu

	int volume = 0;
	sscanf ( button->name, "%*s %d", &volume );
	SgSetModVolume ( volume, true );
	app->GetOptions ()->SetOptionValue ( "sound_volume", volume );
	Refresh ();

}

void MusicInterface::ScrollChange ( char const *scrollname, int newindex )
{

	baseoffset = newindex;
	Refresh ();

}

void MusicInterface::Refresh ()
{

	int const numsongs = SgPlaylist_NumSongs ( PLAYLIST );

	for ( int i = 0; ; ++i ) {
		char name [32];
		UplinkSnprintf ( name, sizeof ( name ), "music_song %d", i );
		EclButton *button = EclGetButton ( name );
		if ( !button ) break;
		button->SetCaption ( i + baseoffset < numsongs ? Title ( SgPlaylist_GetSong ( PLAYLIST, i + baseoffset ) ).c_str () : "" );
		EclDirtyButton ( name );
	}

	for ( int i = 0; i <= VOLUMESTEPS; ++i ) {
		char name [32];
		UplinkSnprintf ( name, sizeof ( name ), "music_volume %d", i * 100 / VOLUMESTEPS );
		EclDirtyButton ( name );
	}

	char const *current = SgPlaylist_CurrentSong ();
	std::string const now = current ? "Now playing: " + Title ( current ) : "No music is playing";
	EclButton *playing = EclGetButton ( "music_playing" );
	if ( playing && now != playing->caption ) playing->SetCaption ( now.c_str () );

	char volume [32];
	UplinkSnprintf ( volume, sizeof ( volume ), "Volume: %d", SgGetModVolume () );
	EclButton *text = EclGetButton ( "music_volumetext" );
	if ( text && strcmp ( text->caption, volume ) != 0 ) text->SetCaption ( volume );

}

void MusicInterface::Create ()
{

	if ( IsVisible () ) return;

	LocalInterfaceScreen::Create ();

	int const x = screenw - panelwidth;
	int const width = panelwidth - 7;
	int y = paneltop + 3;

	EclRegisterButton ( x, y, width, 15, "MUSIC LIST", "Remove the music list", "music_title" );
	EclRegisterButtonCallback ( "music_title", TitleClick );
	y += 25;

	EclRegisterButton ( x, y, width, 15, "", "", "music_playing" );
	EclRegisterButtonCallbacks ( "music_playing", text_draw, NULL, NULL, NULL );
	y += 20;

	int const third = ( width - 10 ) / 3;
	EclRegisterButton ( x, y, third, 15, "Previous", "Play the song before this one", "music_previous" );
	EclRegisterButtonCallback ( "music_previous", PreviousClick );
	EclRegisterButton ( x + third + 5, y, third, 15, "Stop", "Stop the music", "music_stop" );
	EclRegisterButtonCallback ( "music_stop", StopClick );
	EclRegisterButton ( x + 2 * ( third + 5 ), y, third, 15, "Next", "Play the next song", "music_next" );
	EclRegisterButtonCallback ( "music_next", NextClick );
	y += 25;

	EclRegisterButton ( x, y, 80, 15, "", "", "music_volumetext" );
	EclRegisterButtonCallbacks ( "music_volumetext", text_draw, NULL, NULL, NULL );
	int const step = ( width - 85 ) / ( VOLUMESTEPS + 1 );
	for ( int i = 0; i <= VOLUMESTEPS; ++i ) {
		char name [32];
		UplinkSnprintf ( name, sizeof ( name ), "music_volume %d", i * 100 / VOLUMESTEPS );
		EclRegisterButton ( x + 85 + i * step, y, step - 2, 15, "", i ? "Change the volume of the music" : "Turn the music down completely", name );
		EclRegisterButtonCallbacks ( name, VolumeDraw, VolumeClick, button_click, button_highlight );
	}
	y += 25;

	int const numsongs = SgPlaylist_NumSongs ( PLAYLIST );
	int const rows = std::min ( numsongs, NumRows () );
	baseoffset = 0;

	for ( int i = 0; i < rows; ++i ) {
		char name [32];
		UplinkSnprintf ( name, sizeof ( name ), "music_song %d", i );
		EclRegisterButton ( x, y + i * ROW, width - 20, ROW - 2, "", "Play this song", name );
		EclRegisterButtonCallbacks ( name, SongDraw, SongClick, button_click, button_highlight );
	}

	if ( numsongs > rows )
		ScrollBox::CreateScrollBox ( "music_scroll", x + width - 15, y, 15, rows * ROW - 2, numsongs, rows, 0, ScrollChange );

	Refresh ();

}

void MusicInterface::Remove ()
{

	if ( !IsVisible () ) return;

	LocalInterfaceScreen::Remove ();

	char const *const names [] = { "music_title", "music_playing", "music_previous", "music_stop", "music_next", "music_volumetext" };
	for ( size_t i = 0; i < sizeof ( names ) / sizeof ( names [0] ); ++i ) EclRemoveButton ( names [i] );

	for ( int i = 0; i <= VOLUMESTEPS; ++i ) {
		char name [32];
		UplinkSnprintf ( name, sizeof ( name ), "music_volume %d", i * 100 / VOLUMESTEPS );
		EclRemoveButton ( name );
	}

	for ( int i = 0; ; ++i ) {
		char name [32];
		UplinkSnprintf ( name, sizeof ( name ), "music_song %d", i );
		if ( !EclGetButton ( name ) ) break;
		EclRemoveButton ( name );
	}

	if ( ScrollBox::GetScrollBox ( "music_scroll" ) ) ScrollBox::RemoveScrollBox ( "music_scroll" );

}

void MusicInterface::Update ()
{

	// A song can end while the player looks

	if ( time ( NULL ) <= lastupdate ) return;
	lastupdate = time ( NULL );
	if ( IsVisible () ) Refresh ();

}

bool MusicInterface::IsVisible () const
{

	return EclGetButton ( "music_title" ) != NULL;

}

int MusicInterface::ScreenID () const
{

	return SCREEN_MUSIC;

}
