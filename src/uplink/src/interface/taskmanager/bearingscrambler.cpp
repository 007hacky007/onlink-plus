#include <string.h>

#include "vanbakel.h"
#include "eclipse.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"

#include "game/game.h"
#include "game/data/satellitedata.h"

#include "world/world.h"
#include "world/connection.h"
#include "world/player.h"
#include "world/generator/satellites.h"

#include "interface/taskmanager/bearingscrambler.h"

#include "mmgr.h"

static int const WIDTH = 170;
static int const ROW = 15;


BearingScrambler::BearingScrambler () : WindowTask ( "bearingscrambler", "Bearing Scrambler", WIDTH )
{

	helped = 0;
	any = false;

}

int BearingScrambler::Seconds ( float version )
{

	return SCRAMBLER_SECONDS [version >= 2.0f ? 1 : 0];

}

void BearingScrambler::CreateParts ()
{

	AddPart ( "gain", 0, 0, 13, WIDTH, ROW, "", "What a trace to your dish needs longer" );
	EclRegisterButtonCallbacks ( PartName ( "gain" ).c_str (), PanelDraw, NULL, NULL, NULL );
	AddPart ( "state", 0, 0, 13 + ROW, WIDTH, ROW, "", "Once for each connection" );
	EclRegisterButtonCallbacks ( PartName ( "state" ).c_str (), PanelDraw, NULL, NULL, NULL );

}

void BearingScrambler::Tick ( int n )
{

	if ( !IsInterfaceVisible () ) return;

	Connection *connection = game->GetWorld ()->GetPlayer ()->GetConnection ();
	bool const direct = TheSatellites ().Direct ();
	if ( direct && connection->TraceInProgress () && !( any && helped == connection->bounceid ) && !connection->scrambled ) {
		connection->nexttrace.AdvanceSecond ( Seconds ( version ) );
		connection->scrambled = true;
		helped = connection->bounceid;
		any = true;
	}

	char text [64];
	UplinkSnprintf ( text, sizeof ( text ), "A trace takes %d seconds more", Seconds ( version ) );
	SetText ( "gain", 0, text );
	SetText ( "state", 0, !direct ? "No line from your dish" : any && helped == connection->bounceid ? "False bearings are out" : "Waiting for a trace" );

}
