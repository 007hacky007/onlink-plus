#ifdef WIN32
#include <windows.h>
#endif

#include <stdio.h>

#include "vanbakel.h"
#include "eclipse.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"

#include "game/game.h"

#include "world/world.h"
#include "world/generator/breakin.h"

#include "interface/taskmanager/intruder.h"

#include "mmgr.h"


static int const WIDTH = 230;
static int const ROW = 15;


Intruder::Intruder () : WindowTask ( "intruder", "Gateway alarm", WIDTH )
{
}

void Intruder::CreateParts ()
{

	int y = 13;
	AddPart ( "who", 0, 0, y, WIDTH, ROW, "Somebody is connected to your gateway", "Another agent has got through" );
	EclRegisterButtonCallbacks ( PartName ( "who" ).c_str (), PanelDraw, NULL, NULL, NULL );
	y += ROW;
	AddPart ( "step", 0, 0, y, WIDTH, ROW, "", "What they are doing" );
	EclRegisterButtonCallbacks ( PartName ( "step" ).c_str (), PanelDraw, NULL, NULL, NULL );
	y += ROW;
	AddPart ( "bar", 0, 0, y, 0, 5, "", "How far they are with it" );
	EclRegisterButtonCallbacks ( PartName ( "bar" ).c_str (), ProgressDraw, NULL, NULL, NULL );
	y += 5;
	AddPart ( "cut", 0, 0, y, WIDTH, ROW, "Cut the line",
			  BreakIn::CutIsFree () ? "They are gone at once, and your next gateway takes over the line. Only PC_TraceBack can tell you who it was"
									: "They are gone at once. You cannot connect anywhere for 12 hours, and only PC_TraceBack can tell you who it was" );
	EclRegisterButtonCallback ( PartName ( "cut" ).c_str (), CutClick );

}

void Intruder::CutClick ( EclButton *button )
{

	game->GetWorld ()->plotgenerator.breakin.CutLine ();			// Closes this window

}

void Intruder::Tick ( int n )
{

	if ( !IsInterfaceVisible () ) return;

	static char const *const steps [] = { "", "1 of 3: they are getting in", "2 of 3: they are looking around", "3 of 3: they are taking something" };
	BreakIn const &breakin = game->GetWorld ()->plotgenerator.breakin;
	SetText ( "step", 0, steps [breakin.Step ()] );
	SetText ( "who", 0, breakin.Name ().empty () ? "Somebody is connected to your gateway" : ( breakin.Name () + " is in your gateway" ).c_str () );
	SetWidth ( "bar", 0, (int) ( WIDTH * breakin.Done () ) );

}
