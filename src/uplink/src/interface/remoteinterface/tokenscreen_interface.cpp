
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
#include "world/computer/computer.h"
#include "world/generator/tokens.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/tokenscreen_interface.h"
#include "interface/taskmanager/taskmanager.h"

#include "mmgr.h"

static int const NUM_DIGITS = 6;


TokenScreenInterface::TokenScreenInterface ()
{

	lastupdate = 0;

}

TokenScreenInterface::~TokenScreenInterface ()
{
}

void TokenScreenInterface::DrawCode ( EclButton *button, bool highlighted, bool clicked )
{

	UplinkAssert (button);

	TokenScreenInterface *thisint = (TokenScreenInterface *) game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisint);

	Date const *now = &(game->GetWorld ()->date);
	std::string const code = Tokens::CodeAt ( thisint->GetComputerScreen ()->GetComputer ()->ip, Tokens::Step ( now ) );

	clear_draw ( button->x, button->y, button->width, button->height );

	// The digits, each in its own field

	int const width = button->width / NUM_DIGITS;

	for ( int i = 0; i < NUM_DIGITS; ++i ) {

		int const left = button->x + i * width + 4;
		int const right = button->x + ( i + 1 ) * width - 4;
		int const top = button->y + 8;
		int const bottom = button->y + button->height - 16;

		glBegin ( GL_QUADS );
			glColor3ub ( 8, 20, 0 );		glVertex2i ( left, bottom );
			glColor3ub ( 8, 20, 124 );		glVertex2i ( left, top );
			glColor3ub ( 8, 20, 0 );		glVertex2i ( right, top );
			glColor3ub ( 8, 20, 124 );		glVertex2i ( right, bottom );
		glEnd ();

		char const digit [2] = { code [i], '\0' };
		glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );
		GciDrawText ( ( left + right - GciTextWidth ( digit, HELVETICA_18 ) ) / 2, ( top + bottom ) / 2 + 6, digit, HELVETICA_18 );

	}

	// How long it is still good

	int const gone = ( now->GetHour () * 3600 + now->GetMinute () * 60 + now->GetSecond () ) % TOKENLOCK_SECONDS;
	int const bar = ( button->width - 8 ) * ( TOKENLOCK_SECONDS - gone ) / TOKENLOCK_SECONDS;

	glColor4f ( 0.2f, 0.2f, 0.7f, 1.0f );
	glBegin ( GL_QUADS );
		glVertex2i ( button->x + 4, button->y + button->height - 10 );
		glVertex2i ( button->x + 4 + bar, button->y + button->height - 10 );
		glVertex2i ( button->x + 4 + bar, button->y + button->height - 5 );
		glVertex2i ( button->x + 4, button->y + button->height - 5 );
	glEnd ();

	if ( clicked || highlighted ) {
		glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );
		border_draw ( button );
	}

}

void TokenScreenInterface::ClickCode ( EclButton *button )
{

	UplinkAssert ( button );

	TokenScreenInterface *thisint = (TokenScreenInterface *) game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisint);

	game->GetInterface ()->GetTaskManager ()->SetProgramTarget ( thisint->GetComputerScreen (), button->name, -1 );

}

void TokenScreenInterface::Open ()
{

	TokenScreen *screen = GetComputerScreen ();
	RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();

	remote->SetSecurity ( "Admin", 1 );
	if ( screen->nextpage != -1 ) remote->RunScreen ( screen->nextpage, screen->GetComputer () );

	// WARNING - this has now been deleted

}

bool TokenScreenInterface::ReturnKeyPressed ()
{

	return false;

}

void TokenScreenInterface::Create ( ComputerScreen *newcs )
{

	UplinkAssert ( newcs );
	cs = newcs;

	if ( !IsVisible () ) {

		EclRegisterButton ( 80, 60, 350, 25, GetComputerScreen ()->maintitle, "", "tokenscreen_maintitle" );
		EclRegisterButtonCallbacks ( "tokenscreen_maintitle", DrawMainTitle, NULL, NULL, NULL );
		EclRegisterButton ( 80, 80, 350, 20, GetComputerScreen ()->subtitle, "", "tokenscreen_subtitle" );
		EclRegisterButtonCallbacks ( "tokenscreen_subtitle", DrawSubTitle, NULL, NULL, NULL );

		EclRegisterButton ( 100, 170, 280, 80, " ", "The code of the token", "tokenscreen_code" );
		EclRegisterButtonCallbacks ( "tokenscreen_code", DrawCode, ClickCode, button_click, button_highlight );

		char text [128];
		UplinkSnprintf ( text, sizeof ( text ), "This code changes every %d seconds.\nSend the next one to continue.", TOKENLOCK_SECONDS );
		EclRegisterButton ( 100, 265, 280, 40, text, "", "tokenscreen_text" );
		EclRegisterButtonCallbacks ( "tokenscreen_text", text_draw, NULL, NULL, NULL );

	}

}

void TokenScreenInterface::Remove ()
{

	if ( IsVisible () ) {

		EclRemoveButton ( "tokenscreen_maintitle" );
		EclRemoveButton ( "tokenscreen_subtitle" );
		EclRemoveButton ( "tokenscreen_code" );
		EclRemoveButton ( "tokenscreen_text" );

	}

}

bool TokenScreenInterface::IsVisible () const
{

	return ( EclGetButton ( "tokenscreen_maintitle" ) != NULL );

}

void TokenScreenInterface::Update ()
{

	if ( EclGetAccurateTime () > lastupdate + 200 ) {
		EclDirtyButton ( "tokenscreen_code" );
		lastupdate = (int) EclGetAccurateTime ();
	}

}

int TokenScreenInterface::ScreenID () const
{

	return SCREEN_TOKENSCREEN;

}

TokenScreen *TokenScreenInterface::GetComputerScreen () const
{

	UplinkAssert ( cs );
	return (TokenScreen *) cs;

}
