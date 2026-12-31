#include <stdio.h>

#include "vanbakel.h"
#include "eclipse.h"
#include "gucci.h"
#include "soundgarden.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/game.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"

#include "world/world.h"
#include "world/connection.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/logbank.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/generator/prototypes.h"

#include "interface/taskmanager/skeletonkey.h"

#include "mmgr.h"


SkeletonKey::SkeletonKey () : PanelTask ( "skeletonkey", "Skeleton Key", "Open the lock on the screen", 5 )
{
}

bool SkeletonKey::IsLock ( ComputerScreen *screen )
{

	if ( !screen || screen->nextpage == -1 ) return false;
	switch ( screen->GetOBJECTID () ) {
		case OID_PASSWORDSCREEN :
		case OID_USERIDSCREEN :
		case OID_CYPHERSCREEN :
		case OID_TOKENSCREEN :
		case OID_RETINASCREEN :
		case OID_VDPINSCREEN :
		case OID_VSECSCREEN :		return true;
		case OID_GENERICSCREEN :	return ( (GenericScreen *) screen )->SCREEN_TYPE == SCREEN_VOICEANALYSIS;
		default :					return false;
	}

}

void SkeletonKey::Tick ( int n )
{

	if ( !IsInterfaceVisible () ) return;

	char name [64];
	ButtonName ( name, sizeof ( name ), "title" );
	if ( !EclGetButton ( name ) ) return;
	SetProgress ( 1.0f );

}

void SkeletonKey::Start ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();
	Prototypes &prototypes = game->GetWorld ()->plotgenerator.prototypes;

	if ( prototypes.KeyUsesLeft () <= 0 ) {
		SetText ( "It is broken" );
		return;
	}
	ComputerScreen *screen = player->IsConnected () ? remote->GetComputerScreen () : NULL;
	if ( !IsLock ( screen ) ) {
		SetText ( "No lock here" );
		return;
	}

	Computer *comp = screen->GetComputer ();
	UplinkAssert ( comp );
	int const nextpage = screen->nextpage, kind = screen->GetOBJECTID ();

	// Those that keep a list of their visitors do it now as well

	if ( kind == OID_PASSWORDSCREEN || kind == OID_USERIDSCREEN ) {
		AccessLog *log = new AccessLog ();
		log->SetProperties ( &(game->GetWorld ()->date), player->GetConnection ()->GetGhost (), "PLAYER" );
		log->SetData1 ( kind == OID_USERIDSCREEN ? "User [admin] logged on (level 1)" : "Password authentication accepted" );
		comp->logbank.AddLog ( log );
	}
	if ( kind == OID_USERIDSCREEN || comp->security.IsRunning_Monitor () ) player->GetConnection ()->BeginTrace ();

	SgPlaySound ( "sounds/login.wav", false );
	remote->SetSecurity ( "Admin", 1 );
	remote->RunScreen ( nextpage, comp );

	prototypes.UseKey ();
	int const left = prototypes.KeyUsesLeft ();
	char text [32];
	UplinkSnprintf ( text, sizeof ( text ), left == 1 ? "%d use left" : "%d uses left", left );
	SetText ( left > 0 ? text : "It is broken" );

}
