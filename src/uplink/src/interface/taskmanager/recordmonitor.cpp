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
#include "world/generator/framing.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/taskmanager/recordmonitor.h"

#include "mmgr.h"


static float const TICKS = 600.0f;


RecordMonitor::RecordMonitor () : PanelTask ( "recordmonitor", "Record Monitor", "Watch your criminal record from here", 6 )
{

	installing = false;
	bounceid = 0;
	ticksdone = 0.0f;

}

void RecordMonitor::Stop ( char const *text )
{

	installing = false;
	SetProgress ( 0.0f );
	SetText ( text );

}

char const *RecordMonitor::Problem ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	if ( !player->IsConnected () ) return "Not connected";

	Computer *comp = player->GetRemoteHost ()->GetComputer ();
	UplinkAssert ( comp );

	if ( !Framing::IsDatabase ( comp ) ) return "Error: Wrong database";
	if ( game->GetInterface ()->GetRemoteInterface ()->security_level > 2 ) return "Error: No right to write";
	if ( game->GetWorld ()->plotgenerator.framing.Watching () ) return "Already watching";
	return NULL;

}

void RecordMonitor::Start ()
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

void RecordMonitor::Tick ( int n )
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

	game->GetWorld ()->plotgenerator.framing.Watch ();
	Stop ( "Watching" );

}
