
#include <stdio.h>
#include <string.h>

#include "eclipse.h"
#include "vanbakel.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/opengl_interface.h"

#include "game/game.h"

#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/taskmanager/taskmanager.h"
#include "interface/taskmanager/md5crack.h"

#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/computerscreen/computerscreen.h"

#include "mmgr.h"

// Computers that can be opened with the PC Force

#define MD5CRACK_COMPUTERS	( COMPUTER_TYPE_PERSONALCOMPUTER | COMPUTER_TYPE_GATEWAY | COMPUTER_TYPE_LIFTER | COMPUTER_TYPE_ACCESSCONTROL )


Md5Crack::Md5Crack ( int newTYPE ) : UplinkTask ()
{

	SetTYPE ( newTYPE );
	chosen = MD5CRACK_HASH_NONE;

}

Md5Crack::~Md5Crack ()
{
}

void Md5Crack::SetTYPE ( int newTYPE )
{

	TYPE = newTYPE;

}

bool Md5Crack::ShouldDraw ( int pid )
{

	Md5Crack *task = (Md5Crack *) SvbGetTask ( pid );
	if ( !task || task->status == MD5CRACK_WAITING ) return true;

	LocalInterface *li = game->GetInterface ()->GetLocalInterface ();
	UplinkTask *ut = game->GetInterface ()->GetTaskManager ()->GetTargetProgram ();

	if ( ( li && li->InScreen () == SCREEN_PCFORCE && EclGetButton ( "pcforce_readhash" ) ) ||
		 ( game->IsRunning () && ut && ut->GetPID () == pid ) )
		return true;

	return false;

}

void Md5Crack::ImageButtonDraw ( EclButton *button, bool highlighted, bool clicked )
{

	int pid;
	sscanf ( button->name, "%*s %d", &pid );

	if ( ShouldDraw ( pid ) ) imagebutton_draw ( button, highlighted, clicked );

}

bool Md5Crack::IsInterfaceVisible ()
{

	char border [128];
	sprintf ( border, "md5crack_border %d", SvbLookupPID ( this ) );

	return ( EclGetButton ( border ) != NULL );

}

void Md5Crack::SetTarget ( UplinkObject *uo, char const *uos, int uoi )
{

	if ( status == MD5CRACK_WAITING ) {

		if ( TYPE == MD5CRACK_HASH_READ )
			numticksrequired = 750;

		else if ( TYPE == MD5CRACK_HASH_WRITE )
			numticksrequired = 1500;

		// The administrator takes longer as long as the hash for writing is not known

		else if ( TYPE == MD5CRACK_HASH_ADMIN && strlen ( EclGetButton ( "pcforce_writehash" )->caption ) > 31 )
			numticksrequired = 30000;

		else if ( TYPE == MD5CRACK_HASH_ADMIN )
			numticksrequired = 3000;

		else
			numticksrequired = 6500;

		progress = 0;

		EclButton *button = EclGetButton ( uos );
		UplinkAssert (button);
		chosen = uoi;
		MoveTo ( button->x, button->y, 1000 );

		Computer *comp = game->GetInterface ()->GetRemoteInterface ()->GetComputerScreen ()->GetComputer ();
		UplinkAssert (comp);

	}

}

void Md5Crack::Tick ( int n )
{

	if ( IsInterfaceVisible () ) {

		int pid = SvbLookupPID ( this );
		char bar [128];
		sprintf ( bar, "md5crack_progress %d", pid );

		for ( int i = 0; i < n; ++i ) {

			if ( status == MD5CRACK_WAITING ) {

				if ( numticksrequired != 0 ) {

					if ( game->GetWorld ()->GetVLocation ( game->GetWorld ()->GetPlayer ()->remotehost )->GetComputer ()->TYPE & MD5CRACK_COMPUTERS ) {

						status = MD5CRACK_WORKING;
						EclRegisterCaptionChange ( bar, "Recovering hash...", 0 );

					}
					else {

						numticksrequired = 0;
						EclRegisterCaptionChange ( bar, "Error", 0 );

					}

				}

			}
			else if ( status == MD5CRACK_WORKING ) {

				if ( !game->GetWorld ()->GetPlayer ()->IsConnected () ) {
					SvbRemoveTask ( pid );
					return;
				}

				++progress;

				if ( EclGetButton ( bar ) ) {
					EclGetButton ( bar )->width = (int) ( 120 * ( progress / numticksrequired ) );
					EclDirtyButton ( bar );
				}

				if ( numticksrequired != 0 && progress >= numticksrequired ) {

					if ( chosen == TYPE ) {

						EclButton *hash = NULL;
						if ( chosen == MD5CRACK_HASH_READ )		hash = EclGetButton ( "pcforce_readhash" );
						if ( chosen == MD5CRACK_HASH_WRITE )	hash = EclGetButton ( "pcforce_writehash" );
						if ( chosen == MD5CRACK_HASH_ADMIN )	hash = EclGetButton ( "pcforce_adminhash" );
						if ( chosen == MD5CRACK_HASH_ROOT )		hash = EclGetButton ( "pcforce_roothash" );

						if ( hash ) {

							hash->SetCaption ( "Logging in..." );

							if ( chosen == MD5CRACK_HASH_ADMIN && strlen ( EclGetButton ( "pcforce_writehash" )->caption ) > 31 && EclGetButton ( bar ) )
								EclRegisterCaptionChange ( "pcforce_writehash", "Logging in..." );

						}
						else {

							// The window is closed, so open the access without it

							game->GetWorld ()->GetVLocation ( game->GetWorld ()->GetPlayer ()->remotehost )->GetComputer ()->RunTSR ( ( 0x100 << TYPE ) - 1 );
							game->GetWorld ()->GetVLocation ( game->GetWorld ()->GetPlayer ()->remotehost )->GetComputer ()->LoadTSR ();

						}

						status = MD5CRACK_DONE;
						if ( EclGetButton ( bar ) ) EclRegisterCaptionChange ( bar, "Finished" );

					}
					else {

						status = MD5CRACK_WAITING;
						numticksrequired = 0;
						if ( EclGetButton ( bar ) ) EclRegisterCaptionChange ( bar, "Failed." );

					}

				}

			}
			else if ( status == MD5CRACK_DONE && chosen == TYPE ) {

				// The administrator's password is watched

				if ( chosen == MD5CRACK_HASH_ADMIN )
					game->GetWorld ()->GetPlayer ()->GetConnection ()->BeginTrace ();

				SvbRemoveTask ( this );
				return;

			}

		}

	}

}

void Md5Crack::CreateInterface ()
{

	if ( !IsInterfaceVisible () ) {

		int pid = SvbLookupPID ( this );
		char title [128];
		char border [128];
		char bar [128];
		char closebutton [128];

		sprintf ( title, "md5crack_title %d", pid );
		sprintf ( border, "md5crack_border %d", pid );
		sprintf ( bar, "md5crack_progress %d", pid );
		sprintf ( closebutton, "md5crack_close %d", pid );

		char tooltip [128];

		if ( TYPE == MD5CRACK_HASH_NONE )		strcpy ( tooltip, "What the hell is this?" );
		if ( TYPE == MD5CRACK_HASH_READ )		strcpy ( tooltip, "md2 Crack" );
		if ( TYPE == MD5CRACK_HASH_WRITE )		strcpy ( tooltip, "md4 Crack" );
		if ( TYPE == MD5CRACK_HASH_ADMIN )		strcpy ( tooltip, "md5 Crack" );
		if ( TYPE == MD5CRACK_HASH_ROOT )		strcpy ( tooltip, "SHA-512 Crack" );

		EclRegisterButton ( 265, 450, 20, 15, "", tooltip, title );
		button_assignbitmap ( title, "software/go.png" );
		EclRegisterButtonCallbacks ( title, ImageButtonDraw, NULL, NULL, NULL );

		EclRegisterButton ( 285, 450, 120, 15, "", "", border );
		EclRegisterButtonCallbacks ( border, BorderDraw, BorderClick, button_click, button_highlight );

		EclRegisterButton ( 285, 450, 120, 13, "Select hash", "Shows the progress of the crack", bar );
		EclRegisterButtonCallbacks ( bar, ProgressDraw, BorderClick, button_click, button_highlight );

		EclRegisterButton ( 405, 450, 13, 13, "", "Close this cracker", closebutton );
		button_assignbitmaps ( closebutton, "close.png", "close_h.png", "close_c.png" );
		EclRegisterButtonCallbacks ( closebutton, ImageButtonDraw, CloseClick, NULL, NULL );

	}

}

void Md5Crack::RemoveInterface ()
{

	if ( IsInterfaceVisible () ) {

		int pid = SvbLookupPID ( this );
		char title [128];
		char border [128];
		char bar [128];
		char closebutton [128];

		sprintf ( title, "md5crack_title %d", pid );
		sprintf ( border, "md5crack_border %d", pid );
		sprintf ( bar, "md5crack_progress %d", pid );
		sprintf ( closebutton, "md5crack_close %d", pid );

		EclRemoveButton ( title );
		EclRemoveButton ( border );
		EclRemoveButton ( bar );
		EclRemoveButton ( closebutton );

	}

}

void Md5Crack::ShowInterface ()
{

	if ( !IsInterfaceVisible () ) CreateInterface ();

	int pid = SvbLookupPID ( this );
	char title [128];
	char border [128];
	char bar [128];
	char closebutton [128];

	UplinkSnprintf ( title, sizeof ( title ), "md5crack_title %d", pid );
	UplinkSnprintf ( border, sizeof ( border ), "md5crack_border %d", pid );
	UplinkSnprintf ( bar, sizeof ( bar ), "md5crack_progress %d", pid );
	UplinkSnprintf ( closebutton, sizeof ( closebutton ), "md5crack_close %d", pid );

	if ( ShouldDraw ( pid ) ) {

		EclButtonBringToFront ( title );
		EclButtonBringToFront ( border );
		EclButtonBringToFront ( bar );
		EclButtonBringToFront ( closebutton );

	}
	else {

		EclButtonSendToBack ( title );
		EclButtonSendToBack ( border );
		EclButtonSendToBack ( bar );
		EclButtonSendToBack ( closebutton );

	}

}

void Md5Crack::MoveTo ( int x, int y, int time_ms )
{

	UplinkTask::MoveTo ( x, y, time_ms );

	int pid = SvbLookupPID ( this );
	char title [128];
	char border [128];
	char bar [128];
	char closebutton [128];

	sprintf ( title, "md5crack_title %d", pid );
	sprintf ( border, "md5crack_border %d", pid );
	sprintf ( bar, "md5crack_progress %d", pid );
	sprintf ( closebutton, "md5crack_close %d", pid );

	EclRegisterMovement ( title, x, y, time_ms );
	EclRegisterMovement ( border, x + 20, y, time_ms );
	EclRegisterMovement ( bar, x + 20, y + 1, time_ms );
	EclRegisterMovement ( closebutton, x + 140, y + 1, time_ms );

	EclButtonBringToFront ( title );
	EclButtonBringToFront ( border );
	EclButtonBringToFront ( bar );
	EclButtonBringToFront ( closebutton );

}

