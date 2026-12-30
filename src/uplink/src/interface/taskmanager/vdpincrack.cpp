
#include <stdio.h>
#include <string.h>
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

	if ( game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ()->ScreenID () == SCREEN_VDPINSCREEN ) {

		VdpinScreenInterface *vsi = (VdpinScreenInterface *) game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
		UplinkAssert (vsi);
		vsi->Enable ();

	}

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

			thistask->numticksrequired = comp->security.NumSystems () * 50.0f;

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

	if ( !IsInterfaceVisible () ) return;

	// Stop when the player leaves the computer

	if ( progress == 0.0f || strcmp ( game->GetWorld ()->GetPlayer ()->remotehost, ip ) == 0 ) {

		int pid = SvbLookupPID ( this );
		char bprogress [128];
		UplinkSnprintf ( bprogress, sizeof ( bprogress ), "vdpincrack_progress %d", pid );

		if ( progress == 0.0f ) return;

		if ( progress == 1.0f ) {

			// Look at the lock

			ticksdone += 1.0f;
			EclGetButton ( bprogress )->width = (int) ( ticksdone / numticksrequired * 40.0f );
			EclDirtyButton ( bprogress );

			if ( ticksdone >= numticksrequired ) {

				VdpinScreenInterface *vsi = (VdpinScreenInterface *) game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
				UplinkAssert (vsi);

				if ( vsi->Hacked ) {

					progress = 2.0f;

					VLocation *vl = game->GetWorld ()->GetVLocation ( ip );
					UplinkAssert (vl);
					Computer *comp = vl->GetComputer ();
					UplinkAssert (comp);

					if ( vsi->HackDiff >= 500 ) {

						if ( version >= 3.0f ) {
							EclRegisterCaptionChange ( bprogress, "Cracking...(Level 3)" );
							vsi->Disable ();
						}
						else {
							EclRegisterCaptionChange ( bprogress, "Error: Too complex" );
							ticksdone = 0.0f;
							progress = 0.0f;
							status = 0;
						}

					}
					else if ( vsi->HackDiff >= 250 ) {

						if ( version >= 2.0f ) {
							EclRegisterCaptionChange ( bprogress, "Cracking...(Level 2)" );
							vsi->Disable ();
						}
						else {
							EclRegisterCaptionChange ( bprogress, "Error: Too complex" );
							ticksdone = 0.0f;
							progress = 0.0f;
							status = 0;
						}

					}
					else {

						EclRegisterCaptionChange ( bprogress, "Cracking...(Level 1)" );
						vsi->Disable ();

					}

					numticksrequired = comp->security.NumSystems () * 100.0f;
					ticksdone = 0.0f;

					if ( comp->security.IsRunning_Monitor () )
						game->GetWorld ()->GetPlayer ()->GetConnection ()->BeginTrace ();

				}
				else {

					ticksdone = 0.0f;
					progress = 0.0f;
					status = 0;
					EclRegisterCaptionChange ( bprogress, "Error: Unable to analyse" );

				}

			}

		}
		else if ( progress == 2.0f ) {

			// Flicker, then switch all lights off

			ticksdone += 1.0f;
			EclGetButton ( bprogress )->width = (int) ( ticksdone / numticksrequired * 80.0f + 40.0f );
			EclDirtyButton ( bprogress );

			if ( (int) ticksdone % 4 == 0 ) {

				VLocation *vl = game->GetWorld ()->GetVLocation ( ip );
				UplinkAssert (vl);
				Computer *comp = vl->GetComputer ();
				UplinkAssert (comp);
				VdpinScreenInterface *vsi = (VdpinScreenInterface *) game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
				UplinkAssert (vsi);

				vsi->StartForce ();
				vsi->UpdateGrid ();

			}

			if ( ticksdone >= numticksrequired ) {

				VLocation *vl = game->GetWorld ()->GetVLocation ( ip );
				UplinkAssert (vl);
				Computer *comp = vl->GetComputer ();
				UplinkAssert (comp);
				VdpinScreenInterface *vsi = (VdpinScreenInterface *) game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
				UplinkAssert (vsi);

				vsi->Force ();

				EclRegisterCaptionChange ( bprogress, "Finished." );
				progress = 3.0f;
				removetime = time (NULL) + 2;

			}

		}
		else if ( progress == 3.0f ) {

			VdpinScreenInterface *vsi = (VdpinScreenInterface *) game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
			UplinkAssert (vsi);
			vsi->Enable ();

			if ( time (NULL) > removetime )
				SvbRemoveTask ( SvbLookupPID ( this ) );

		}

	}
	else
		SvbRemoveTask ( SvbLookupPID ( this ) );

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
