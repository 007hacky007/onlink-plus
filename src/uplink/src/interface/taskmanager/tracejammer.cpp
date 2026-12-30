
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

#include "interface/taskmanager/tracejammer.h"

#include "mmgr.h"


TraceJammer::TraceJammer () : PanelTask ( "tracejammer", "Trace Jammer", "Hold up the trace on your connection", 2 )
{

	jamming = false;
	bounceid = 0;
	seconds = 0;

}

int TraceJammer::Seconds ( float version )
{

	return version >= 4.0f ? 60 : version >= 3.0f ? 40 : version >= 2.0f ? 25 : 15;

}

void TraceJammer::Start ()
{

	if ( jamming ) return;

	Connection *connection = game->GetWorld ()->GetPlayer ()->GetConnection ();

	if ( !connection->Connected () || !connection->TraceInProgress () ) {
		SetText ( "No trace found." );
		return;
	}

	if ( connection->jammed ) {
		SetText ( "Error: No effect" );
		return;
	}

	connection->jammed = true;
	bounceid = connection->bounceid;

	// The next step of the trace comes later by that much

	seconds = Seconds ( version );
	connection->nexttrace.AdvanceSecond ( seconds );
	until.SetDate ( &(game->GetWorld ()->date) );
	until.AdvanceSecond ( seconds );
	jamming = true;

	SetText ( "Jamming..." );
	SgPlaySound ( "sounds/runsoftware.wav", true );

}

void TraceJammer::Tick ( int n )
{

	if ( !jamming || !IsInterfaceVisible () ) return;

	Connection *connection = game->GetWorld ()->GetPlayer ()->GetConnection ();

	if ( connection->bounceid != bounceid || !connection->Connected () || game->GetWorld ()->date.After ( &until ) ) {
		jamming = false;
		SetProgress ( 0.0f );
		SetText ( "Finished." );
		return;
	}

	// The bar gets shorter

	int left = 0;
	Date date;
	date.SetDate ( &(game->GetWorld ()->date) );
	while ( left < seconds && !date.After ( &until ) ) {
		date.AdvanceSecond ( 1 );
		++left;
	}
	SetProgress ( (float) left / seconds );

}
