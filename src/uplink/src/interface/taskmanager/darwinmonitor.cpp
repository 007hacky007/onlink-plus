
#include <GL/gl.h>

#include <stdio.h>
#include <string.h>

#include "eclipse.h"
#include "gucci.h"
#include "vanbakel.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/opengl_interface.h"

#include "interface/interface.h"
#include "interface/taskmanager/darwinmonitor.h"

#include "options/options.h"

#include "game/game.h"

#include "world/world.h"
#include "world/darwinia.h"

#include "mmgr.h"


// As in the order of the islands and of their states in Darwinia

static char const *locations [] = {
									"Garden",
									"Containment",
									"Mine",
									"Generator",
									"Yard",
									"Escort",
									"Receiver",
									"Pattern_Buffer",
									"Biosphere",
									"Temple"
								  };

static char const *shownstatus [] = { "Online", "Virus Detected", "Destroyed" };

int DarwinMonitor::selectedIndex = 0;


DarwinMonitor::DarwinMonitor () : UplinkTask ()
{
}

DarwinMonitor::~DarwinMonitor ()
{
}

void DarwinMonitor::LeftClick ( EclButton *button )
{

	int pid;
	sscanf ( button->name, "%*s %d", &pid );

	if ( selectedIndex > 0 ) {

		--selectedIndex;

		char selected [64];
		sprintf ( selected, "darwinmonitor_selected %d", pid );
		EclRegisterCaptionChange ( selected, locations [selectedIndex] );

	}

}

void DarwinMonitor::RightClick ( EclButton *button )
{

	int pid;
	sscanf ( button->name, "%*s %d", &pid );

	if ( selectedIndex < DARWINIA_NUMISLANDS - 1 ) {

		++selectedIndex;

		char selected [64];
		sprintf ( selected, "darwinmonitor_selected %d", pid );
		EclRegisterCaptionChange ( selected, locations [selectedIndex] );

	}

}

void DarwinMonitor::SquadClick ( EclButton *button )
{

	game->GetWorld ()->plotgenerator.darwinia->InsertSquad ( selectedIndex );

}

void DarwinMonitor::EngineerClick ( EclButton *button )
{

	game->GetWorld ()->plotgenerator.darwinia->InsertEngineer ( selectedIndex );

}

void DarwinMonitor::MoveTo ( int x, int y, int time_ms )
{

	int pid = SvbLookupPID ( this );

	char box [128];
	sprintf ( box, "darwinmonitor %d", pid );
	EclRegisterMovement ( box, x, y, time_ms );

	char closebutton [64];
	sprintf ( closebutton, "darwinmonitor_close %d", pid );
	EclRegisterMovement ( closebutton, x + 457, y - 14, time_ms );

	char title [64];
	sprintf ( title, "darwinmonitor_title %d", pid );
	EclRegisterMovement ( title, x, y - 14, time_ms );

	if ( version >= 2.0 ) {

		char left [64];
		sprintf ( left, "darwinmonitor_left %d", pid );
		EclRegisterMovement ( left, x, y + 291, time_ms );

		char selected [64];
		sprintf ( selected, "darwinmonitor_selected %d", pid );
		EclRegisterMovement ( selected, x + 15, y + 291, time_ms );

		char right [64];
		sprintf ( right, "darwinmonitor_right %d", pid );
		EclRegisterMovement ( right, x + 115, y + 291, time_ms );

		char squad [64];
		sprintf ( squad, "darwinmonitor_squad %d", pid );
		EclRegisterMovement ( squad, x + 145, y + 291, time_ms );

		char engineer [64];
		sprintf ( engineer, "darwinmonitor_engineer %d", pid );
		EclRegisterMovement ( engineer, x + 200, y + 291, time_ms );

	}

}

void DarwinMonitor::ShowInterface ()
{

	if ( !IsInterfaceVisible () ) CreateInterface ();

	int pid = SvbLookupPID ( this );

	char box [128];
	sprintf ( box, "darwinmonitor %d", pid );
	EclButtonBringToFront ( box );

	char closebutton [64];
	sprintf ( closebutton, "darwinmonitor_close %d", pid );
	EclButtonBringToFront ( closebutton );

	char title [64];
	sprintf ( title, "darwinmonitor_title %d", pid );
	EclButtonBringToFront ( title );

}

bool DarwinMonitor::IsInterfaceVisible ()
{

	char box [128];
	sprintf ( box, "darwinmonitor %d", SvbLookupPID ( this ) );

	return ( EclGetButton ( box ) != NULL );

}

void DarwinMonitor::Tick ( int n )
{

	if ( IsInterfaceVisible () ) {

		char box [32];
		sprintf ( box, "darwinmonitor %d", SvbLookupPID ( this ) );
		EclDirtyButton ( box );

	}

}

void DarwinMonitor::DarwinMonitorDraw ( EclButton *button, bool highlighted, bool clicked )
{

	int pid;
	sscanf ( button->name, "%*s %d", &pid );
	DarwinMonitor *ual = (DarwinMonitor *) SvbGetTask ( pid );
	UplinkAssert (ual);

	glBegin ( GL_QUADS );
		glColor3ub ( 8, 20, 0 );
		glVertex2i ( button->x, button->y + button->height );
		glColor3ub ( 8, 20, 124 );
		glVertex2i ( button->x, button->y );
		glColor3ub ( 8, 20, 0 );
		glVertex2i ( button->x + button->width, button->y );
		glColor3ub ( 8, 20, 124 );
		glVertex2i ( button->x + button->width, button->y + button->height );
	glEnd ();

	glColor3ub ( 81, 138, 215 );
	border_draw ( button );

	int screenheight = app->GetOptions ()->GetOptionValue ( "graphics_screenheight" );
	glScissor ( button->x, screenheight - ( button->y + button->height ), button->width, button->height );
	glEnable ( GL_SCISSOR_TEST );

	// One line for each island

	glColor3f ( 1.0f, 1.0f, 1.0f );
	GciDrawText ( button->x + 10, button->y + 15, "Island" );
	GciDrawText ( button->x + 100, button->y + 15, "Status" );
	GciDrawText ( button->x + 190, button->y + 15, "Green" );
	GciDrawText ( button->x + 235, button->y + 15, "Red" );
	GciDrawText ( button->x + 280, button->y + 15, "Squads" );
	GciDrawText ( button->x + 325, button->y + 15, "Engineers" );
	GciDrawText ( button->x + 390, button->y + 15, "Incubators" );

	char text [64];

	for ( int i = 0; i < DARWINIA_NUMISLANDS; ++i ) {

		int y = ( i + 1 ) * 20;

		if ( selectedIndex == i )	glColor3f ( 1.0f, 1.0f, 0.0f );
		else						glColor3f ( 1.0f, 1.0f, 1.0f );

		GciDrawText ( button->x + 10, button->y + 15 + y, locations [i] );

		int state = game->GetWorld ()->plotgenerator.darwinia->GetStatus ( i );
		GciDrawText ( button->x + 100, button->y + 15 + y, shownstatus [state] );

		if ( state != ISLAND_STATUS_DELETED ) {

			sprintf ( text, "%d", game->GetWorld ()->plotgenerator.darwinia->GetGreenPopulation ( i ) );
			GciDrawText ( button->x + 190, button->y + 15 + y, text );

			sprintf ( text, "%d", game->GetWorld ()->plotgenerator.darwinia->GetRedPopulation ( i ) );
			GciDrawText ( button->x + 235, button->y + 15 + y, text );

			sprintf ( text, "%d", game->GetWorld ()->plotgenerator.darwinia->GetSquads ( i ) );
			GciDrawText ( button->x + 280, button->y + 15 + y, text );

			sprintf ( text, "%d", game->GetWorld ()->plotgenerator.darwinia->GetEngineers ( i ) );
			GciDrawText ( button->x + 325, button->y + 15 + y, text );

			sprintf ( text, "%d", game->GetWorld ()->plotgenerator.darwinia->GetIncubators ( i ) );
			GciDrawText ( button->x + 390, button->y + 15 + y, text );

		}

	}

	glColor3f ( 1.0f, 1.0f, 1.0f );
	GciDrawText ( button->x + 10, button->y + 235, "Unknown" );
	GciDrawText ( button->x + 100, button->y + 235, "Destroyed" );

	int souls = game->GetWorld ()->plotgenerator.darwinia->GetSouls ();
	int processed = game->GetWorld ()->plotgenerator.darwinia->GetProcessedSouls ();

	sprintf ( text, "Free Souls: %d", souls );
	GciDrawText ( button->x + 10, button->y + 255, text );
	sprintf ( text, "Processed Souls: %d", processed );
	GciDrawText ( button->x + 190, button->y + 255, text );

	float infection = game->GetWorld ()->plotgenerator.darwinia->GetPatternInfection ();
	if ( infection > 0.0 )	sprintf ( text, "Pattern Infection: %d%%", (int) ( infection * 100.0 ) );
	else					strcpy ( text, "Pattern Stable" );
	GciDrawText ( button->x + 10, button->y + 275, text );

	glDisable ( GL_SCISSOR_TEST );

}

void DarwinMonitor::CreateInterface ()
{

	if ( !IsInterfaceVisible () ) {

		int pid = SvbLookupPID ( this );

		char box [32];
		sprintf ( box, "darwinmonitor %d", pid );
		EclRegisterButton ( 100, 100, 470, 290, "", "", box );
		EclRegisterButtonCallbacks ( box, DarwinMonitorDraw, NULL, button_click, button_highlight );
		EclRegisterCaptionChange ( box, "Darwinia Monitor" );

		char title [64];
		sprintf ( title, "darwinmonitor_title %d", pid );
		EclRegisterButton ( 100, 86, 457, 14, "Darwin Research Associates Project Monitor", "Click to move this tool", title );
		EclRegisterButtonCallback ( title, TitleClick );

		char closebutton [64];
		sprintf ( closebutton, "darwinmonitor_close %d", pid );
		EclRegisterButton ( 557, 86, 13, 13, "X", "Close the Monitor", closebutton );
		button_assignbitmaps ( closebutton, "close.png", "close_h.png", "close_c.png" );
		EclRegisterButtonCallback ( closebutton, CloseClick );

		if ( version >= 2.0 ) {

			char left [64];
			sprintf ( left, "darwinmonitor_left %d", pid );
			EclRegisterButton ( 100, 391, 15, 15, "<<", "Select Previous Island", left );
			EclRegisterButtonCallback ( left, LeftClick );

			char selected [64];
			sprintf ( selected, "darwinmonitor_selected %d", pid );
			EclRegisterButton ( 115, 391, 100, 15, "Garden", "Selected Island", selected );
			EclRegisterButtonCallbacks ( selected, textbutton_draw, NULL, NULL, NULL );

			char right [64];
			sprintf ( right, "darwinmonitor_right %d", pid );
			EclRegisterButton ( 215, 391, 15, 15, ">>", "Select Next Island", right );
			EclRegisterButtonCallback ( right, RightClick );

			char squad [64];
			sprintf ( squad, "darwinmonitor_squad %d", pid );
			EclRegisterButton ( 245, 391, 50, 15, "Squad", "Deploy Squad", squad );
			EclRegisterButtonCallback ( squad, SquadClick );

			char engineer [64];
			sprintf ( engineer, "darwinmonitor_engineer %d", pid );
			EclRegisterButton ( 300, 391, 50, 15, "Engineer", "Deploy Engineer", engineer );
			EclRegisterButtonCallback ( engineer, EngineerClick );

		}

	}

}

void DarwinMonitor::RemoveInterface ()
{

	if ( IsInterfaceVisible () ) {

		int pid = SvbLookupPID ( this );

		char box [128];
		sprintf ( box, "darwinmonitor %d", pid );
		EclRemoveButton ( box );

		char closebutton [64];
		sprintf ( closebutton, "darwinmonitor_close %d", pid );
		EclRemoveButton ( closebutton );

		char title [64];
		sprintf ( title, "darwinmonitor_title %d", pid );
		EclRemoveButton ( title );

		if ( version >= 2.0 ) {

			char left [64];
			sprintf ( left, "darwinmonitor_left %d", pid );
			EclRemoveButton ( left );

			char selected [64];
			sprintf ( selected, "darwinmonitor_selected %d", pid );
			EclRemoveButton ( selected );

			char right [64];
			sprintf ( right, "darwinmonitor_right %d", pid );
			EclRemoveButton ( right );

			char squad [64];
			sprintf ( squad, "darwinmonitor_squad %d", pid );
			EclRemoveButton ( squad );

			char engineer [64];
			sprintf ( engineer, "darwinmonitor_engineer %d", pid );
			EclRemoveButton ( engineer );

		}

	}

}

