
#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>

#include <GL/glu.h>

#include <stdio.h>
#include <string.h>

#include <algorithm>

#include "vanbakel.h"
#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl.h"
#include "app/opengl_interface.h"

#include "game/game.h"

#include "options/options.h"

#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/localinterfacescreen.h"

#include "interface/taskmanager/windowtask.h"

#include "mmgr.h"

static int const TITLE_HEIGHT = 13;


WindowTask::WindowTask ( char const *newpanelname, char const *newtitle, int newwidth )
:	UplinkTask (), panelname (newpanelname), title (newtitle), width (newwidth), left (200), top (300)
{
}

std::string WindowTask::PartName ( char const *part, int number )
{

	char name [64];
	UplinkSnprintf ( name, sizeof ( name ), "%s_%s %d %d", panelname, part, SvbLookupPID ( this ), number );
	return name;

}

WindowTask *WindowTask::FromButton ( EclButton *button, int *number )
{

	UplinkAssert (button);

	int pid = -1, which = 0;
	sscanf ( button->name, "%*s %d %d", &pid, &which );
	if ( number ) *number = which;

	WindowTask *thistask = (WindowTask *) SvbGetTask ( pid );
	UplinkAssert (thistask);
	return thistask;

}

void WindowTask::AddPart ( char const *part, int number, int x, int y, int w, int h, char const *caption, char const *tooltip )
{

	Part added;
	added.name = PartName ( part, number );
	added.x = x;
	added.y = y;
	parts.push_back ( added );

	EclRegisterButton ( left + x, top + y, w, h, caption, tooltip, added.name.c_str () );

}

void WindowTask::SetText ( char const *part, int number, char const *text )
{

	std::string const name = PartName ( part, number );
	EclButton *button = EclGetButton ( name.c_str () );
	if ( button && strcmp ( button->caption, text ) != 0 ) {
		button->SetCaption ( text );
		EclDirtyButton ( name.c_str () );
	}

}

void WindowTask::SetWidth ( char const *part, int number, int newwidth )
{

	std::string const name = PartName ( part, number );
	EclButton *button = EclGetButton ( name.c_str () );
	if ( button && button->width != newwidth ) {
		EclDirtyButton ( name.c_str () );
		button->width = newwidth;
		EclDirtyButton ( name.c_str () );
	}

}

void WindowTask::PanelBackground ( EclButton *button )
{

	UplinkAssert (button);

	glBegin ( GL_QUADS );
		glColor3ub ( 8, 20, 0 );		glVertex2i ( button->x, button->y + button->height );
		glColor3ub ( 8, 20, 124 );		glVertex2i ( button->x, button->y );
		glColor3ub ( 8, 20, 0 );		glVertex2i ( button->x + button->width, button->y );
		glColor3ub ( 8, 20, 124 );		glVertex2i ( button->x + button->width, button->y + button->height );
	glEnd ();
	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );

}

void WindowTask::PanelDraw ( EclButton *button, bool highlighted, bool clicked )
{

	PanelBackground ( button );
	GciDrawText ( button->x + 5, button->y + button->height / 2 + 3, button->caption, HELVETICA_10 );

}

void WindowTask::MoveTo ( int x, int y, int time_ms )
{

	if ( !IsInterfaceVisible () ) return;

	// Always on the screen, and never on the bar at the top

	Options *options = app->GetOptions ();
	int const room = options->GetOptionValue ( "graphics_screenwidth" ) - width;

	// While it hangs on the mouse it must not lie under it, else nothing else can be clicked

	if ( time_ms == 0 ) {
		int const mouse = get_mouseX (), panel = InterfaceScreen::screenw - LocalInterfaceScreen::panelwidth - 3;
		if ( mouse >= panel && get_mouseY () >= LocalInterfaceScreen::paneltop && game->GetInterface ()->GetLocalInterface ()->InScreen () != SCREEN_NONE )
			x = panel - width - 3;									// The names in its lists are at the left
		else if ( x > room && mouse >= room )
			x = mouse - width - 3;
	}
	left = std::max ( 0, std::min ( x, room ) );
	top = std::max ( 20, std::min ( y, options->GetOptionValue ( "graphics_screenheight" ) - 100 ) );
	for ( size_t i = 0; i < parts.size (); ++i ) {
		EclRegisterMovement ( parts [i].name.c_str (), left + parts [i].x, top + parts [i].y, time_ms );
		EclButtonBringToFront ( parts [i].name.c_str () );
	}

}

void WindowTask::CreateInterface ()
{

	if ( IsInterfaceVisible () ) return;

	parts.clear ();

	AddPart ( "title", 0, 0, 0, width - TITLE_HEIGHT, TITLE_HEIGHT, title, "Click to select this application" );
	EclRegisterButtonCallback ( PartName ( "title" ).c_str (), TitleClick );

	std::string const close = PartName ( "close" );
	AddPart ( "close", 0, width - TITLE_HEIGHT, 0, TITLE_HEIGHT, TITLE_HEIGHT, "", "Close this program" );
	button_assignbitmaps ( close.c_str (), "close.png", "close_h.png", "close_c.png" );
	EclRegisterButtonCallback ( close.c_str (), CloseClick );

	CreateParts ();

}

void WindowTask::RemoveInterface ()
{

	if ( !IsInterfaceVisible () ) return;

	for ( size_t i = 0; i < parts.size (); ++i ) EclRemoveButton ( parts [i].name.c_str () );
	parts.clear ();

}

void WindowTask::ShowInterface ()
{

	if ( !IsInterfaceVisible () ) CreateInterface ();

	for ( size_t i = 0; i < parts.size (); ++i ) EclButtonBringToFront ( parts [i].name.c_str () );

}

bool WindowTask::IsInterfaceVisible ()
{

	return ( EclGetButton ( PartName ( "title" ).c_str () ) != NULL );

}
