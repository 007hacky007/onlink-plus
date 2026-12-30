
#include <stdio.h>
#include <string.h>

#include <algorithm>

#include "vanbakel.h"
#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "options/options.h"

#include "interface/taskmanager/paneltask.h"

#include "mmgr.h"


static char const *PARTS [] = { "title", "border", "progress", "close" };
static int const WIDTH = 120;


PanelTask::PanelTask ( char const *newpanelname, char const *newtitle, char const *newhelp, int newrow )
:	UplinkTask (), panelname (newpanelname), title (newtitle), help (newhelp), row (newrow)
{
}

void PanelTask::ButtonName ( char *name, size_t size, char const *part )
{

	UplinkSnprintf ( name, size, "%s_%s %d", panelname, part, SvbLookupPID ( this ) );

}

void PanelTask::SetText ( char const *text )
{

	char name [64];
	ButtonName ( name, sizeof ( name ), "progress" );
	EclRegisterCaptionChange ( name, text );

}

void PanelTask::SetProgress ( float done )
{

	char name [64];
	ButtonName ( name, sizeof ( name ), "progress" );
	EclButton *button = EclGetButton ( name );
	UplinkAssert (button);

	button->width = (int) ( std::max ( 0.0f, std::min ( done, 1.0f ) ) * WIDTH );
	EclDirtyButton ( name );

}

void PanelTask::GoClick ( EclButton *button )
{

	UplinkAssert (button);

	int pid;
	sscanf ( button->name, "%*s %d", &pid );
	PanelTask *thistask = (PanelTask *) SvbGetTask ( pid );
	UplinkAssert (thistask);

	thistask->Start ();

}

void PanelTask::CreateInterface ()
{

	if ( !IsInterfaceVisible () ) {

		char go [64];
		char border [64];
		char progress [64];
		char close [64];
		ButtonName ( go, sizeof ( go ), "title" );
		ButtonName ( border, sizeof ( border ), "border" );
		ButtonName ( progress, sizeof ( progress ), "progress" );
		ButtonName ( close, sizeof ( close ), "close" );

		int y = app->GetOptions ()->GetOptionValue ( "graphics_screenheight" ) - 108 - row * 16;

		EclRegisterButton ( 265, y, 20, 15, "", help, go );
		button_assignbitmap ( go, "software/go.png" );
		EclRegisterButtonCallback ( go, GoClick );

		EclRegisterButton ( 285, y, 120, 15, "", "", border );
		EclRegisterButtonCallbacks ( border, BorderDraw, NULL, NULL, NULL );

		EclRegisterButton ( 285, y + 1, 0, 13, title, "Shows the progress", progress );
		EclRegisterButtonCallbacks ( progress, ProgressDraw, NULL, NULL, NULL );

		EclRegisterButton ( 405, y + 1, 13, 13, "", "Close this program", close );
		button_assignbitmaps ( close, "close.png", "close_h.png", "close_c.png" );
		EclRegisterButtonCallback ( close, CloseClick );

	}

}

void PanelTask::RemoveInterface ()
{

	if ( IsInterfaceVisible () ) {
		for ( size_t i = 0; i < sizeof ( PARTS ) / sizeof ( PARTS [0] ); ++i ) {
			char name [64];
			ButtonName ( name, sizeof ( name ), PARTS [i] );
			EclRemoveButton ( name );
		}
	}

}

void PanelTask::ShowInterface ()
{

	if ( !IsInterfaceVisible () ) CreateInterface ();

	for ( size_t i = 0; i < sizeof ( PARTS ) / sizeof ( PARTS [0] ); ++i ) {
		char name [64];
		ButtonName ( name, sizeof ( name ), PARTS [i] );
		EclButtonBringToFront ( name );
	}

}

bool PanelTask::IsInterfaceVisible ()
{

	char name [64];
	ButtonName ( name, sizeof ( name ), "title" );
	return ( EclGetButton ( name ) != 0 );

}
