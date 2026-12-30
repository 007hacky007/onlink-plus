
#include "eclipse.h"
#include "vanbakel.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/opengl_interface.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/player.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"

#include "interface/interface.h"
#include "interface/taskmanager/virus.h"

#include "mmgr.h"


void Virus::Tick ( int n )
{

	create_msgbox ( "HAHAHAHAHAHAHAHA", "G4me 0ver l4merz!" );
	SvbRemoveTask ( this );

}

bool Virus::IsInterfaceVisible ()
{

	return false;

}

// Files in use stay, and those that nobody sells: programs, keys and sources of the story

static bool CanDelete ( Data const *data )
{

	if ( data->TYPE == DATATYPE_PROGRAM )
		return GetSoftwareUpgrade ( data->title ) != NULL && SvbGetTask ( data->title ) == NULL;

	return data->TYPE == DATATYPE_CATALOGUE || ( data->TYPE == DATATYPE_DATA && strcmp ( data->title, "musana.log" ) != 0 );

}

void FormatVirus::Tick ( int n )
{

	DataBank *databank = &game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank;

	for ( size_t i = 0; i < databank->GetDataSize (); ++i ) {
		Data *data = databank->GetDataFile (i);
		if ( data && CanDelete ( data ) ) databank->RemoveDataFile (i);
	}

	create_msgbox ( "HAHA", "G4me 0ver l4merz!" );
	SvbRemoveTask ( this );

}

void PornVirus::Tick ( int n )
{

	Gateway *gateway = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE );
	UplinkAssert (gateway);

	Data *viewer = new Data ();
	viewer->SetTitle ( "Porn_Viewer" );
	viewer->SetDetails ( DATATYPE_PROGRAM, 2, 0, 0, 0, 1.0 );
	gateway->databank.insert ( viewer );

	// Fill the memory with useless files

	char *title = new char [SIZE_DATA_TITLE];
	strcpy ( title, " " );

	for ( int i = 0; i < 10; ++i ) {

		sprintf ( title, "PornData%d", i );

		Data *data = new Data ();
		data->SetTitle ( title );
		data->SetDetails ( DATATYPE_DATA, 3, 0, 0, 0, 1.0 );
		gateway->databank.insert ( data );

	}

	create_msgbox ( "HAHA", "T3h 1337 h4x0rz!" );
	SvbRemoveTask ( this );

}

