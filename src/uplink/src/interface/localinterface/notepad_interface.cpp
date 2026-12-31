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

#include "world/world.h"
#include "game/diary.h"
#include "world/player.h"
#include "world/message.h"
#include "world/note.h"
#include "world/computer/gateway.h"

#include "interface/scrollbox.h"
#include "interface/taskmanager/taskmanager.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/hud_interface.h"
#include "interface/localinterface/notepad_interface.h"

#include "mmgr.h"

// ============================================================================

Note *NotepadInterface::m = NULL;
bool NotepadInterface::changed = false;
int  NotepadInterface::screenindex = -2;


NotepadInterface::NotepadInterface ()
{

	m = new Note ();
	changed = false;
	screenindex = -2;

}

NotepadInterface::~NotepadInterface ()
{

	// An old note still belongs to the player

	if ( screenindex == -1 ) {

		if ( m ) delete m;
		m = NULL;

	}

}

void NotepadInterface::TitleClick ( EclButton *button )
{

	game->GetInterface ()->GetLocalInterface ()->RunScreen ( SCREEN_NONE );

}

void NotepadInterface::DeleteClick ( EclButton *button )
{

	NotepadInterface *thisint = (NotepadInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisint);
	UplinkAssert (thisint->m);

	// The first click only asks

	if ( strcmp ( button->caption, "Delete" ) == 0 ) {
		button->SetCaption ( "! DELETE !" );
		return;
	}

	Note *note = game->GetWorld ()->GetPlayer ()->notes.get ( screenindex );

	if ( thisint->m == note ) {

		thisint->m = NULL;
		game->GetWorld ()->GetPlayer ()->RemoveNote ( screenindex );

	}

	TitleClick ( button );

}

void NotepadInterface::SendClick ( EclButton *button )
{

	UplinkAssert (m);

	if ( EclGetButton ( "notepad_body box" )->caption [0] == '\0' ) return;

	m->SetTitle ( EclGetButton ( "notepad_name" )->caption );
	m->SetBody ( EclGetButton ( "notepad_body box" )->caption );
	Diary::Write ( "note", std::string ( m->GetTitle () ) + ": " + m->GetBody () );
	game->GetWorld ()->GetPlayer ()->GiveNote ( m );

	m = new Note ();
	changed = true;
	game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ()->Update ();

}

void NotepadInterface::DetachClick ( EclButton *button )
{

	UplinkAssert (m);

	game->GetInterface ()->GetLocalInterface ()->GetHUD ()->LockNote ( screenindex );
	game->GetInterface ()->GetLocalInterface ()->RunScreen ( SCREEN_NONE );
	game->GetInterface ()->GetTaskManager ()->RunSoftware ( "Note_Viewer", (float) screenindex );

}

void NotepadInterface::SetNote ( int newindex )
{

	screenindex = newindex;

	if ( newindex == -1 )
		m->SetBody ( game->GetWorld ()->GetPlayer ()->GetNoteData () );
	else
		m = game->GetWorld ()->GetPlayer ()->notes.get ( screenindex );

	UplinkAssert (m);

}

void NotepadInterface::ClearClick ( EclButton *button )
{

	EclGetButton ( "notepad_name" )->SetCaption ( "" );
	EclGetButton ( "notepad_body box" )->SetCaption ( "" );

}

void NotepadInterface::Create ()
{

	if ( !IsVisible () ) {

		int height = screenh - ( paneltop + 88 );
		int bodybottom = height - 90;

		CreateBackground ( screenw - panelwidth - 3, paneltop, panelwidth, height + 41 );

		EclRegisterButton ( screenw - panelwidth, paneltop + 3, panelwidth - 7, 15, "NOTEPAD", "Remove the notepad", "notepad_title" );
		EclRegisterButtonCallback ( "notepad_title", TitleClick );

		if ( screenindex == -1 ) {

			EclRegisterButton ( screenw - panelwidth, paneltop + 23, 50, 32, "Title", "notepad_tname" );
			EclRegisterButtonCallbacks ( "notepad_tname", textbox_draw, NULL, NULL, NULL );
			EclRegisterButton ( screenw - panelwidth + 52, paneltop + 23, panelwidth - 59, 32, "", "Enter title here", "notepad_name" );
			EclRegisterButtonCallbacks ( "notepad_name", textbox_draw, NULL, NULL, button_highlight );
			EclMakeButtonEditable ( "notepad_name" );

		}
		else {

			EclRegisterButton ( screenw - panelwidth, paneltop + 23, panelwidth - 7, 30, m->GetTitle (), "notepad_name" );
			EclRegisterButtonCallbacks ( "notepad_name", textbox_draw, NULL, NULL, NULL );

		}

		create_stextbox ( screenw - panelwidth, paneltop + 58, panelwidth - 7, height - 40, m->GetBody (), "notepad_body" );
		EclRegisterButtonCallbacks ( "notepad_body box", draw_stextbox, NULL, NULL, button_highlight );

		// Three buttons below, one of them in the middle

		int width = ( panelwidth - 11 ) / 3;
		int left = screenw - panelwidth;
		int right = screenw - 7 - width;
		int middle = left + width + ( right - ( left + width ) - width ) / 2;
		int y = paneltop + 113 + bodybottom;

		if ( screenindex == -1 ) {

			EclRegisterButton ( left, y, width, 15, "Post", "Send to the HUD", "notepad_send" );
			EclRegisterButton ( middle, y, width, 15, "Clear", "Clear this screen", "notepad_clear" );
			EclRegisterButtonCallback ( "notepad_send", SendClick );
			EclRegisterButtonCallback ( "notepad_clear", ClearClick );

		}
		else {

			EclRegisterButton ( left, y, width, 15, "Detach", "Detach this note", "notepad_send" );
			EclRegisterButton ( middle, y, width, 15, "Delete", "Delete this note", "notepad_clear" );
			EclRegisterButtonCallback ( "notepad_send", DetachClick );
			EclRegisterButtonCallback ( "notepad_clear", DeleteClick );

		}

		EclRegisterButton ( right, y, width, 15, "Close", "Close the notepad", "notepad_close" );
		EclRegisterButtonCallback ( "notepad_close", TitleClick );

		EclMakeButtonEditable ( "notepad_body box", EclButton::EDITABLE_LINES );

		changed = true;

	}

}

void NotepadInterface::Remove ()
{

	if ( IsVisible () ) {

		if ( m ) {
			if ( screenindex == -1 )
				game->GetWorld ()->GetPlayer ()->SetNoteData ( EclGetButton ( "notepad_body box" )->caption );
			else
				m->SetBody ( EclGetButton ( "notepad_body box" )->caption );
		}

		LocalInterfaceScreen::Remove ();

		EclRemoveButton ( "notepad_title" );
		EclRemoveButton ( "notepad_tname" );
		EclRemoveButton ( "notepad_name" );
		remove_stextbox ( "notepad_body" );
		EclRemoveButton ( "notepad_close" );
		EclRemoveButton ( "notepad_clear" );
		EclRemoveButton ( "notepad_send" );

	}

}

void NotepadInterface::Update ()
{

	if ( EclGetButton ( "notepad_body box" )->dirty ) update_stextbox ( "notepad_body" );

	if ( changed && IsVisible () ) {

		UplinkAssert (m);
		changed = false;

	}

}

bool NotepadInterface::IsVisible () const
{

	return ( EclGetButton ( "notepad_title" ) != NULL );

}

int NotepadInterface::ScreenID () const
{

	return SCREEN_NOTEPAD;

}
