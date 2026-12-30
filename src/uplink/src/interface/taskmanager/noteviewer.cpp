#include <stdio.h>
#include <string.h>

#include <GL/gl.h>

#include "eclipse.h"
#include "gucci.h"
#include "vanbakel.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "options/options.h"

#include "game/game.h"

#include "interface/interface.h"
#include "interface/scrollbox.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/hud_interface.h"
#include "interface/taskmanager/taskmanager.h"
#include "interface/taskmanager/noteviewer.h"

#include "world/world.h"
#include "world/player.h"
#include "world/note.h"

#include "mmgr.h"


NoteViewer::NoteViewer ()
{
}

NoteViewer::~NoteViewer ()
{
}

void NoteViewer::SetTarget ( UplinkObject *uo, char const *uos, int uoi )
{
}

void NoteViewer::DrawDetails ( EclButton *button, bool highlighted, bool clicked )
{

	UplinkAssert (button);

	int screenheight = app->GetOptions ()->GetOptionValue ( "graphics_screenheight" );
	glScissor ( button->x, screenheight - ( button->y + button->height ), button->width, button->height );
	glEnable ( GL_SCISSOR_TEST );

	char basename [128];
	sscanf ( button->name, "%127s", basename );
	ScrollBox *scroll = ScrollBox::GetScrollBox ( basename );
	if ( !scroll ) return;
	size_t offset = scroll->currentIndex;

	glBegin ( GL_QUADS );
		SetColour ( "PanelBackgroundA" );
		glVertex2i ( button->x, button->y + button->height );
		SetColour ( "PanelBackgroundB" );
		glVertex2i ( button->x, button->y );
		SetColour ( "PanelBackgroundA" );
		glVertex2i ( button->x + button->width, button->y );
		SetColour ( "PanelBackgroundB" );
		glVertex2i ( button->x + button->width, button->y + button->height );
	glEnd ();

	SetColour ( "PanelBorder" );
	border_draw ( button );

	size_t rows = ( button->height - 10 ) / 15;
	SetColour ( "DefaultText" );

	LList <char *> *lines = wordwraptext ( button->caption, button->width );

	if ( lines ) {

		for ( size_t i = offset; i < lines->size (); ++i ) {

			if ( i > rows + offset ) break;

			int x = button->x + 10;
			int y = (int) ( button->y + 10 + ( i - offset ) * 15 );
			GciDrawText ( x, y, lines->get (i), 5 );

		}

		// All lines are parts of one text

		if ( lines->valid (0) && lines->get (0) ) delete [] lines->get (0);
		delete lines;

	}

	glDisable ( GL_SCISSOR_TEST );

}

void NoteViewer::MoveTo ( int x, int y, int time_ms )
{

	int pid = SvbLookupPID ( this );
	char bname [128];
	char bclose [64];
	char btitle [64];

	UplinkSnprintf ( bname, sizeof ( bname ), "noteviewer_%d", pid );
	EclRegisterMovement ( bname, x, y, time_ms );
	ScrollBox::GetScrollBox ( bname )->MoveTo ( x + 250, y, time_ms );

	UplinkSnprintf ( bname, sizeof ( bname ), "noteviewer_%d box", pid );
	EclRegisterMovement ( bname, x, y, time_ms );

	UplinkSnprintf ( bclose, sizeof ( bclose ), "noteviewer_close %d", pid );
	EclRegisterMovement ( bclose, x + 251, y - 14, time_ms );

	UplinkSnprintf ( btitle, sizeof ( btitle ), "noteviewer_title %d", pid );
	EclRegisterMovement ( btitle, x, y - 14, time_ms );

}

void NoteViewer::CreateInterface ()
{

	if ( !IsInterfaceVisible () ) {

		int pid = SvbLookupPID ( this );
		char bname [32];
		UplinkSnprintf ( bname, sizeof ( bname ), "noteviewer_%d", pid );

		note = game->GetWorld ()->GetPlayer ()->notes.get ( (size_t) version );

		create_stextbox ( 100, 100, 263, 150, note->GetBody (), bname );
		EclRegisterButtonCallbacks ( bname, draw_stextbox, NULL, NULL, button_highlight );

		UplinkSnprintf ( bname, sizeof ( bname ), "noteviewer_%d box", pid );
		EclRegisterButtonCallbacks ( bname, draw_stextbox, NULL, NULL, button_highlight );
		EclMakeButtonEditable ( bname, EclButton::EDITABLE_LINES );

		char btitle [64];
		UplinkSnprintf ( btitle, sizeof ( btitle ), "noteviewer_title %d", pid );
		EclRegisterButton ( 100, 87, 250, 13, note->GetTitle (), "Click to move this tool", btitle );
		EclRegisterButtonCallback ( btitle, TitleClick );

		char bclose [64];
		UplinkSnprintf ( bclose, sizeof ( bclose ), "noteviewer_close %d", pid );
		EclRegisterButton ( 351, 86, 13, 13, "X", "Close this note", bclose );
		button_assignbitmaps ( bclose, "close.png", "close_h.png", "close_c.png" );
		EclRegisterButtonCallback ( bclose, CloseClick );

	}

}

void NoteViewer::RemoveInterface ()
{

	if ( IsInterfaceVisible () ) {

		int pid = SvbLookupPID ( this );
		char bname [128];
		UplinkSnprintf ( bname, sizeof ( bname ), "noteviewer_%d box", pid );
		note->SetBody ( EclGetButton ( bname )->caption );

		HUDInterface *hud = game->GetInterface ()->GetLocalInterface ()->GetHUD ();

		int index = 0;
		while ( game->GetWorld ()->GetPlayer ()->notes.get ( index ) != note ) ++index;
		hud->UnlockNote ( index );

		UplinkSnprintf ( bname, sizeof ( bname ), "noteviewer_%d", pid );
		remove_stextbox ( bname );

		char bclose [64];
		UplinkSnprintf ( bclose, sizeof ( bclose ), "noteviewer_close %d", pid );
		EclRemoveButton ( bclose );

		char btitle [64];
		UplinkSnprintf ( btitle, sizeof ( btitle ), "noteviewer_title %d", pid );
		EclRemoveButton ( btitle );

	}

}

void NoteViewer::ShowInterface ()
{

	if ( !IsInterfaceVisible () ) CreateInterface ();

	int pid = SvbLookupPID ( this );
	char bname [128];
	char bclose [64];
	char btitle [64];

	UplinkSnprintf ( bname, sizeof ( bname ), "noteviewer_%d", pid );
	EclButtonBringToFront ( bname );

	UplinkSnprintf ( bname, sizeof ( bname ), "noteviewer_%d box", pid );
	EclButtonBringToFront ( bname );

	UplinkSnprintf ( bclose, sizeof ( bclose ), "noteviewer_close %d", pid );
	EclButtonBringToFront ( bclose );

	UplinkSnprintf ( btitle, sizeof ( btitle ), "noteviewer_title %d", pid );
	EclButtonBringToFront ( btitle );

}

bool NoteViewer::IsInterfaceVisible () const
{

	int pid = SvbLookupPID ( (Task *) this );
	char bname [128];
	UplinkSnprintf ( bname, sizeof ( bname ), "noteviewer_%d box", pid );

	return EclGetButton ( bname ) != NULL;

}
