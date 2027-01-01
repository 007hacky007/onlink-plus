#include "stdafx.h"

#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"

#include "world/world.h"
#include "world/computer/computer.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/stationscreen_interface.h"

#include "mmgr.h"


void StationScreenInterface::CloseClick ( EclButton *button )
{

	GenericScreen *gs = (GenericScreen *) game->GetInterface ()->GetRemoteInterface ()->GetComputerScreen ();
	UplinkAssert (gs);
	if ( gs->nextpage != -1 ) game->GetInterface ()->GetRemoteInterface ()->RunScreen ( gs->nextpage, gs->GetComputer () );

}

bool StationScreenInterface::EscapeKeyPressed ()
{

	CloseClick ( NULL );
	return true;

}

void StationScreenInterface::Create ( ComputerScreen *newcs )
{

	UplinkAssert (newcs);
	cs = newcs;

	if ( IsVisible () ) return;

	EclRegisterButton ( 80, 60, 350, 25, GetComputerScreen ()->maintitle, "", "station_maintitle" );
	EclRegisterButtonCallbacks ( "station_maintitle", DrawMainTitle, NULL, NULL, NULL );
	EclRegisterButton ( 80, 80, 350, 20, GetComputerScreen ()->subtitle, "", "station_subtitle" );
	EclRegisterButtonCallbacks ( "station_subtitle", DrawSubTitle, NULL, NULL, NULL );

}

void StationScreenInterface::Remove ()
{

	if ( !IsVisible () ) return;

	EclRemoveButton ( "station_maintitle" );
	EclRemoveButton ( "station_subtitle" );

}

void StationScreenInterface::Update ()
{
}

bool StationScreenInterface::IsVisible () const
{

	return ( EclGetButton ( "station_maintitle" ) != NULL );

}

GenericScreen *StationScreenInterface::GetComputerScreen () const
{

	UplinkAssert (cs);
	return (GenericScreen *) cs;

}

int StationScreenInterface::ScreenID () const
{

	return SCREEN_STATIONSCREEN;

}
