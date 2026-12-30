#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>

#include <stdio.h>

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
#include "interface/localinterface/linkoptions_interface.h"

#include "world/scheduler/uplinkevent.h"

#include "mmgr.h"


LinkOptionsInterface::LinkOptionsInterface ()
{

	colour [0] = 0;
	colour [1] = 0;
	colour [2] = 0;

}

LinkOptionsInterface::~LinkOptionsInterface ()
{
}

void LinkOptionsInterface::MiniTitleDraw ( EclButton *button, bool highlighted, bool clicked )
{

	SetColour ( "TitleText" );
	GciDrawText ( button->x + 10, button->y + 10, button->caption, HELVETICA_18 );

}

void LinkOptionsInterface::TitleClick ( EclButton *button )
{

	game->GetInterface ()->GetLocalInterface ()->RunScreen ( SCREEN_NONE );

}

void LinkOptionsInterface::CommitClick ( EclButton *button )
{

	LinkOptionsInterface *thisint = (LinkOptionsInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisint);

	app->GetOptions ()->SetOptionValue ( "game_highlight_r", thisint->colour [0] );
	app->GetOptions ()->SetOptionValue ( "game_highlight_g", thisint->colour [1] );
	app->GetOptions ()->SetOptionValue ( "game_highlight_b", thisint->colour [2] );

}

void LinkOptionsInterface::SetMissionClick ( EclButton *button )
{

	LinkOptionsInterface *thisint = (LinkOptionsInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisint);

	app->GetOptions ()->SetOptionValue ( "game_mission_r", thisint->colour [0] );
	app->GetOptions ()->SetOptionValue ( "game_mission_g", thisint->colour [1] );
	app->GetOptions ()->SetOptionValue ( "game_mission_b", thisint->colour [2] );

}

void LinkOptionsInterface::UpdateValues ()
{

	LinkOptionsInterface *thisint = (LinkOptionsInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisint);

	char red [4];
	char green [4];
	char blue [4];
	sprintf ( red, "%i", thisint->colour [0] );
	sprintf ( green, "%i", thisint->colour [1] );
	sprintf ( blue, "%i", thisint->colour [2] );

	EclGetButton ( "linkoptions_red" )->SetCaption ( red );
	EclGetButton ( "linkoptions_green" )->SetCaption ( green );
	EclGetButton ( "linkoptions_blue" )->SetCaption ( blue );

}

void LinkOptionsInterface::ChangeClick ( EclButton *button )
{

	LinkOptionsInterface *thisint = (LinkOptionsInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisint);

	int index, direction, size;
	sscanf ( button->name, "%*s %i %i %i", &index, &direction, &size );

	int change = ( direction == 1 ) ? -1 : 1;

	if ( size == 2 ) change *= 10;
	else if ( size == 3 ) change *= 50;

	thisint->colour [index - 1] += change;

	if ( thisint->colour [index - 1] < 0 ) thisint->colour [index - 1] = 0;
	if ( thisint->colour [index - 1] > 255 ) thisint->colour [index - 1] = 255;

	UpdateValues ();

}

void LinkOptionsInterface::SavedColour ( EclButton *button, bool highlighted, bool clicked )
{

	int r = app->GetOptions ()->GetOptionValue ( "game_highlight_r" );
	int g = app->GetOptions ()->GetOptionValue ( "game_highlight_g" );
	int b = app->GetOptions ()->GetOptionValue ( "game_highlight_b" );

	glColor4f ( r / 255.0f, g / 255.0f, b / 255.0f, 1.0f );

	glBegin ( GL_QUADS );
		glVertex2i ( screenw - panelwidth / 2, paneltop + 50 );
		glVertex2i ( screenw - panelwidth / 2 + 80, paneltop + 50 );
		glVertex2i ( screenw - panelwidth / 2 + 80, paneltop + 70 );
		glVertex2i ( screenw - panelwidth / 2, paneltop + 70 );
	glEnd ();

}

void LinkOptionsInterface::MissionColour ( EclButton *button, bool highlighted, bool clicked )
{

	LinkOptionsInterface *thisint = (LinkOptionsInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisint);

	int r = app->GetOptions ()->GetOptionValue ( "game_mission_r" );
	int g = app->GetOptions ()->GetOptionValue ( "game_mission_g" );
	int b = app->GetOptions ()->GetOptionValue ( "game_mission_b" );

	glColor4f ( r / 255.0f, g / 255.0f, b / 255.0f, 1.0f );

	glBegin ( GL_QUADS );
		glVertex2i ( screenw - panelwidth / 2, paneltop + 80 );
		glVertex2i ( screenw - panelwidth / 2 + 80, paneltop + 80 );
		glVertex2i ( screenw - panelwidth / 2 + 80, paneltop + 100 );
		glVertex2i ( screenw - panelwidth / 2, paneltop + 100 );
	glEnd ();

}

void LinkOptionsInterface::NewColour ( EclButton *button, bool highlighted, bool clicked )
{

	LinkOptionsInterface *thisint = (LinkOptionsInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
	UplinkAssert (thisint);

	glColor4f ( thisint->colour [0] / 255.0f, thisint->colour [1] / 255.0f, thisint->colour [2] / 255.0f, 1.0f );

	glBegin ( GL_QUADS );
		glVertex2i ( screenw - panelwidth / 2, paneltop + 110 );
		glVertex2i ( screenw - panelwidth / 2 + 80, paneltop + 110 );
		glVertex2i ( screenw - panelwidth / 2 + 80, paneltop + 130 );
		glVertex2i ( screenw - panelwidth / 2, paneltop + 130 );
	glEnd ();

}

void LinkOptionsInterface::Create ()
{

	if ( !IsVisible () ) {

		LocalInterfaceScreen::Create ();

		if ( colour [0] == 0 && colour [1] == 0 && colour [2] == 0 ) {

			colour [0] = app->GetOptions ()->GetOptionValue ( "game_highlight_r" );
			colour [1] = app->GetOptions ()->GetOptionValue ( "game_highlight_g" );
			colour [2] = app->GetOptions ()->GetOptionValue ( "game_highlight_b" );

		}

		EclRegisterButton ( screenw - panelwidth, paneltop + 3, panelwidth - 7, 15, "LINK OPTIONS", "Remove the manual mode screen", "linkoptions_title" );
		EclRegisterButtonCallback ( "linkoptions_title", TitleClick );

		EclRegisterButton ( screenw - panelwidth + 5, paneltop + 25, 80, 20, "Highlight Colour", "", "linkoptions_subtitle" );
		EclRegisterButtonCallbacks ( "linkoptions_subtitle", MiniTitleDraw, NULL, NULL, NULL );
		EclRegisterButton ( screenw - panelwidth + 20, paneltop + 55, 80, 20, "Current:", "", "linkoptions_currenttitle" );
		EclRegisterButtonCallbacks ( "linkoptions_currenttitle", MiniTitleDraw, NULL, NULL, NULL );
		EclRegisterButton ( screenw - panelwidth + 20, paneltop + 85, 80, 20, "Mission:", "", "linkoptions_missiontitle" );
		EclRegisterButtonCallbacks ( "linkoptions_missiontitle", MiniTitleDraw, NULL, NULL, NULL );
		EclRegisterButton ( screenw - panelwidth + 20, paneltop + 115, 80, 20, "Preview:", "", "linkoptions_newtitle" );
		EclRegisterButtonCallbacks ( "linkoptions_newtitle", MiniTitleDraw, NULL, NULL, NULL );

		EclRegisterButton ( 0, 0, 0, 0, "", "", "linkoptions_current" );
		EclRegisterButtonCallbacks ( "linkoptions_current", SavedColour, NULL, NULL, NULL );
		EclRegisterButton ( 0, 0, 0, 0, "", "", "linkoptions_mission" );
		EclRegisterButtonCallbacks ( "linkoptions_mission", MissionColour, NULL, NULL, NULL );
		EclRegisterButton ( 0, 0, 0, 0, "", "", "linkoptions_new" );
		EclRegisterButtonCallbacks ( "linkoptions_new", NewColour, NULL, NULL, NULL );

		char red [4];
		char green [4];
		char blue [4];
		sprintf ( red, "%i", colour [0] );
		sprintf ( green, "%i", colour [1] );
		sprintf ( blue, "%i", colour [2] );

		EclRegisterButton ( screenw - panelwidth / 2 - 20, paneltop + 150, 100, 20, red, "Red Value", "linkoptions_red" );
		EclRegisterButton ( screenw - panelwidth / 2 - 20, paneltop + 170, 100, 20, green, "Green Value", "linkoptions_green" );
		EclRegisterButton ( screenw - panelwidth / 2 - 20, paneltop + 190, 100, 20, blue, "Blue Value", "linkoptions_blue" );
		EclRegisterButtonCallbacks ( "linkoptions_red", text_draw, NULL, NULL, NULL );
		EclRegisterButtonCallbacks ( "linkoptions_green", text_draw, NULL, NULL, NULL );
		EclRegisterButtonCallbacks ( "linkoptions_blue", text_draw, NULL, NULL, NULL );

		EclRegisterButton ( screenw - panelwidth / 2 - 40, paneltop + 150, 20, 20, "<", "Decrease red by 1", "linkoptions_change 1 1 1" );
		EclRegisterButton ( screenw - panelwidth / 2 - 60, paneltop + 150, 20, 20, "<<", "Decrease red by 10", "linkoptions_change 1 1 2" );
		EclRegisterButton ( screenw - panelwidth / 2 - 80, paneltop + 150, 20, 20, "<<<", "Decrease red by 50", "linkoptions_change 1 1 3" );
		EclRegisterButton ( screenw - panelwidth / 2 + 20, paneltop + 150, 20, 20, ">", "Increase red by 1", "linkoptions_change 1 2 1" );
		EclRegisterButton ( screenw - panelwidth / 2 + 40, paneltop + 150, 20, 20, ">>", "Increase red by 10", "linkoptions_change 1 2 2" );
		EclRegisterButton ( screenw - panelwidth / 2 + 60, paneltop + 150, 20, 20, ">>>", "Increase red by 50", "linkoptions_change 1 2 3" );

		EclRegisterButton ( screenw - panelwidth / 2 - 40, paneltop + 170, 20, 20, "<", "Decrease green by 1", "linkoptions_change 2 1 1" );
		EclRegisterButton ( screenw - panelwidth / 2 - 60, paneltop + 170, 20, 20, "<<", "Decrease green by 10", "linkoptions_change 2 1 2" );
		EclRegisterButton ( screenw - panelwidth / 2 - 80, paneltop + 170, 20, 20, "<<<", "Decrease green by 50", "linkoptions_change 2 1 3" );
		EclRegisterButton ( screenw - panelwidth / 2 + 20, paneltop + 170, 20, 20, ">", "Increase green by 1", "linkoptions_change 2 2 1" );
		EclRegisterButton ( screenw - panelwidth / 2 + 40, paneltop + 170, 20, 20, ">>", "Increase green by 10", "linkoptions_change 2 2 2" );
		EclRegisterButton ( screenw - panelwidth / 2 + 60, paneltop + 170, 20, 20, ">>>", "Increase green by 50", "linkoptions_change 2 2 3" );

		EclRegisterButton ( screenw - panelwidth / 2 - 40, paneltop + 190, 20, 20, "<", "Decrease blue by 1", "linkoptions_change 3 1 1" );
		EclRegisterButton ( screenw - panelwidth / 2 - 60, paneltop + 190, 20, 20, "<<", "Decrease blue by 10", "linkoptions_change 3 1 2" );
		EclRegisterButton ( screenw - panelwidth / 2 - 80, paneltop + 190, 20, 20, "<<<", "Decrease blue by 50", "linkoptions_change 3 1 3" );
		EclRegisterButton ( screenw - panelwidth / 2 + 20, paneltop + 190, 20, 20, ">", "Increase blue by 1", "linkoptions_change 3 2 1" );
		EclRegisterButton ( screenw - panelwidth / 2 + 40, paneltop + 190, 20, 20, ">>", "Increase blue by 10", "linkoptions_change 3 2 2" );
		EclRegisterButton ( screenw - panelwidth / 2 + 60, paneltop + 190, 20, 20, ">>>", "Increase blue by 50", "linkoptions_change 3 2 3" );

		for ( int i = 1; i < 4; i++ ) {
			for ( int j = 1; j < 3; j++ ) {
				for ( int k = 1; k < 4; k++ ) {

					char name [36];
					sprintf ( name, "linkoptions_change %i %i %i", i, j, k );
					EclRegisterButtonCallback ( name, ChangeClick );

				}
			}
		}

		EclRegisterButton ( screenw - panelwidth / 2 - 80, paneltop + 210, 80, 20, "Apply", "Click to make any links you highlight from this point on use this colour.", "linkoptions_apply" );
		EclRegisterButtonCallback ( "linkoptions_apply", CommitClick );

		EclRegisterButton ( screenw - panelwidth / 2, paneltop + 210, 80, 20, "Set Mission", "Click to make any links from emails and missions use this colour.", "linkoptions_applymission" );
		EclRegisterButtonCallback ( "linkoptions_applymission", SetMissionClick );

	}

}

void LinkOptionsInterface::Remove ()
{

	if ( IsVisible () ) {

		for ( int i = 1; i < 4; i++ ) {
			for ( int j = 1; j < 3; j++ ) {
				for ( int k = 1; k < 4; k++ ) {

					char name [36];
					sprintf ( name, "linkoptions_change %i %i %i", i, j, k );
					EclRemoveButton ( name );

				}
			}
		}

		LocalInterfaceScreen::Remove ();

		EclRemoveButton ( "linkoptions_title" );
		EclRemoveButton ( "linkoptions_subtitle" );
		EclRemoveButton ( "linkoptions_currenttitle" );
		EclRemoveButton ( "linkoptions_missiontitle" );
		EclRemoveButton ( "linkoptions_newtitle" );
		EclRemoveButton ( "linkoptions_current" );
		EclRemoveButton ( "linkoptions_mission" );
		EclRemoveButton ( "linkoptions_new" );
		EclRemoveButton ( "linkoptions_red" );
		EclRemoveButton ( "linkoptions_green" );
		EclRemoveButton ( "linkoptions_blue" );
		EclRemoveButton ( "linkoptions_apply" );
		EclRemoveButton ( "linkoptions_applymission" );

	}

}

void LinkOptionsInterface::Update ()
{
}

bool LinkOptionsInterface::IsVisible () const
{

	return ( EclGetButton ( "linkoptions_title" ) != NULL );

}

int LinkOptionsInterface::ScreenID () const
{

	return SCREEN_LINKOPTIONS;

}
