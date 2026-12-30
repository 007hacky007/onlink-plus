
#include "stdafx.h"

#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <string>

#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/person.h"
#include "world/player.h"
#include "world/computer/computer.h"
#include "world/computer/recordbank.h"
#include "world/computer/securitysystem.h"
#include "world/computer/computerscreen/dialogscreen.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/computer/computerscreen/highsecurityscreen.h"
#include "world/computer/computerscreen/cypherscreen.h"
#include "world/computer/computerscreen/logscreen.h"
#include "world/computer/computerscreen/menuscreen.h"
#include "world/computer/computerscreen/messagescreen.h"
#include "world/computer/computerscreen/useridscreen.h"
#include "world/generator/medical.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/worldgenerator.h"

#include "interface/remoteinterface/remoteinterface.h"

#include "mmgr.h"


static int const SCRIPT_SEARCH = 18;

enum { CONDITION_PSYCHOLOGY = 1, CONDITION_MEDICAL, CONDITION_ALLERGY, CONDITION_MEDICATION };


char const *MedicalGenerator::BloodType ( int bloodtype )
{

	static char const *names [] = { "O negative", "O positive", "B negative", "B positive",
									"A negative", "A positive", "AB negative", "AB positive" };

	return bloodtype >= 0 && bloodtype < 8 ? names [bloodtype] : "Unknown";

}

// Up to so many different ones, each in a line of its own.  Most people have none

static std::string Conditions ( int type, int percentage, int most )
{

	std::string result;

	if ( NumberGenerator::RandomNumber ( 100 ) >= percentage ) return "None";

	int const count = NumberGenerator::RandomNumber ( most ) + 1;

	for ( int i = 0; i < count; ++i ) {

		std::string condition = NameGenerator::GenerateCondition ( type );
		if ( condition.empty () || result.find ( condition ) != std::string::npos ) continue;
		if ( !result.empty () ) result += "\n";
		result += condition;

	}

	return result.empty () ? "None" : result;

}

void MedicalGenerator::GenerateRecord ( char const *personname )
{

	Computer *database = game->GetWorld ()->GetComputer ( COMPUTERNAME_MEDICALDATABASE );
	if ( !database ) return;

	Person *person = game->GetWorld ()->GetPerson ( personname );
	bool const player = ( person == NULL || strcmp ( person->name, "PLAYER" ) == 0 );

	// The older, the more there is to write down

	int const age = player ? 20 : person->age;
	std::string const medical = player ? "None" : Conditions ( CONDITION_MEDICAL, std::min ( age, 80 ), age > 50 ? 3 : 2 );
	std::string const medication = medical == "None" ? "None" : Conditions ( CONDITION_MEDICATION, 80, 2 );

	char policy [16];
	UplinkSnprintf ( policy, sizeof ( policy ), "%c%c-%06d", 'A' + NumberGenerator::RandomNumber ( 26 ),
					 'A' + NumberGenerator::RandomNumber ( 26 ), NumberGenerator::RandomNumber ( 1000000 ) );

	char dob [32] = "10-01-2001";
	if ( !player ) UplinkSnprintf ( dob, sizeof ( dob ), "%d-%d-%d", person->birthday, person->birthmonth, person->birthyear );
	dob [10] = '\0';

	MedicalRecord *record = new MedicalRecord ();
	record->setName ( personname );
	record->setDOB ( dob );
	record->setBloodType ( player ? 1 : person->bloodtype );
	record->setPolicy ( policy );
	record->setMedical ( medical.c_str () );
	record->setMedication ( medication.c_str () );
	record->setAllergies ( player ? "None" : Conditions ( CONDITION_ALLERGY, 25, 2 ).c_str () );
	record->setPsychology ( player ? "None" : Conditions ( CONDITION_PSYCHOLOGY, 15, 1 ).c_str () );

	database->recordbank.AddRecordSorted ( record );

}

void MedicalGenerator::GenerateRecord_Null ()
{

	Computer *database = game->GetWorld ()->GetComputer ( COMPUTERNAME_MEDICALDATABASE );
	if ( !database ) return;

	MedicalRecord *record = new MedicalRecord ();
	record->setName ( "Record Not Found" );
	database->recordbank.records.insert_back ( record );

}

void generateGlobalMedicalDatabaseScreens ( Computer *comp )
{

	UplinkAssert ( comp );

	char const *title = COMPUTERNAME_MEDICALDATABASE;

	MessageScreen *welcome = new MessageScreen ();
	welcome->SetMainTitle ( title );
	welcome->SetSubTitle ( "Unauthorised Access will be punished" );
	welcome->SetTextMessage ( "This computer holds the confidential medical records of all citizens.\n"
							  "Access is granted to hospitals and licensed physicians only.\n\n"
							  "Valid User Accounts\n"
							  "====================\n\n"
							  "admin    - Complete system wide access\n"
							  "readwrite  - Read/Write access to all records\n"
							  "readonly  - Read only access to all records\n" );
	welcome->SetButtonMessage ( "Log in" );
	welcome->SetNextPage ( 1 );
	comp->AddComputerScreen ( welcome, 0 );

	HighSecurityScreen *security = new HighSecurityScreen ();
	security->SetMainTitle ( title );
	security->SetSubTitle ( "Authorisation required" );
	security->AddSystem ( "UserID / password verification", 2 );
	security->AddSystem ( "Elliptic-Curve Encryption Cypher", 3 );
	security->SetNextPage ( 4 );
	comp->AddComputerScreen ( security, 1 );

	UserIDScreen *login = new UserIDScreen ();
	login->SetMainTitle ( title );
	login->SetSubTitle ( "Log in" );
	login->SetDifficulty ( HACKDIFFICULTY_CENTRALMEDICALDATABASE );
	login->SetNextPage ( 1 );
	comp->AddComputerScreen ( login, 2 );

	CypherScreen *cypher = new CypherScreen ();
	cypher->SetMainTitle ( title );
	cypher->SetSubTitle ( "Enter elliptic-curve encryption cypher" );
	cypher->SetDifficulty ( HACKDIFFICULTY_CENTRALMEDICALDATABASE );
	cypher->SetNextPage ( 1 );
	comp->AddComputerScreen ( cypher, 3 );

	MenuScreen *menu = new MenuScreen ();
	menu->SetMainTitle ( title );
	menu->SetSubTitle ( "Main Menu" );
	menu->AddOption ( "Search", "Search for the record of a patient", 5, 3 );
	menu->AddOption ( "View Logs", "View the access logs on this system", 7, 1 );
	comp->AddComputerScreen ( menu, 4 );

	DialogScreen *search = new DialogScreen ();
	search->SetMainTitle ( title );
	search->SetSubTitle ( "Search for a patient" );
	search->AddWidget ( "name", WIDGET_TEXTBOX, 150, 200, 200, 15, "Enter name here", "Type the name of the person to search for here" );
	search->AddWidget ( "OK", WIDGET_SCRIPTBUTTON, 150, 240, 80, 15, "OK", "Click here when done", SCRIPT_SEARCH, -1, NULL, NULL );
	search->AddWidget ( "Cancel", WIDGET_NEXTPAGE, 270, 240, 80, 15, "Cancel", "Click here to return to the menu", 4, -1, NULL, NULL );
	search->AddWidget ( "border1", WIDGET_BASIC, 120, 170, 260, 4, "", "" );
	search->AddWidget ( "border2", WIDGET_BASIC, 120, 266, 260, 4, "", "" );
	search->AddWidget ( "border3", WIDGET_BASIC, 120, 170, 4, 100, "", "" );
	search->AddWidget ( "border4", WIDGET_BASIC, 380, 170, 4, 100, "", "" );
	search->SetReturnKeyButton ( "OK" );
	search->SetEscapeKeyButton ( "Cancel" );
	comp->AddComputerScreen ( search, 5 );

	GenericScreen *view = new GenericScreen ();
	view->SetMainTitle ( title );
	view->SetSubTitle ( "View record" );
	view->SetNextPage ( 5 );
	view->SetScreenType ( SCREEN_MEDICALSCREEN );
	comp->AddComputerScreen ( view, 6 );

	LogScreen *logs = new LogScreen ();
	logs->SetTarget ( LOGSCREEN_TARGET_ACCESSLOGS );
	logs->SetMainTitle ( title );
	logs->SetSubTitle ( "Access logs" );
	logs->SetNextPage ( 4 );
	comp->AddComputerScreen ( logs, 7 );

}

void generateGlobalMedicalDatabase ()
{

	int x, y;
	WorldGenerator::GenerateValidMapPos ( x, y );
	game->GetWorld ()->CreateVLocation ( IP_CENTRALMEDICALDATABASE, x, y );

	Computer *comp = new Computer ();
	comp->SetTYPE ( COMPUTER_TYPE_UNKNOWN );
	comp->SetName ( COMPUTERNAME_MEDICALDATABASE );
	comp->SetCompanyName ( "Government" );
	comp->SetIP ( IP_CENTRALMEDICALDATABASE );
	comp->SetMAC ( NameGenerator::GenerateMACAddress () );
	comp->SetTraceSpeed ( TRACESPEED_CENTRALMEDICALDATABASE );
	comp->SetTraceAction ( COMPUTER_TRACEACTION_DISCONNECT | COMPUTER_TRACEACTION_LEGAL );
	comp->SetIsTargetable ( false );
	comp->security.AddSystem ( SECURITY_TYPE_PROXY, 2 );
	comp->security.AddSystem ( SECURITY_TYPE_MONITOR, 2 );
	game->GetWorld ()->CreateComputer ( comp );

	struct { char const *name; int security; } const accounts [] = {
		{ RECORDBANK_ADMIN, 1 }, { RECORDBANK_READWRITE, 2 }, { RECORDBANK_READONLY, 4 }
	};

	for ( int i = 0; i < 3; ++i ) {
		LogInRecord *record = new LogInRecord ();
		record->setName ( accounts [i].name );
		record->setPassword ( i < 2 ? NameGenerator::GenerateComplexPassword () : NameGenerator::GeneratePassword () );
		record->setSecurity ( accounts [i].security );
		comp->recordbank.AddRecord ( record );
	}

	generateGlobalMedicalDatabaseScreens ( comp );

}
