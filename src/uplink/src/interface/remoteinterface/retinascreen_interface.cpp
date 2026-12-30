
#ifdef WIN32
#include "windows.h"
#endif

#include <GL/gl.h>

#include <GL/glu.h>

#include <string>

#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/person.h"
#include "world/computer/computer.h"
#include "world/generator/retina.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/retinascreen_interface.h"
#include "interface/taskmanager/taskmanager.h"

#include "mmgr.h"

static RetinaScreenInterface *Shown ()
{

	RetinaScreenInterface *screen = (RetinaScreenInterface *) game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
	UplinkAssert (screen);
	return screen;

}


RetinaScreenInterface::RetinaScreenInterface ()
{

	slices = 0;
	lastupdate = 0;

}

RetinaScreenInterface::~RetinaScreenInterface ()
{
}

void RetinaScreenInterface::DrawScan ( EclButton *button, int slices )
{

	UplinkAssert (button);

	clear_draw ( button->x, button->y, button->width, button->height );
	if ( slices > 0 && button->image_standard ) imagebutton_draw ( button, false, false );

	// Grey where nothing is printed yet

	int const left = button->x + button->width * slices / NUM_SLICES;
	int const right = button->x + button->width;
	if ( left < right ) {
		glBegin ( GL_QUADS );
			glColor3ub ( 40, 40, 44 );		glVertex2i ( left, button->y + button->height );
			glColor3ub ( 72, 72, 78 );		glVertex2i ( left, button->y );
			glColor3ub ( 72, 72, 78 );		glVertex2i ( right, button->y );
			glColor3ub ( 40, 40, 44 );		glVertex2i ( right, button->y + button->height );
		glEnd ();
	}

	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );
	border_draw ( button );

}

void RetinaScreenInterface::StripDraw ( EclButton *button, bool highlighted, bool clicked )
{

	DrawScan ( button, Shown ()->slices );

}

void RetinaScreenInterface::StripClick ( EclButton *button )
{

	UplinkAssert ( button );
	game->GetInterface ()->GetTaskManager ()->SetProgramTarget ( Shown ()->GetComputerScreen (), button->name, -1 );

}

void RetinaScreenInterface::ShowPrint ( int eyeindex, int newslices )
{

	if ( !IsVisible () || newslices == slices ) return;

	if ( slices == 0 ) {
		char filename [64];
		UplinkSnprintf ( filename, sizeof ( filename ), "records/retina%d.png", eyeindex );
		button_assignbitmap ( "retinascreen_strip", filename );
		EclRegisterButtonCallbacks ( "retinascreen_strip", StripDraw, StripClick, button_click, button_highlight );
	}

	slices = newslices;
	EclDirtyButton ( "retinascreen_strip" );

}

void RetinaScreenInterface::Open ()
{

	RetinaScreen *screen = GetComputerScreen ();
	RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();

	remote->SetSecurity ( "Admin", 1 );
	if ( screen->nextpage != -1 ) remote->RunScreen ( screen->nextpage, screen->GetComputer () );

	// WARNING - this has now been deleted

}

bool RetinaScreenInterface::ReturnKeyPressed ()
{

	return false;

}

void RetinaScreenInterface::ShowWanted ()
{

	Person *person = game->GetWorld ()->plotgenerator.retina.OnDuty ();
	std::string const name = person ? person->name : "nobody";
	if ( name == wanted ) return;
	wanted = name;

	EclGetButton ( "retinascreen_name" )->SetCaption ( ( "Editor on duty:  " + wanted ).c_str () );
	EclDirtyButton ( "retinascreen_name" );

}

void RetinaScreenInterface::Create ( ComputerScreen *newcs )
{

	UplinkAssert ( newcs );
	cs = newcs;

	if ( IsVisible () ) return;

	EclRegisterButton ( 80, 60, 350, 25, GetComputerScreen ()->maintitle, "", "retinascreen_maintitle" );
	EclRegisterButtonCallbacks ( "retinascreen_maintitle", DrawMainTitle, NULL, NULL, NULL );
	EclRegisterButton ( 80, 80, 350, 20, GetComputerScreen ()->subtitle, "", "retinascreen_subtitle" );
	EclRegisterButtonCallbacks ( "retinascreen_subtitle", DrawSubTitle, NULL, NULL, NULL );

	EclRegisterButton ( 100, 135, 300, 20, "", "", "retinascreen_name" );
	EclRegisterButtonCallbacks ( "retinascreen_name", text_draw, NULL, NULL, NULL );
	EclRegisterButton ( 100, 165, STRIP_WIDTH, STRIP_HEIGHT, "", "The scan of the retina appears here", "retinascreen_strip" );
	EclRegisterButtonCallbacks ( "retinascreen_strip", StripDraw, StripClick, button_click, button_highlight );

	Computer *archive = Retina::Archive ();
	std::string const text = std::string ( "Please look into the scanner.\nYour eye is compared with the biometric file of the\n" ) +
							 ( archive ? archive->name : "Government" ) + ".";
	EclRegisterButton ( 100, 250, 330, 50, text.c_str (), "", "retinascreen_text" );
	EclRegisterButtonCallbacks ( "retinascreen_text", text_draw, NULL, NULL, NULL );

	ShowWanted ();

}

void RetinaScreenInterface::Remove ()
{

	if ( !IsVisible () ) return;

	EclRemoveButton ( "retinascreen_maintitle" );
	EclRemoveButton ( "retinascreen_subtitle" );
	EclRemoveButton ( "retinascreen_name" );
	EclRemoveButton ( "retinascreen_strip" );
	EclRemoveButton ( "retinascreen_text" );

}

bool RetinaScreenInterface::IsVisible () const
{

	return ( EclGetButton ( "retinascreen_maintitle" ) != NULL );

}

void RetinaScreenInterface::Update ()
{

	if ( EclGetAccurateTime () > lastupdate + 500 ) {
		if ( IsVisible () ) ShowWanted ();
		lastupdate = (int) EclGetAccurateTime ();
	}

}

int RetinaScreenInterface::ScreenID () const
{

	return SCREEN_RETINASCREEN;

}

RetinaScreen *RetinaScreenInterface::GetComputerScreen () const
{

	UplinkAssert ( cs );
	return (RetinaScreen *) cs;

}

