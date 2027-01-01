#include <string.h>

#include <algorithm>

#include "vanbakel.h"
#include "eclipse.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"

#include "game/game.h"
#include "game/data/satellitedata.h"

#include "world/world.h"
#include "world/generator/satellites.h"

#include "interface/taskmanager/linkbooster.h"

#include "mmgr.h"

static int const WIDTH = 150;
static int const ROW = 15;


static float Of ( float version )
{

	return LINK_BOOST [std::max ( 1, std::min ( 3, (int) version ) ) - 1];

}

LinkBooster::LinkBooster () : WindowTask ( "linkbooster", "Link Booster", WIDTH )
{
}

float LinkBooster::Factor ()
{

	float best = 1;
	LList <TaskWrapper *> *tasks = SvbGetTaskList ();
	for ( size_t i = 0; i < tasks->size (); ++i )
		if ( tasks->valid (i) && strcmp ( tasks->get (i)->name, "Link_Booster" ) == 0 ) best = std::max ( best, Of ( ( (UplinkTask *) tasks->get (i)->task )->version ) );
	return best;

}

void LinkBooster::CreateParts ()
{

	AddPart ( "gain", 0, 0, 13, WIDTH, ROW, "", "What a line over a satellite gains" );
	EclRegisterButtonCallbacks ( PartName ( "gain" ).c_str (), PanelDraw, NULL, NULL, NULL );
	AddPart ( "speed", 0, 0, 13 + ROW, WIDTH, ROW, "", "What the line can carry now" );
	EclRegisterButtonCallbacks ( PartName ( "speed" ).c_str (), PanelDraw, NULL, NULL, NULL );

}

void LinkBooster::Tick ( int n )
{

	if ( !IsInterfaceVisible () ) return;

	char text [64];
	UplinkSnprintf ( text, sizeof ( text ), "%d%% faster", (int) ( ( Of ( version ) - 1 ) * 100 + 0.5f ) );
	SetText ( "gain", 0, text );
	int const speed = (int) ( TheSatellites ().Speed () + 0.5f );
	if ( speed )	UplinkSnprintf ( text, sizeof ( text ), "%d MB/s", speed );
	else			UplinkStrncpy ( text, "No satellite", sizeof ( text ) );
	SetText ( "speed", 0, text );

}
