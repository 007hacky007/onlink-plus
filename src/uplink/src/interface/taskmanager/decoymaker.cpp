#include <stdio.h>

#include "vanbakel.h"
#include "eclipse.h"
#include "soundgarden.h"

#include "app/app.h"
#include "app/globals.h"

#include "game/game.h"

#include "world/world.h"
#include "world/generator/breakin.h"

#include "interface/taskmanager/decoymaker.h"

#include "mmgr.h"


DecoyMaker::DecoyMaker () : PanelTask ( "decoymaker", "Decoy Maker", "Make a file for thieves to find", 7 )
{
}

void DecoyMaker::Start ()
{

	char const *problem = BreakIn::MakeDecoy ();
	SetProgress ( problem ? 0.0f : 1.0f );
	SetText ( problem ? problem : "Decoy made" );
	SgPlaySound ( problem ? "sounds/failure.wav" : "sounds/done.wav", true );

}
