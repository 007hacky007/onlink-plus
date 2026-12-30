#ifdef WIN32
#include <windows.h>
#endif

#include <time.h>

#include <GL/gl.h>

#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl.h"
#include "app/opengl_interface.h"
#include "app/serialise.h"

#include "game/game.h"

#include "mainmenu/arrested_interface.h"
#include "mainmenu/mainmenu.h"

#include "options/options.h"

#include "world/player.h"
#include "world/world.h"

#include "mmgr.h"


ArrestedInterface::ArrestedInterface ()
{
}

ArrestedInterface::~ArrestedInterface ()
{
}

void ArrestedInterface::ReturnToMainMenuClick ( EclButton *button )
{

	app->CloseGame ();

}

void ArrestedInterface::DrawMainTitle ( EclButton *button, bool highlighted, bool clicked )
{

	int screenheight = app->GetOptions ()->GetOptionValue ( "graphics_screenheight" );
	glScissor ( button->x, screenheight - ( button->y + button->height ), button->width, button->height );
	glEnable ( GL_SCISSOR_TEST );

	SetColour ( "MenuText" );
	GciDrawText ( button->x, button->y + button->height / 2 + 5, button->caption, HELVETICA_18 );

	glDisable ( GL_SCISSOR_TEST );

}

void ArrestedInterface::Create ()
{

	if ( !IsVisible () ) {

		EclRegisterButton ( 80, 60, 350, 25, "Hacker Arrested By Federal Agents", "", "arrested_maintitle" );
		EclRegisterButtonCallbacks ( "arrested_maintitle", DrawMainTitle, NULL, NULL, NULL );

		EclRegisterButton ( 80, 100, 350, 400, " ", "", "arrested" );
		EclRegisterButtonCallbacks ( "arrested", textbutton_draw, NULL, NULL, NULL );

		starttime = (int) time ( NULL );

	}

}

void ArrestedInterface::Remove ()
{

	if ( IsVisible () ) {

		EclRemoveButton ( "arrested" );
		EclRemoveButton ( "arrested_mainmenu" );
		EclRemoveButton ( "arrested_maintitle" );

	}

}

void ArrestedInterface::Update ()
{

	if ( IsVisible () ) {

		if ( starttime != -1 && time ( NULL ) > starttime + 2 ) {

			if ( strcmp ( EclGetButton ( "arrested" )->caption, " " ) == 0 ) {

				Player *ply = game->GetWorld ()->GetPlayer ();
				UplinkAssert ( ply );

				char story [1024];
				UplinkSnprintf ( story, sizeof ( story ),
						"Earlier today, federal agents arrested a hacker named %s, thought to be a freelance agent "
						"working for the Uplink corporation.\n\nAccording to official sources, the arrest was "
						"authorised remotely through the Global Criminal Database, although it appears that a "
						"hacker was responsible for this.\n\nThe officer in charge of investigating the GCD hacks "
						"indicated that he believes there is a split in the hacker community, with hackers turning "
						"on other hackers.\n\nWhatever the reason, %s, who went by the alias of %s, will face trial "
						"in a few days and is likely to spend many years in jail, along with a life ban on the use "
						"of computers.\n",
						ply->GetRealName (), ply->GetRealName (), ply->handle );

				EclRegisterCaptionChange ( "arrested", story );

				starttime = (int) time ( NULL );

			}
			else {

				// Exit button

				int width = app->GetOptions ()->GetOptionValue ( "graphics_screenwidth" );
				int height = app->GetOptions ()->GetOptionValue ( "graphics_screenheight" );

				EclRegisterButton ( width - 40, height - 40, 32, 32, "", "Return to Main Menu", "arrested_mainmenu" );
				EclRegisterButtonCallback ( "arrested_mainmenu", ReturnToMainMenuClick );
				button_assignbitmaps ( "arrested_mainmenu", "mainmenu/exitgame.png", "mainmenu/exitgame_h.png", "mainmenu/exitgame_c.png" );

				starttime = -1;

			}

		}

	}

}

bool ArrestedInterface::IsVisible () const
{

	return ( EclGetButton ( "arrested" ) != NULL );

}

int ArrestedInterface::ScreenID () const
{

	return MAINMENU_ARRESTED;

}
