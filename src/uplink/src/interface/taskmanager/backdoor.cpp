#include <stdio.h>
#include <string.h>

#include "vanbakel.h"
#include "eclipse.h"
#include "gucci.h"
#include "soundgarden.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"

#include "game/game.h"

#include "world/world.h"
#include "world/player.h"
#include "world/connection.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/taskmanager/backdoor.h"

#include "mmgr.h"


static float const TICKS = 600.0f;


BackdoorTask::BackdoorTask () : PanelTask ( "backdoor", "Backdoor", "Leave an account on this system", 3 )
{

	installing = false;
	bounceid = 0;
	ticksdone = 0.0f;

}

void BackdoorTask::Stop ( char const *text )
{

	installing = false;
	SetProgress ( 0.0f );
	SetText ( text );

}

char const *BackdoorTask::Problem ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	if ( !player->IsConnected () ) return "Not connected";

	Computer *comp = player->GetRemoteHost ()->GetComputer ();
	UplinkAssert ( comp );

	if ( !Backdoors::Possible ( comp ) ) return "Error: No accounts";
	if ( game->GetInterface ()->GetRemoteInterface ()->security_level != 1 ) return "Error: Not admin";
	if ( game->GetWorld ()->plotgenerator.backdoors.Has ( comp->ip ) ) return "Already installed";
	return NULL;

}

void BackdoorTask::Start ()
{

	if ( installing ) return;

	char const *problem = Problem ();
	if ( problem ) {
		SetText ( problem );
		return;
	}

	Player *player = game->GetWorld ()->GetPlayer ();
	installing = true;
	bounceid = player->GetConnection ()->bounceid;
	ticksdone = 0.0f;
	if ( player->GetRemoteHost ()->GetComputer ()->security.IsRunning_Monitor () ) player->GetConnection ()->BeginTrace ();

	SetText ( "Installing..." );
	SgPlaySound ( "sounds/runsoftware.wav", true );

}

void BackdoorTask::Tick ( int n )
{

	if ( !installing || !IsInterfaceVisible () ) return;

	Player *player = game->GetWorld ()->GetPlayer ();

	if ( (unsigned long) player->GetConnection ()->bounceid != bounceid || Problem () ) {
		Stop ( "Failed" );
		return;
	}

	ticksdone += n;
	SetProgress ( ticksdone / TICKS );
	if ( ticksdone < TICKS ) return;

	game->GetWorld ()->plotgenerator.backdoors.Install ( player->GetRemoteHost ()->GetComputer (), version );
	Stop ( "Installed" );

}
