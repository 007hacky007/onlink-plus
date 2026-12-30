#include <stdio.h>
#include <stdlib.h>

#include "app/app.h"
#include "app/globals.h"
#include "app/serialise.h"

#include "game/game.h"

#include "world/world.h"
#include "world/scheduler/releasesoftwareevent.h"

#include "mmgr.h"


ReleaseSoftwareEvent::ReleaseSoftwareEvent ()
{

	TYPE = 0;
	version = 0;
	bypasser = false;

}

ReleaseSoftwareEvent::~ReleaseSoftwareEvent ()
{
}

void ReleaseSoftwareEvent::SetDetails ( int newtype, float newversion, bool newbypasser )
{

	UplinkAssert ( newtype );
	UplinkAssert ( newversion );

	TYPE = newtype;
	version = newversion;
	bypasser = newbypasser;

}

void ReleaseSoftwareEvent::Run ()
{

	game->GetWorld ()->UpgradeSoftware ( TYPE, version, bypasser, false );

}

void ReleaseSoftwareEvent::Load ( DataFormat *data )
{

	UplinkEvent::Load ( data );

	TYPE = data->getInt ( "type" );
	version = (float) data->getReal ( "version" );
	bypasser = ( data->getInt ( "bypasser" ) != 0 );

}

DataFormat *ReleaseSoftwareEvent::Save ( bool &children, bool &removed )
{

	CrissCross::System::MutexHolder lock ( &eventmutex );

	DataFormat *data = UplinkEvent::Save ( children, removed );

	data->insert ( "type", TYPE );
	data->insert ( "version", version );
	data->insert ( "bypasser", bypasser );

	return data;

}

int ReleaseSoftwareEvent::GetOBJECTID () const
{

	return OID_RELEASESOFTWAREEVENT;

}
