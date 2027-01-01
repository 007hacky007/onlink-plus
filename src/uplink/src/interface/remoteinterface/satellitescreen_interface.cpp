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
#include "interface/remoteinterface/satellitescreen_interface.h"

#include "mmgr.h"


void SatelliteScreenInterface::CloseClick ( EclButton *button )
{

	GenericScreen *gs = (GenericScreen *) game->GetInterface ()->GetRemoteInterface ()->GetComputerScreen ();
	UplinkAssert (gs);
	if ( gs->nextpage != -1 ) game->GetInterface ()->GetRemoteInterface ()->RunScreen ( gs->nextpage, gs->GetComputer () );

}

bool SatelliteScreenInterface::EscapeKeyPressed ()
{

	CloseClick ( NULL );
	return true;

}

void SatelliteScreenInterface::Create ( ComputerScreen *newcs )
{

	UplinkAssert (newcs);
	cs = newcs;

	if ( IsVisible () ) return;

	EclRegisterButton ( 80, 60, 350, 25, GetComputerScreen ()->maintitle, "", "satellite_maintitle" );
	EclRegisterButtonCallbacks ( "satellite_maintitle", DrawMainTitle, NULL, NULL, NULL );
	EclRegisterButton ( 80, 80, 350, 20, GetComputerScreen ()->subtitle, "", "satellite_subtitle" );
	EclRegisterButtonCallbacks ( "satellite_subtitle", DrawSubTitle, NULL, NULL, NULL );

}

void SatelliteScreenInterface::Remove ()
{

	if ( !IsVisible () ) return;

	EclRemoveButton ( "satellite_maintitle" );
	EclRemoveButton ( "satellite_subtitle" );

}

void SatelliteScreenInterface::Update ()
{
}

bool SatelliteScreenInterface::IsVisible () const
{

	return ( EclGetButton ( "satellite_maintitle" ) != NULL );

}

GenericScreen *SatelliteScreenInterface::GetComputerScreen () const
{

	UplinkAssert (cs);
	return (GenericScreen *) cs;

}

int SatelliteScreenInterface::ScreenID () const
{

	return SCREEN_SATELLITESCREEN;

}
