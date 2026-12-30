
#include "stdafx.h"

#include <stdio.h>
#include <string.h>

#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"
#include "app/serialise.h"

#include "game/game.h"

#include "world/world.h"
#include "world/player.h"
#include "world/connection.h"
#include "world/computer/computer.h"
#include "world/computer/logbank.h"
#include "world/computer/recordbank.h"
#include "world/generator/freight.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/freightscreen_interface.h"

#include "mmgr.h"


struct FreightBox
{
	char const *button;
	char const *field;
	char const *title;
	int x, y;
	bool editable;
};

static FreightBox const BOXES [] = {
	{ "freight_number",			RECORDBANK_NAME,	"Consignment",			40, 130, false },
	{ "freight_sender",			"Sender",			"Sender",				40, 175, false },
	{ "freight_receiver",		"Receiver",			"Receiver",				40, 220, true },
	{ "freight_destination",	"Destination",		"Destination",			40, 265, true },
	{ "freight_contents",		"Contents",			"Contents",				290, 130, true },
	{ "freight_units",			"Units",			"Units",				290, 175, true },
	{ "freight_status",			"Status",			"Status",				290, 220, true },
	{ "freight_departure",		"Departure",		"Departure",			290, 265, false }
};
static int const NUM_BOXES = sizeof ( BOXES ) / sizeof ( BOXES [0] );
static int const BOX_WIDTH = 220;


FreightScreenInterface::FreightScreenInterface ()
{

	recordindex = -1;
	lastupdate = 0;

}

void FreightScreenInterface::ValueDraw ( EclButton *button, bool highlighted, bool clicked )
{

	textbutton_draw ( button, highlighted, true );

}

void FreightScreenInterface::ShowRecord ()
{

	FreightRecord *record = Freight::Find ( number.c_str () );

	for ( int i = 0; i < NUM_BOXES; ++i ) {
		char const *value = record ? record->getFieldValue ( BOXES [i].field ) : i ? "" : "Record Not Found";
		EclGetButton ( BOXES [i].button )->SetCaption ( value );
		EclDirtyButton ( BOXES [i].button );
	}

}

void FreightScreenInterface::SetSearchNumber ( char const *newnumber )
{

	char *lower = LowerCaseString ( newnumber );
	wanted = lower;
	delete [] lower;
	recordindex = -1;

}

void FreightScreenInterface::Update ()
{

	// Like the other databases it turns the pages until it is there

	if ( wanted.empty () || !IsVisible () ) return;
	if ( (int) EclGetAccurateTime () - lastupdate < 25 ) return;
	lastupdate = (int) EclGetAccurateTime ();

	RecordBank &bank = GetComputerScreen ()->GetComputer ()->recordbank;
	recordindex = bank.FindNextRecord ( OID_FREIGHTRECORD, recordindex );
	Record *record = recordindex == -1 ? NULL : bank.GetRecord ( recordindex );
	number = record ? record->getName () : "";
	ShowRecord ();

	if ( !record ) {
		wanted = "";
		EclRemoveButton ( "freight_commit" );						// Nothing to change
		return;
	}

	char *name = LowerCaseString ( record->getName () );
	if ( wanted == name ) wanted = "";
	delete [] name;

}

void FreightScreenInterface::CommitClick ( EclButton *button )
{

	( (FreightScreenInterface *) GetInterfaceScreen ( SCREEN_FREIGHTSCREEN ) )->Commit ();

}

void FreightScreenInterface::Commit ()
{

	if ( number.empty () || !wanted.empty () ) return;

	Computer *comp = GetComputerScreen ()->GetComputer ();

	if ( comp->security.IsRunning_Proxy () ) {
		create_msgbox ( "Error", "Denied access by Proxy Server" );
		return;
	}

	if ( Freight::Departed ( number.c_str () ) ) {
		create_msgbox ( "Error", "Consignment has departed" );
		ShowRecord ();
		return;
	}

	for ( int i = 0; i < NUM_BOXES; ++i )
		if ( BOXES [i].editable )
			Freight::Change ( number.c_str (), BOXES [i].field, EclGetButton ( BOXES [i].button )->caption );

	AccessLog *log = new AccessLog ();
	log->SetProperties ( &(game->GetWorld ()->date),
						 game->GetWorld ()->GetPlayer ()->GetConnection ()->GetGhost (), "PLAYER" );
	log->SetData1 ( "Changed a consignment" );
	comp->logbank.AddLog ( log );

	create_msgbox ( "Success", "Consignment changed" );
	ShowRecord ();

}

void FreightScreenInterface::CloseClick ( EclButton *button )
{

	GenericScreen *gs = (GenericScreen *) game->GetInterface ()->GetRemoteInterface ()->GetComputerScreen ();
	UplinkAssert (gs);
	game->GetInterface ()->GetRemoteInterface ()->RunScreen ( gs->nextpage, gs->GetComputer () );

}

bool FreightScreenInterface::EscapeKeyPressed ()
{

	CloseClick ( NULL );
	return true;

}

void FreightScreenInterface::Create ( ComputerScreen *newcs )
{

	UplinkAssert (newcs);
	cs = newcs;

	if ( IsVisible () ) return;

	bool const change = game->GetInterface ()->GetRemoteInterface ()->security_level <= 2;

	EclRegisterButton ( 80, 60, 350, 25, GetComputerScreen ()->maintitle, "", "freight_maintitle" );
	EclRegisterButtonCallbacks ( "freight_maintitle", DrawMainTitle, NULL, NULL, NULL );
	EclRegisterButton ( 80, 80, 350, 20, GetComputerScreen ()->subtitle, "", "freight_subtitle" );
	EclRegisterButtonCallbacks ( "freight_subtitle", DrawSubTitle, NULL, NULL, NULL );

	for ( int i = 0; i < NUM_BOXES; ++i ) {

		FreightBox const &box = BOXES [i];
		bool const editable = change && box.editable;
		std::string const title = std::string ( box.button ) + "title";

		EclRegisterButton ( box.x, box.y, BOX_WIDTH, 15, box.title, "", title.c_str () );
		EclRegisterButtonCallbacks ( title.c_str (), button_draw, NULL, NULL, NULL );

		EclRegisterButton ( box.x, box.y + 15, BOX_WIDTH, 15, i ? "" : "Searching...", "", box.button );
		EclRegisterButtonCallbacks ( box.button, ValueDraw, NULL, editable ? button_click : NULL, editable ? button_highlight : NULL );
		if ( editable ) EclMakeButtonEditable ( box.button );

	}

	if ( change ) {
		EclRegisterButton ( 40, 320, 128, 15, "Commit", "Commit all changes made", "freight_commit" );
		EclRegisterButtonCallback ( "freight_commit", CommitClick );
	}

	EclRegisterButton ( 40, 340, 128, 15, "Done", "Close this screen", "freight_close" );
	EclRegisterButtonCallback ( "freight_close", CloseClick );

}

void FreightScreenInterface::Remove ()
{

	if ( !IsVisible () ) return;

	EclRemoveButton ( "freight_maintitle" );
	EclRemoveButton ( "freight_subtitle" );
	EclRemoveButton ( "freight_commit" );
	EclRemoveButton ( "freight_close" );

	for ( int i = 0; i < NUM_BOXES; ++i ) {
		EclRemoveButton ( BOXES [i].button );
		EclRemoveButton ( ( std::string ( BOXES [i].button ) + "title" ).c_str () );
	}

}

bool FreightScreenInterface::IsVisible ()
{

	return ( EclGetButton ( "freight_close" ) != NULL );

}

GenericScreen *FreightScreenInterface::GetComputerScreen () const
{

	UplinkAssert (cs);
	return (GenericScreen *) cs;

}

int FreightScreenInterface::ScreenID () const
{

	return SCREEN_FREIGHTSCREEN;

}
