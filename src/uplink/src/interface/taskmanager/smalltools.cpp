#include <string.h>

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

	return "Client: " + Standing ( world->GetCompany ( mission->employer ) ) + "\nTarget: " + ( comp && !Relations::Ordinary ( target ) ? std::string ( comp->name ) : Standing ( target ) );

}
