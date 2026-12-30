
#include "vanbakel.h"
#include "eclipse.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"

#include "game/game.h"

#include "world/world.h"
#include "world/connection.h"
#include "world/player.h"
#include "world/generator/routes.h"

#include "interface/taskmanager/latencymasker.h"

#include "mmgr.h"

static int const WIDTH = 150;
static int const ROW = 15;


LatencyMasker::LatencyMasker () : WindowTask ( "latencymasker", "Latency Masker", WIDTH )
{
}

void LatencyMasker::CreateParts ()
{

	AddPart ( "hides", 0, 0, 13, WIDTH, ROW, "", "What it takes away from the time of your route" );
	EclRegisterButtonCallbacks ( PartName ( "hides" ).c_str (), PanelDraw, NULL, NULL, NULL );
	AddPart ( "route", 0, 0, 13 + ROW, WIDTH, ROW, "", "The time of your route, and what the other side sees" );
	EclRegisterButtonCallbacks ( PartName ( "route" ).c_str (), PanelDraw, NULL, NULL, NULL );

}

void LatencyMasker::Tick ( int n )
{

	if ( !IsInterfaceVisible () ) return;

	char text [64];
	UplinkSnprintf ( text, sizeof ( text ), "Hides %d ms", (int) version * 100 );
	SetText ( "hides", 0, text );

	Connection *connection = game->GetWorld ()->GetPlayer ()->GetConnection ();
	if ( connection->GetSize () < 2 )	UplinkStrncpy ( text, "No route", sizeof ( text ) );
	else								UplinkSnprintf ( text, sizeof ( text ), "%d ms, seen %d ms", Routes::Delay ( connection ), Routes::Shown ( connection ) );
	SetText ( "route", 0, text );

}
