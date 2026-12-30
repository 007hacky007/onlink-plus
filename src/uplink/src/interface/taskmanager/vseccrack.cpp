
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "vanbakel.h"
#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"

#include "game/game.h"

#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/vsecscreen_interface.h"
#include "interface/taskmanager/vseccrack.h"

#include "mmgr.h"


VsecCrack::VsecCrack () : PanelTask ( "vseccrack", "VSEC Crack", "Attempt to bypass a VSEC system", 1 )
{

	stage = WAITING;
	ip [0] = '\0';
	removetime = 0;

}

VsecCrack::~VsecCrack ()
{

	VsecScreenInterface *lock = GetLock ();
	if ( lock ) lock->SetEnabled ( true );

}

VsecScreenInterface *VsecCrack::GetLock ()
{

	RemoteInterfaceScreen *screen = game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
	if ( !screen || screen->ScreenID () != SCREEN_VSECSCREEN ) return NULL;
	return (VsecScreenInterface *) screen;

}

void VsecCrack::Stop ( char const *text )
{

	stage = WAITING;
	ticksdone = 0.0f;
	SetProgress ( 0.0f );
	SetText ( text );

	VsecScreenInterface *lock = GetLock ();
	if ( lock ) lock->SetEnabled ( true );

}

void VsecCrack::Start ()
{

	if ( stage != WAITING ) return;

	if ( !GetLock () ) {
		SetText ( "No VSEC found." );
		return;
	}

	Player *player = game->GetWorld ()->GetPlayer ();
	UplinkStrncpy ( ip, player->remotehost, sizeof ( ip ) );

	// Every security system makes it slower

	Computer *comp = player->GetRemoteHost ()->GetComputer ();
	UplinkAssert (comp);

	stage = ANALYSING;
	ticksdone = 0.0f;
	numticksrequired = ( comp->security.NumSystems () + 1 ) * 50.0f;
	SetText ( "Analysing..." );

}

void VsecCrack::Tick ( int n )
{

	if ( !IsInterfaceVisible () || stage == WAITING ) return;

	if ( stage == FINISHED ) {
		if ( time (NULL) > removetime ) SvbRemoveTask ( SvbLookupPID ( this ) );
		return;
	}

	Player *player = game->GetWorld ()->GetPlayer ();

	if ( strcmp ( player->remotehost, ip ) != 0 ) {
		SvbRemoveTask ( SvbLookupPID ( this ) );
		return;
	}

	VsecScreenInterface *lock = GetLock ();

	if ( !lock ) {
		Stop ( "Connection to VSEC lost" );
		return;
	}

	ticksdone += n;

	if ( stage == ANALYSING ) {

		SetProgress ( ticksdone / numticksrequired / 3.0f );
		if ( ticksdone < numticksrequired ) return;

		if ( !lock->Hacked ) {
			Stop ( "Error: Unable to analyse" );
			return;
		}

		if ( lock->GridLocked ) {
			Stop ( lock->AllowedLock ? "Already open" : "Error: Lock is sealed" );
			return;
		}

		Computer *comp = player->GetRemoteHost ()->GetComputer ();
		UplinkAssert (comp);
		if ( comp->security.IsRunning_Monitor () ) player->GetConnection ()->BeginTrace ();

		// The later versions of the lock hold out longer

		char text [32];
		UplinkSnprintf ( text, sizeof ( text ), "Cracking...(v%d.0)", lock->type );
		SetText ( text );

		stage = CRACKING;
		ticksdone = 0.0f;
		numticksrequired = ( comp->security.NumSystems () + lock->type ) * ( version >= 2.0f ? 50.0f : 100.0f );
		lock->SetEnabled ( false );

	}
	else {

		SetProgress ( ( 1.0f + ticksdone / numticksrequired * 2.0f ) / 3.0f );

		if ( ticksdone < numticksrequired ) {
			if ( (int) ticksdone % 4 == 0 ) lock->Flicker ();
			return;
		}

		lock->Open ();
		lock->SetEnabled ( true );

		SetText ( "Finished." );
		stage = FINISHED;
		removetime = time (NULL) + 2;

	}

}
