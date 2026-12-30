
#include <GL/gl.h>

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "eclipse.h"
#include "gucci.h"
#include "vanbakel.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"

#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/gateway.h"
#include "world/computer/securitysystem.h"
#include "world/generator/numbergenerator.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/taskmanager/denial.h"

#include "mmgr.h"

// Computers of companies, they are looked after

#define DENIAL_WATCHED	( COMPUTER_TYPE_PUBLICACCESSSERVER | COMPUTER_TYPE_PUBLICSALESSERVER | \
						  COMPUTER_TYPE_PUBLICNETWORKACCESS | COMPUTER_TYPE_PUBLICBANKSERVER | \
						  COMPUTER_TYPE_INTERNALSERVICESMACHINE | COMPUTER_TYPE_CENTRALMAINFRAME | \
						  COMPUTER_TYPE_LAN | COMPUTER_TYPE_NAMESERVER | COMPUTER_TYPE_PROJECTSERVER )


void Denial::MainBoxDraw ( EclButton *button, bool highlighted, bool clicked )
{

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

	text_draw ( button, highlighted, clicked );

}

Denial::Denial () : UplinkTask ()
{

	strcpy ( clients, "x" );

}

Denial::~Denial ()
{
}

void Denial::GoClick ( EclButton *button )
{

	int pid;
	sscanf ( button->name, "%*s %d", &pid );

	Denial *task = (Denial *) SvbGetTask ( pid );
	task->status = ( task->status == DENIAL_STATUS_WAITING ) ? DENIAL_STATUS_STARTED : DENIAL_STATUS_WAITING;

}

bool Denial::IsInterfaceVisible ()
{

	char display [64];
	UplinkSnprintf ( display, sizeof ( display ), "denial_display %d", SvbLookupPID ( this ) );

	return ( EclGetButton ( display ) != NULL );

}

void Denial::ShowInterface ()
{

	if ( !IsInterfaceVisible () ) CreateInterface ();

	char go [64];
	char display [64];
	char close [64];
	char title [64];
	char lower [64];
	char box [64];

	int pid = SvbLookupPID ( this );
	UplinkSnprintf ( box, sizeof ( box ), "denial_box %d", pid );
	UplinkSnprintf ( lower, sizeof ( lower ), "denial_lower %d", pid );
	UplinkSnprintf ( title, sizeof ( title ), "denial_title %d", pid );
	UplinkSnprintf ( go, sizeof ( go ), "denial_go %d", pid );
	UplinkSnprintf ( display, sizeof ( display ), "denial_display %d", pid );
	UplinkSnprintf ( close, sizeof ( close ), "denial_close %d", pid );

	EclButtonBringToFront ( box );
	EclButtonBringToFront ( title );
	EclButtonBringToFront ( go );
	EclButtonBringToFront ( display );
	EclButtonBringToFront ( close );
	EclButtonBringToFront ( lower );

}

void Denial::CreateInterface ()
{

	if ( !IsInterfaceVisible () ) {

		char go [64];
		char display [64];
		char close [64];
		char title [64];
		char lower [64];
		char box [64];

		int pid = SvbLookupPID ( this );
		UplinkSnprintf ( box, sizeof ( box ), "denial_box %d", pid );
		UplinkSnprintf ( lower, sizeof ( lower ), "denial_lower %d", pid );
		UplinkSnprintf ( title, sizeof ( title ), "denial_title %d", pid );
		UplinkSnprintf ( go, sizeof ( go ), "denial_go %d", pid );
		UplinkSnprintf ( display, sizeof ( display ), "denial_display %d", pid );
		UplinkSnprintf ( close, sizeof ( close ), "denial_close %d", pid );

		EclRegisterButton ( 305, 430, 220, 60, " ", " ", box );
		EclRegisterButton ( 305, 430, 207, 15, "Denial", " ", title );
		EclRegisterButton ( 305, 476, 20, 15, "", "Deny Service", go );
		EclRegisterButton ( 325, 452, 185, 14, "Enter Target IP", "Type target IP here", display );
		EclRegisterButton ( 512, 430, 13, 13, "", "Close the Denial server", close );
		EclRegisterButton ( 325, 475, 200, 15, "0 Clients Online", " ", lower );

		button_assignbitmap ( go, "software/go.png" );
		EclRegisterButtonCallback ( go, GoClick );
		EclRegisterButtonCallbacks ( display, DisplayDraw, GoClick, button_click, button_highlight );
		button_assignbitmaps ( close, "close.png", "close_h.png", "close_c.png" );
		EclRegisterButtonCallback ( close, CloseClick );
		EclRegisterButtonCallback ( title, TitleClick );
		EclRegisterButtonCallbacks ( box, MainBoxDraw, NULL, NULL, NULL );

		EclMakeButtonEditable ( display );
		EclSetButtonClearCaption ( display, true );

	}

}

void Denial::RemoveInterface ()
{

	if ( IsInterfaceVisible () ) {

		char go [64];
		char display [64];
		char close [64];
		char title [64];
		char lower [64];
		char box [64];

		int pid = SvbLookupPID ( this );
		UplinkSnprintf ( box, sizeof ( box ), "denial_box %d", pid );
		UplinkSnprintf ( lower, sizeof ( lower ), "denial_lower %d", pid );
		UplinkSnprintf ( title, sizeof ( title ), "denial_title %d", pid );
		UplinkSnprintf ( go, sizeof ( go ), "denial_go %d", pid );
		UplinkSnprintf ( display, sizeof ( display ), "denial_display %d", pid );
		UplinkSnprintf ( close, sizeof ( close ), "denial_close %d", pid );

		EclRemoveButton ( box );
		EclRemoveButton ( title );
		EclRemoveButton ( go );
		EclRemoveButton ( display );
		EclRemoveButton ( close );
		EclRemoveButton ( lower );

	}

}

void Denial::MoveTo ( int x, int y, int time_ms )
{

	if ( IsInterfaceVisible () ) {

		char go [64];
		char display [64];
		char close [64];
		char title [64];
		char lower [64];
		char box [64];

		int pid = SvbLookupPID ( this );
		UplinkSnprintf ( box, sizeof ( box ), "denial_box %d", pid );
		UplinkSnprintf ( lower, sizeof ( lower ), "denial_lower %d", pid );
		UplinkSnprintf ( title, sizeof ( title ), "denial_title %d", pid );
		UplinkSnprintf ( go, sizeof ( go ), "denial_go %d", pid );
		UplinkSnprintf ( display, sizeof ( display ), "denial_display %d", pid );
		UplinkSnprintf ( close, sizeof ( close ), "denial_close %d", pid );

		EclRegisterMovement ( box, x, y, time_ms );
		EclRegisterMovement ( title, x, y, time_ms );
		EclRegisterMovement ( go, x, y + 45, time_ms );
		EclRegisterMovement ( display, x + 20, y + 22, time_ms );
		EclRegisterMovement ( close, x + 207, y, time_ms );
		EclRegisterMovement ( lower, x + 20, y + 45, time_ms );

	}

}

void Denial::Tick ( int n )
{

	if ( !IsInterfaceVisible () ) return;

	if ( status == DENIAL_STATUS_WAITING ) {

		// Count the bots

		char lowername [64];
		UplinkSnprintf ( lowername, sizeof ( lowername ), "denial_lower %d", SvbLookupPID ( this ) );
		EclButton *lower = EclGetButton ( lowername );
		UplinkAssert (lower);

		DArray <Computer *> *comps = game->GetWorld ()->computers.ConvertToDArray ();
		UplinkAssert (comps);

		int online = 0;

		for ( size_t i = 0; i < comps->size (); ++i ) {
			if ( comps->valid (i) ) {

				Computer *remotecomp = comps->get (i);
				UplinkAssert (remotecomp);
				if ( remotecomp->iTSR & 1 ) ++online;

			}
		}

		delete comps;

		char caption [64];
		UplinkSnprintf ( caption, sizeof ( caption ), "%d clients online", online );

		if ( strcmp ( clients, caption ) != 0 ) {

			EclRegisterCaptionChange ( lowername, caption );
			UplinkSnprintf ( clients, sizeof ( clients ), "%d clients online", online );

		}

	}
	else if ( status == DENIAL_STATUS_STARTED ) {

		char displayname [64];
		UplinkSnprintf ( displayname, sizeof ( displayname ), "denial_display %d", SvbLookupPID ( this ) );
		EclButton *button = EclGetButton ( displayname );
		UplinkAssert (button);

		char *ip = StripCarriageReturns ( button->caption );
		VLocation *vl = game->GetWorld ()->GetVLocation ( ip );

		if ( vl ) {

			DArray <Computer *> *comps = game->GetWorld ()->computers.ConvertToDArray ();
			Computer *comp = vl->GetComputer ();
			UplinkAssert (comps);

			// Fewer than five bots are not enough for any computer

			int strength = -5;

			for ( size_t i = 0; i < comps->size (); ++i ) {
				if ( comps->valid (i) ) {

					Computer *remotecomp = comps->get (i);
					UplinkAssert (remotecomp);

					if ( remotecomp->iTSR & 1 ) {

						// Companies find some of the bots and clean them

						if ( comp->TYPE & DENIAL_WATCHED )
							if ( NumberGenerator::RandomNumber ( 100 ) < 10 ) remotecomp->iTSR = 0;

						++strength;

					}

				}
			}

			delete comps;

			// Each security system holds some of them off

			bool sessionkey = false;

			for ( int i = 0; i < comp->security.NumSystems (); ++i ) {
				if ( comp->security.GetSystem (i)->TYPE == SECURITY_TYPE_SESSIONKEY )
					sessionkey = true;
				else
					strength -= (int) comp->security.GetSystem (i)->level;
			}

			if ( !comp->isexternallyopen )	strength /= 2;
			if ( sessionkey )				strength /= 2;

			if ( strength >= 0 ) {

				comp->SetIsRunning ( false );
				comp->RunTSR ( 2 );
				comp->LoadTSR ();
				EclRegisterCaptionChange ( button->name, "System Denied!" );

				if ( strcmp ( comp->name, "Gateway" ) == 0 ) {

					// The player's own gateway, it gets a new address

					comp->SetIsRunning ( true );
					game->GetWorld ()->GetPlayer ()->gateways.get (0)->GenerateNewID ();
					game->GetWorld ()->GetPlayer ()->GetConnection ()->Disconnect ();
					game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();
					game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 0 );

				}

			}
			else
				EclRegisterCaptionChange ( button->name, "Denial Failed" );

		}
		else
			EclRegisterCaptionChange ( displayname, "IP Not found" );

		delete [] ip;

		shown = time ( NULL );
		status = DENIAL_STATUS_SHOWING;
	}
	else if ( status == DENIAL_STATUS_SHOWING ) {

		if ( time ( NULL ) > shown + 5 ) {

			char displayname [64];
			UplinkSnprintf ( displayname, sizeof ( displayname ), "denial_display %d", SvbLookupPID ( this ) );
			EclRegisterCaptionChange ( displayname, "Enter Target IP" );
			EclSetButtonClearCaption ( displayname, true );
			status = DENIAL_STATUS_WAITING;

		}

	}
	else
		UplinkAbort ( "Unkown Status" );

}

