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

#include "interface/taskmanager/pctraceback.h"

#include "mmgr.h"


static int const WIDTH = 230;
static int const ROW = 15;


PcTraceBack::PcTraceBack () : WindowTask ( "pctraceback", "PC TraceBack", WIDTH )
{

	top += 90;													// Below the alarm

}

void PcTraceBack::CreateParts ()
{

	AddPart ( "state", 0, 0, 13, WIDTH, ROW, "Following the line", "How far it has come" );
	EclRegisterButtonCallbacks ( PartName ( "state" ).c_str (), PanelDraw, NULL, NULL, NULL );
	AddPart ( "bar", 0, 0, 13 + ROW, 0, 5, "", "How far it has come" );
	EclRegisterButtonCallbacks ( PartName ( "bar" ).c_str (), ProgressDraw, NULL, NULL, NULL );

}

void PcTraceBack::Tick ( int n )
{

	if ( !IsInterfaceVisible () ) return;

	BreakIn const &breakin = game->GetWorld ()->plotgenerator.breakin;
	SetText ( "state", 0, breakin.Name ().empty () ? "Following the line" : ( "It is " + breakin.Name () + ". Cut the line if you like" ).c_str () );
	SetWidth ( "bar", 0, (int) ( WIDTH * std::max ( 0.0f, breakin.TraceDone () ) ) );

}
