#include <time.h>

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

#include "world/world.h"
#include "world/player.h"
#include "world/message.h"
#include "world/note.h"
#include "world/computer/gateway.h"

#include "interface/interface.h"
#include "interface/scrollbox.h"
#include "interface/taskmanager/taskmanager.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/hud_interface.h"
#include "interface/localinterface/inbox_interface.h"

#include "mmgr.h"

// ============================================================================

int InboxInterface::baseoffset = 0;
int InboxInterface::previousupdate = 0;
int InboxInterface::oldsize = 0;


inline int InboxInterface::NumRows ()
{

	return ( screenh - ( paneltop + 100 ) - 19 ) / 30 + 2;

}

InboxInterface::InboxInterface ()
{
}

InboxInterface::~InboxInterface ()
{
}

void InboxInterface::TitleClick ( EclButton *button )
{

	game->GetInterface ()->GetLocalInterface ()->RunScreen ( SCREEN_NONE );

}

void InboxInterface::MailDraw ( EclButton *button, bool highlighted, bool clicked )
{

	LList <Message *> &messages = game->GetWorld ()->GetPlayer ()->messages;

	size_t index;
	sscanf ( button->name, "%*s %lu", &index );
	index = messages.size () - 1 - index - baseoffset;

	if ( index < messages.size () ) {

		Message *e = messages.get ( index );
		UplinkAssert (e);

		button_draw ( button, highlighted, clicked );

		int screenheight = app->GetOptions ()->GetOptionValue ( "graphics_screenheight" );
		glScissor ( button->x, screenheight - ( button->y + button->height ), button->width, button->height );
		glEnable ( GL_SCISSOR_TEST );

		GciDrawText ( button->x + 5, button->y + 12, e->date.GetLongString (), HELVETICA_10 );
		GciDrawText ( button->x + 5, button->y + 24, e->GetSubject (), HELVETICA_10 );

		glDisable ( GL_SCISSOR_TEST );

	}

}

void InboxInterface::MailClick ( EclButton *button )
{

	Player *player = game->GetWorld ()->GetPlayer ();

	size_t index;
	sscanf ( button->name, "%*s %lu", &index );
	index = player->messages.size () - 1 - index - baseoffset;

	if ( index < player->messages.size () )
		game->GetInterface ()->GetLocalInterface ()->RunScreen ( SCREEN_EMAIL, (int) index );

}

void InboxInterface::DeleteMailDraw ( EclButton *button, bool highlighted, bool clicked )
{

	size_t index;
	sscanf ( button->name, "%*s %lu", &index );
	index += baseoffset;

	if ( index < game->GetWorld ()->GetPlayer ()->messages.size () )
		imagebutton_draw ( button, highlighted, clicked );

}

void InboxInterface::DeleteMailClick ( EclButton *button )
{

	Player *player = game->GetWorld ()->GetPlayer ();

	size_t index;
	sscanf ( button->name, "%*s %lu", &index );
	index = player->messages.size () - ( index + baseoffset ) - 1;

	if ( index >= player->messages.size () ) return;

	game->GetWorld ()->GetPlayer ()->RemoveMessage ( (int) index );

}

void InboxInterface::FullDetailsCloseClick ( EclButton *button )
{

	EclRemoveButton ( "inbox_fulldate" );
	remove_stextbox ( "inbox_fulldetails" );

}

void InboxInterface::ScrollChange ( char const *scrollname, int newindex )
{

	baseoffset = newindex;

	int numrows = NumRows ();

	for ( int i = 0; i < numrows; ++i ) {

		char name [64];
		UplinkSnprintf ( name, sizeof ( name ), "todo_message %d", i );
		EclDirtyButton ( name );

	}

}

void InboxInterface::Create ()
{

	if ( !IsVisible () ) {

		oldsize = (int) game->GetWorld ()->GetPlayer ()->messages.size ();
		int numrows = NumRows ();

		EclRegisterButton ( screenw - panelwidth - 3, paneltop, panelwidth, 15, "MAILBOX", "Remove the screen", "inbox_title" );
		EclRegisterButtonCallback ( "inbox_title", TitleClick );

		for ( int i = 0; i < numrows; ++i ) {

			char name [32];
			UplinkSnprintf ( name, sizeof ( name ), "inbox_message %d", i );
			EclRegisterButton ( screenw - panelwidth - 3, paneltop + 20 + i * 30, panelwidth - 20, 28, "", "Click to read this email", name );
			EclRegisterButtonCallbacks ( name, MailDraw, MailClick, button_click, button_highlight );

			char deletename [64];
			UplinkSnprintf ( deletename, sizeof ( deletename ), "inbox_delete %d", i );
			EclRegisterButton ( screenw - 38, paneltop + 20 + i * 30, 13, 13, " ", "Click to delete this email", deletename );
			button_assignbitmaps ( deletename, "close.png", "close_h.png", "close_c.png" );
			EclRegisterButtonCallbacks ( deletename, DeleteMailDraw, DeleteMailClick, button_click, button_highlight );

		}

		ScrollBox::CreateScrollBox ( "inbox_scroll", screenw - 20, paneltop + 20, 15, numrows * 30, oldsize, numrows, 0, ScrollChange );

	}

}

void InboxInterface::Remove ()
{

	if ( IsVisible () ) {

		EclRemoveButton ( "inbox_title" );

		int numrows = NumRows ();

		for ( int i = 0; i < numrows; ++i ) {

			char name [64];
			UplinkSnprintf ( name, sizeof ( name ), "inbox_message %d", i );
			EclRemoveButton ( name );

			char deletename [32];
			UplinkSnprintf ( deletename, sizeof ( deletename ), "inbox_delete %d", i );
			EclRemoveButton ( deletename );

		}

		ScrollBox::RemoveScrollBox ( "inbox_scroll" );

	}

}

void InboxInterface::Update ()
{

	if ( time ( NULL ) > previousupdate + 1 ) {

		int size = (int) game->GetWorld ()->GetPlayer ()->messages.size ();

		if ( size != oldsize )
			ScrollBox::GetScrollBox ( "inbox_scroll" )->SetNumItems ( size );

		oldsize = size;

		int numrows = NumRows ();

		for ( int i = 0; i < numrows; ++i ) {

			char name [64];
			UplinkSnprintf ( name, sizeof ( name ), "inbox_message %d", i );
			EclDirtyButton ( name );

		}

	}

}

bool InboxInterface::IsVisible () const
{

	return ( EclGetButton ( "inbox_title" ) != NULL );

}

int InboxInterface::ScreenID () const
{

	return SCREEN_INBOX;

}
