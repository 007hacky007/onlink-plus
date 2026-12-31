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
#include "world/connection.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/generator/relations.h"

#include "interface/taskmanager/smalltools.h"

#include "mmgr.h"

static int const WIDTH = 150;
static int const ROW = 15;


static bool Running ( char const *name )
{

	LList <TaskWrapper *> *tasks = SvbGetTaskList ();
	for ( size_t i = 0; i < tasks->size (); ++i )
		if ( tasks->valid (i) && strcmp ( tasks->get (i)->name, name ) == 0 ) return true;
	return false;

}

// ============================================================================


NightShift::NightShift () : WindowTask ( "nightshift", "Night Shift", WIDTH )
{
}

bool NightShift::Runs ()
{

	return Running ( "Night_Shift" );

}

void NightShift::CreateParts ()
{

	AddPart ( "status", 0, 0, 13, WIDTH, ROW, "", "No administrator logs in as long as this runs" );
	EclRegisterButtonCallbacks ( PartName ( "status" ).c_str (), PanelDraw, NULL, NULL, NULL );

}

void NightShift::Tick ( int n )
{

	if ( IsInterfaceVisible () ) SetText ( "status", 0, game->GetWorld ()->GetPlayer ()->IsConnected () ? "Administrator off duty" : "Not connected" );

}

// ============================================================================


LongEar::LongEar () : WindowTask ( "longear", "Long Ear", WIDTH )
{
}

bool LongEar::Runs ()
{

	return Running ( "Long_Ear" );

}

void LongEar::CreateParts ()
{

	AddPart ( "status", 0, 0, 13, WIDTH, ROW, "Open a job in the list", "It adds the client and the target to the page of a job" );
	EclRegisterButtonCallbacks ( PartName ( "status" ).c_str (), PanelDraw, NULL, NULL, NULL );

}

DeepFreeze::DeepFreeze () : PanelTask ( "deepfreeze", "Deep Freeze", "Stop the trace on your connection for 20 seconds", 4 )
{
}

bool DeepFreeze::Active ()
{

	Connection *connection = game->GetWorld ()->GetPlayer ()->GetConnection ();
	return connection->frozen && connection->TraceInProgress () && game->GetWorld ()->date.Before ( &(connection->thaw) );

}

void DeepFreeze::Start ()
{

	Connection *connection = game->GetWorld ()->GetPlayer ()->GetConnection ();

	if ( !connection->Connected () || !connection->TraceInProgress () ) {
		SetText ( "No trace found." );
		return;
	}
	if ( connection->frozen ) {
		SetText ( Active () ? "Frozen" : "It worked once" );
		return;
	}

	// Its next step comes later by that much

	connection->frozen = true;
	connection->nexttrace.AdvanceSecond ( DEEPFREEZE_SECONDS );
	connection->thaw.SetDate ( &(game->GetWorld ()->date) );
	connection->thaw.AdvanceSecond ( DEEPFREEZE_SECONDS );
	SetText ( "Frozen" );
	SgPlaySound ( "sounds/runsoftware.wav", true );

}

void DeepFreeze::Tick ( int n )
{

	if ( !IsInterfaceVisible () ) return;

	// The bar gets shorter

	int left = 0;
	if ( Active () ) {
		Date date;
		date.SetDate ( &(game->GetWorld ()->date) );
		while ( left < DEEPFREEZE_SECONDS && date.Before ( &(game->GetWorld ()->GetPlayer ()->GetConnection ()->thaw) ) ) {
			date.AdvanceSecond ( 1 );
			++left;
		}
	}
	SetProgress ( (float) left / DEEPFREEZE_SECONDS );

}

// ============================================================================


static std::string Standing ( Company const *company )
{

	return Relations::Ordinary ( company ) ? std::string ( company->name ) + " (" + Relations::Word ( Relations::Level ( company ) ) + ")" : company ? company->name : "unknown";

}

std::string LongEar::Report ( Mission const *mission )
{

	UplinkAssert ( mission );
	World *world = game->GetWorld ();
	VLocation *vl = world->GetVLocation ( mission->completionA );
	Computer const *comp = vl ? vl->GetComputer () : NULL;
	Company const *target = comp ? world->GetCompany ( comp->companyname ) : NULL;

	if ( mission->trap && comp ) return "Client: " + Standing ( target ) + "\nTarget: " + comp->name;		// Who has really ordered it
	return "Client: " + Standing ( world->GetCompany ( mission->employer ) ) + "\nTarget: " + ( comp && !Relations::Ordinary ( target ) ? std::string ( comp->name ) : Standing ( target ) );

}
