
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <time.h>

#include "vanbakel.h"
#include "eclipse.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/opengl_interface.h"

#include "game/game.h"

#include "options/options.h"

#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/vdpinscreen_interface.h"
#include "interface/taskmanager/vdpincrack.h"

#include "mmgr.h"


VdpinCrack::VdpinCrack () : UplinkTask ()
{

	target = NULL;
	targetlevel = 0;
	finishtime = 0;

}

VdpinCrack::~VdpinCrack ()
{

	VdpinScreenInterface *lock = GetLock ();
	if ( lock ) lock->Enable ();

}

VdpinScreenInterface *VdpinCrack::GetLock ()
{

	RemoteInterfaceScreen *screen = game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
	if ( !screen || screen->ScreenID () != SCREEN_VDPINSCREEN ) return NULL;
	return (VdpinScreenInterface *) screen;

}

void VdpinCrack::Stop ( char const *text )
{

	char bprogress [64];
	UplinkSnprintf ( bprogress, sizeof ( bprogress ), "vdpincrack_progress %d", SvbLookupPID ( this ) );
	EclRegisterCaptionChange ( bprogress, text );
	EclGetButton ( bprogress )->width = 0;
	EclDirtyButton ( bprogress );

	ticksdone = 0.0f;
	progress = 0.0f;
	status = 0;

	VdpinScreenInterface *lock = GetLock ();
	if ( lock ) lock->Enable ();

}

void VdpinCrack::GoClick ( EclButton *button )
{

	UplinkAssert (button);

	int pid;
	sscanf ( button->name, "%*s %d", &pid );
	VdpinCrack *thistask = (VdpinCrack *) SvbGetTask ( pid );

	if ( thistask->status == 0 ) {

		thistask->status = 1;
		thistask->finishtime = (int) ( EclGetAccurateTime () + 8000 );
		thistask->progress = 1.0f;

		char bprogress [64];
		sprintf ( bprogress, "vdpincrack_progress %d", pid );

		if ( game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ()->ScreenID () == SCREEN_VDPINSCREEN ) {

			VdpinScreenInterface *vsi = (VdpinScreenInterface *) game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
			UplinkAssert (vsi);

			EclRegisterCaptionChange ( bprogress, "Analysing..." );

			int pid;
			sscanf ( button->name, "%*s %d", &pid );

			strncpy ( thistask->ip, game->GetWorld ()->GetPlayer ()->remotehost, sizeof ( thistask->ip ) );

			// Every security system makes it slower

			VLocation *vl = game->GetWorld ()->GetVLocation ( thistask->ip );
			UplinkAssert (vl);
			Computer *comp = vl->GetComputer ();
			UplinkAssert (comp);

			thistask->numticksrequired = std::max ( 1, comp->security.NumSystems () ) * 50.0f;

		}
		else {

			EclRegisterCaptionChange ( bprogress, "No VDPIN found." );
			thistask->status = 0;
			thistask->progress = 0.0f;

		}

	}

}

void VdpinCrack::Tick ( int n )
{

	if ( !IsInterfaceVisible () || progress == 0.0f ) return;

	// Stop when the player leaves the computer

	if ( strcmp ( game->GetWorld ()->GetPlayer ()->remotehost, ip ) != 0 ) {
		SvbRemoveTask ( SvbLookupPID ( this ) );
		return;
	}

	if ( progress == 3.0f ) {
		if ( time (NULL) > removetime ) SvbRemoveTask ( SvbLookupPID ( this ) );
		return;
	}

	// The lights may be gone already, when somebody else has put them out

	VdpinScreenInterface *lock = GetLock ();

	if ( !lock ) {
		Stop ( "Connection to VDPIN lost" );
		return;
	}

	char bprogress [64];
	UplinkSnprintf ( bprogress, sizeof ( bprogress ), "vdpincrack_progress %d", SvbLookupPID ( this ) );

	ticksdone += 1.0f;

	if ( progress == 1.0f ) {

		// Look at the lock

		EclGetButton ( bprogress )->width = (int) ( ticksdone / numticksrequired * 40.0f );
		EclDirtyButton ( bprogress );

		if ( ticksdone < numticksrequired ) return;

		if ( !lock->Hacked ) {
			Stop ( "Error: Unable to analyse" );
			return;
		}

		if ( lock->GridLocked ) {
			Stop ( "Already open" );
			return;
		}

		// More states of the lights need a later version

		int const level = lock->HackDiff >= 500 ? 3 : lock->HackDiff >= 250 ? 2 : 1;

		if ( version < level ) {
			Stop ( "Error: Too complex" );
			return;
		}

		char text [32];
		UplinkSnprintf ( text, sizeof ( text ), "Cracking...(Level %d)", level );
		EclRegisterCaptionChange ( bprogress, text );
		lock->Disable ();

		VLocation *vl = game->GetWorld ()->GetVLocation ( ip );
		UplinkAssert (vl);
		Computer *comp = vl->GetComputer ();
		UplinkAssert (comp);

		progress = 2.0f;
		ticksdone = 0.0f;
		numticksrequired = std::max ( 1, comp->security.NumSystems () ) * 100.0f;

		if ( comp->security.IsRunning_Monitor () )
			game->GetWorld ()->GetPlayer ()->GetConnection ()->BeginTrace ();

	}
	else {

		// Flicker, then switch all lights off

		EclGetButton ( bprogress )->width = (int) ( ticksdone / numticksrequired * 80.0f + 40.0f );
		EclDirtyButton ( bprogress );

		if ( ticksdone < numticksrequired ) {
			if ( (int) ticksdone % 4 == 0 && !lock->GridLocked ) {
				lock->StartForce ();
				lock->UpdateGrid ();
			}
			return;
		}

		lock->Force ();
		lock->Enable ();

		EclRegisterCaptionChange ( bprogress, "Finished." );
		progress = 3.0f;
		removetime = time (NULL) + 2;

	}

}

void VdpinCrack::CreateInterface ()
{

	if ( !IsInterfaceVisible () ) {

		int pid = SvbLookupPID ( this );

		char title [128];
		char border [128];
		char progress [128];
		char close [128];
		sprintf ( title, "vdpincrack_title %d", pid );
		sprintf ( border, "vdpincrack_border %d", pid );
		sprintf ( progress, "vdpincrack_progress %d", pid );
		sprintf ( close, "vdpincrack_close %d", pid );

		int y = app->GetOptions ()->GetOptionValue ( "graphics_screenheight" ) - 108;

		EclRegisterButton ( 265, y, 20, 15, "", "Attempt to bypass a VDPIN system", title );
		button_assignbitmap ( title, "software/go.png" );
		EclRegisterButtonCallback ( title, GoClick );

		EclRegisterButton ( 285, y, 120, 15, "", "", border );
		EclRegisterButtonCallbacks ( border, BorderDraw, NULL, NULL, NULL );

		EclRegisterButton ( 285, y + 1, 0, 13, "VDPIN Crack", "Shows the progress of the bypass", progress );
		EclRegisterButtonCallbacks ( progress, ProgressDraw, NULL, NULL, NULL );

		EclRegisterButton ( 405, y + 1, 13, 13, "", "Close VDPIN Crack", close );
		button_assignbitmaps ( close, "close.png", "close_h.png", "close_c.png" );
		EclRegisterButtonCallback ( close, CloseClick );

	}

}

void VdpinCrack::RemoveInterface ()
{

	if ( IsInterfaceVisible () ) {

		int pid = SvbLookupPID ( this );

		char title [128];
		char border [128];
		char progress [128];
		char close [128];
		sprintf ( title, "vdpincrack_title %d", pid );
		sprintf ( border, "vdpincrack_border %d", pid );
		sprintf ( progress, "vdpincrack_progress %d", pid );
		sprintf ( close, "vdpincrack_close %d", pid );

		EclRemoveButton ( title );
		EclRemoveButton ( border );
		EclRemoveButton ( progress );
		EclRemoveButton ( close );

	}

}

void VdpinCrack::ShowInterface ()
{

	if ( !IsInterfaceVisible () ) CreateInterface ();

	int pid = SvbLookupPID ( this );

	char title [128];
	char border [128];
	char progress [128];
	char close [128];
	sprintf ( title, "vdpincrack_title %d", pid );
	sprintf ( border, "vdpincrack_border %d", pid );
	sprintf ( progress, "vdpincrack_progress %d", pid );
	sprintf ( close, "vdpincrack_close %d", pid );

	EclButtonBringToFront ( title );
	EclButtonBringToFront ( border );
	EclButtonBringToFront ( progress );
	EclButtonBringToFront ( close );

}

bool VdpinCrack::IsInterfaceVisible ()
{

	int pid = SvbLookupPID ( this );
	char title [128];
	sprintf ( title, "vdpincrack_title %d", pid );

	return ( EclGetButton ( title ) != 0 );

}
