
#include "stdafx.h"

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "world/computer/recordbank.h"
#include "world/computer/securitysystem.h"
#include "world/computer/computerscreen/dialogscreen.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/computer/computerscreen/highsecurityscreen.h"
#include "world/computer/computerscreen/logscreen.h"
#include "world/computer/computerscreen/menuscreen.h"
#include "world/computer/computerscreen/messagescreen.h"
#include "world/computer/computerscreen/tokenscreen.h"
#include "world/computer/computerscreen/useridscreen.h"
#include "world/generator/freight.h"
#include "world/generator/jobs.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/worldgenerator.h"

#include "interface/remoteinterface/remoteinterface.h"

#include "mmgr.h"

static int const SCRIPT_SEARCH = 20;
static int const DAYS_KEPT = 5;							// After the departure

static char const *const GOODS [] = {
	"Office chairs", "Printer paper", "Garden tools", "Bicycle parts", "Ceramic tiles",
	"Frozen fish", "Olive oil", "Running shoes", "Winter coats", "School books",
	"Light bulbs", "Copper wire", "Water pumps", "Toy trains", "Wooden doors",
	"Coffee beans", "Green tea", "Canned fruit", "Bed linen", "Kitchen sinks",
	"Car tyres", "Paint", "Glass bottles", "Laboratory glass", "Solar panels",
	"Batteries", "Lawn mowers", "Violins", "Tents", "Folding tables",
	"Sewing machines", "Bathroom scales", "Air filters", "Garage doors", "Wine",
	"Cat food", "Candles", "Umbrellas", "Keyboards", "Desk lamps"
};
static int const NUM_GOODS = sizeof ( GOODS ) / sizeof ( GOODS [0] );


static Computer *Database ()
{

	return game->GetWorld ()->GetComputer ( COMPUTERNAME_FREIGHTDATABASE );

}

char const *Freight::RandomGoods ()
{

	return GOODS [NumberGenerator::RandomNumber ( NUM_GOODS )];

}

char const *Freight::RandomCity ()
{

	return PHYSICALGATEWAYLOCATIONS_DEFCON [NumberGenerator::RandomNumber ( NUM_PHYSICALGATEWAYLOCATIONS_DEFCON )].city;

}

FreightRecord *Freight::Find ( char const *number )
{

	Computer *comp = Database ();
	if ( !comp || !number ) return NULL;

	LList <Record *> &records = comp->recordbank.records;
	for ( size_t i = 0; i < records.size (); ++i )
		if ( records.valid (i) && records.get (i)->GetOBJECTID () == OID_FREIGHTRECORD &&
			 strcmp ( records.get (i)->getName (), number ) == 0 )
			return (FreightRecord *) records.get (i);

	return NULL;

}

bool Freight::Departed ( char const *number )
{

	FreightRecord *record = Find ( number );
	return !record || !record->getDeparture ()->After ( &(game->GetWorld ()->date) );

}

bool Freight::Change ( char const *number, char const *field, char const *value )
{

	if ( Departed ( number ) ) return false;

	Find ( number )->setFieldValue ( field, value );
	return true;

}

FreightRecord *Freight::Add ()
{

	Computer *comp = Database ();
	UplinkAssert ( comp );

	char number [16];
	do UplinkSnprintf ( number, sizeof ( number ), "FC-%06d", NumberGenerator::RandomNumber ( 1000000 ) );
	while ( Find ( number ) );

	// Two different companies

	Company *sender = WorldGenerator::GetRandomCompany ();
	Company *receiver = WorldGenerator::GetRandomCompany ();
	for ( int i = 0; i < 20 && sender == receiver; ++i ) receiver = WorldGenerator::GetRandomCompany ();

	Date departure;
	departure.SetDate ( &(game->GetWorld ()->date) );
	departure.AdvanceHour ( 24 + NumberGenerator::RandomNumber ( 9 * 24 ) );

	FreightRecord *record = new FreightRecord ();
	record->setName ( number );
	record->setFieldValue ( "Sender", sender->name );
	record->setFieldValue ( "Receiver", receiver->name );
	record->setFieldValue ( "Destination", RandomCity () );
	record->setFieldValue ( "Contents", RandomGoods () );
	record->setFieldValue ( "Status", "Ready for loading" );
	record->setUnits ( 5 * ( NumberGenerator::RandomNumber ( 40 ) + 1 ) );
	record->setDeparture ( &departure );
	comp->recordbank.AddRecord ( record );

	return record;

}

void Freight::Update ()
{

	Computer *comp = Database ();
	if ( !comp ) return;

	Date const *now = &(game->GetWorld ()->date);
	Date old;
	old.SetDate ( now );
	old.AdvanceDay ( -DAYS_KEPT );

	Date soon;
	soon.SetDate ( now );
	soon.AdvanceDay ( 2 );

	int waiting = 0;
	std::vector <std::string> gone;

	LList <Record *> &records = comp->recordbank.records;
	for ( size_t i = 0; i < records.size (); ++i ) {
		if ( !records.valid (i) || records.get (i)->GetOBJECTID () != OID_FREIGHTRECORD ) continue;
		FreightRecord *record = (FreightRecord *) records.get (i);

		// Nobody has accepted this job yet, so it has to wait.  The departure is set again then

		if ( record->getDeparture ()->Before ( &soon ) && Jobs::IsOffered ( MISSION_SHIPPING, record->getName () ) ) {
			Date later;
			later.SetDate ( now );
			later.AdvanceDay ( 3 );
			record->setDeparture ( &later );
		}

		if ( record->getDeparture ()->After ( now ) ) ++waiting;
		else if ( record->getDeparture ()->Before ( &old ) && !Jobs::InUse ( MISSION_SHIPPING, NULL, record->getName () ) ) gone.push_back ( record->getName () );
	}

	for ( size_t i = 0; i < gone.size (); ++i ) comp->recordbank.RemoveRecord ( gone [i].c_str () );
	for ( ; waiting < NUM_CONSIGNMENTS; ++waiting ) Add ();

}

void generateFreightDatabaseScreens ( Computer *comp )
{

	UplinkAssert ( comp );

	char const *title = COMPUTERNAME_FREIGHTDATABASE;

	MessageScreen *welcome = new MessageScreen ();
	welcome->SetMainTitle ( title );
	welcome->SetSubTitle ( "Welcome" );
	welcome->SetTextMessage ( "This system knows every consignment that crosses a border.\n\n"
							  "Customers can follow their goods with the number of the consignment.\n"
							  "Changes are made by customs and forwarding agents only, and not\n"
							  "after the departure.\n" );
	welcome->SetButtonMessage ( "Continue" );
	welcome->SetNextPage ( 1 );
	comp->AddComputerScreen ( welcome, 0 );

	MenuScreen *menu = new MenuScreen ();
	menu->SetMainTitle ( title );
	menu->SetSubTitle ( "Main Menu" );
	menu->AddOption ( "Search", "Search for a consignment", 5, 10 );
	menu->AddOption ( "Edit records", "For customs and forwarding agents", 2, 10 );
	menu->AddOption ( "View Logs", "View the access logs on this system", 7, 1 );
	comp->AddComputerScreen ( menu, 1 );

	HighSecurityScreen *security = new HighSecurityScreen ();
	security->SetMainTitle ( title );
	security->SetSubTitle ( "Authorisation required" );
	security->AddSystem ( "UserID / password verification", 3 );
	security->AddSystem ( "Token Lock", 4 );
	security->SetNextPage ( 1 );
	comp->AddComputerScreen ( security, 2 );

	UserIDScreen *login = new UserIDScreen ();
	login->SetMainTitle ( title );
	login->SetSubTitle ( "Log in" );
	login->SetDifficulty ( HACKDIFFICULTY_FREIGHTDATABASE );
	login->SetNextPage ( 2 );
	comp->AddComputerScreen ( login, 3 );

	TokenScreen *token = new TokenScreen ();
	token->SetMainTitle ( title );
	token->SetSubTitle ( "Token required" );
	token->SetNextPage ( 2 );
	comp->AddComputerScreen ( token, 4 );

	DialogScreen *search = new DialogScreen ();
	search->SetMainTitle ( title );
	search->SetSubTitle ( "Search for a consignment" );
	search->AddWidget ( "name", WIDGET_TEXTBOX, 150, 200, 200, 15, "Enter number here", "Type the number of the consignment here" );
	search->AddWidget ( "OK", WIDGET_SCRIPTBUTTON, 150, 240, 80, 15, "OK", "Click here when done", SCRIPT_SEARCH, -1, NULL, NULL );
	search->AddWidget ( "Cancel", WIDGET_NEXTPAGE, 270, 240, 80, 15, "Cancel", "Click here to return to the menu", 1, -1, NULL, NULL );
	search->AddWidget ( "border1", WIDGET_BASIC, 120, 170, 260, 4, "", "" );
	search->AddWidget ( "border2", WIDGET_BASIC, 120, 266, 260, 4, "", "" );
	search->AddWidget ( "border3", WIDGET_BASIC, 120, 170, 4, 100, "", "" );
	search->AddWidget ( "border4", WIDGET_BASIC, 380, 170, 4, 100, "", "" );
	search->SetReturnKeyButton ( "OK" );
	search->SetEscapeKeyButton ( "Cancel" );
	comp->AddComputerScreen ( search, 5 );

	GenericScreen *view = new GenericScreen ();
	view->SetMainTitle ( title );
	view->SetSubTitle ( "View consignment" );
	view->SetNextPage ( 5 );
	view->SetScreenType ( SCREEN_FREIGHTSCREEN );
	comp->AddComputerScreen ( view, 6 );

	LogScreen *logs = new LogScreen ();
	logs->SetTarget ( LOGSCREEN_TARGET_ACCESSLOGS );
	logs->SetMainTitle ( title );
	logs->SetSubTitle ( "Access logs" );
	logs->SetNextPage ( 1 );
	comp->AddComputerScreen ( logs, 7 );

}

Computer *CreatePublicDatabase ( char const *name, char const *wantedip, int tracespeed )
{

	World *world = game->GetWorld ();

	// In an old world somebody else can have the address

	std::string ip = wantedip;
	if ( world->GetVLocation ( ip.c_str () ) ) {
		VLocation *other = WorldGenerator::GenerateLocation ();
		ip = other->ip;
	}
	else {
		int x, y;
		WorldGenerator::GenerateValidMapPos ( x, y );
		world->CreateVLocation ( ip.c_str (), x, y );
	}

	Computer *comp = new Computer ();
	comp->SetTYPE ( COMPUTER_TYPE_UNKNOWN );
	comp->SetName ( name );
	comp->SetCompanyName ( "Government" );
	comp->SetIP ( ip.c_str () );
	comp->SetMAC ( NameGenerator::GenerateMACAddress () );
	comp->SetTraceSpeed ( tracespeed );
	comp->SetTraceAction ( COMPUTER_TRACEACTION_DISCONNECT | COMPUTER_TRACEACTION_LEGAL );
	comp->SetIsTargetable ( false );
	world->CreateComputer ( comp );

	LogInRecord *admin = new LogInRecord ();
	admin->setName ( RECORDBANK_ADMIN );
	admin->setPassword ( NameGenerator::GeneratePassword () );
	admin->setSecurity ( 1 );
	comp->recordbank.AddRecord ( admin );

	return comp;

}

void Freight::Ensure ()
{

	if ( Database () ) return;

	Computer *comp = CreatePublicDatabase ( COMPUTERNAME_FREIGHTDATABASE, IP_FREIGHTDATABASE, TRACESPEED_FREIGHTDATABASE );
	comp->security.AddSystem ( SECURITY_TYPE_PROXY, 1 );
	comp->security.AddSystem ( SECURITY_TYPE_MONITOR, 1 );
	generateFreightDatabaseScreens ( comp );
	Update ();

}
