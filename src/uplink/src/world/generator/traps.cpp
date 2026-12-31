#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/diary.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/recordbank.h"
#include "world/generator/affairs.h"
#include "world/generator/doubles.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/recordgenerator.h"
#include "world/generator/relations.h"
#include "world/generator/trail.h"
#include "world/generator/traps.h"
#include "world/generator/worldgenerator.h"

#include "mmgr.h"


static PlotGenerator &Plot ()
{

	return game->GetWorld ()->plotgenerator;

}

static CompanyUplink *Uplink ()
{

	CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	UplinkAssert ( uplink );
	return uplink;

}

static void InDays ( Date &date, int days )
{

	date.SetDate ( &(game->GetWorld ()->date) );
	date.AdvanceDay ( days );

}

static std::string Replaced ( std::string text, std::string const &from, std::string const &to )
{

	for ( size_t at = text.find ( from ); at != std::string::npos; at = text.find ( from, at + to.size () ) ) text.replace ( at, from.size (), to );
	return text;

}

// ============================================================================


Traps::Traps ()
{

	state = NOTHING;
	caught = harmless = false;

}

void Traps::Dirty ()
{

	Plot ().Dirty ();

}

bool Traps::Is ( Mission const *mission )
{

	return mission->trap;

}

int Traps::Offered ()
{

	LList <Mission *> const &missions = Uplink ()->missions;
	for ( size_t i = 0; i < missions.size (); ++i ) if ( Is ( missions.get (i) ) ) return (int) i;
	return -1;

}

int Traps::Taken ()
{

	LList <Mission *> const &missions = game->GetWorld ()->GetPlayer ()->missions;
	for ( size_t i = 0; i < missions.size (); ++i ) if ( Is ( missions.get (i) ) ) return (int) i;
	return -1;

}

bool Traps::Open ()
{

	return Offered () != -1 || Taken () != -1;

}

void Traps::Close ()
{

	Plot ().doubles.Remove ( ip );
	{
		CrissCross::System::MutexHolder lock ( &m );
		state = NOTHING;
		ip = enemy = "";
		caught = harmless = false;
	}
	Dirty ();

}

// ============================================================================
// The job


// Sounds like a company, but there is none

static std::string MadeUp ( std::string const &other )
{

	for ( int i = 0; i < 1000; ++i ) {
		std::string const name = NameGenerator::GenerateCompanyName ( false );
		char address [SIZE_PERSON_NAME];
		UplinkSnprintf ( address, sizeof ( address ), "internal@%s.net", NameGenerator::GenerateEmailDomain ( name.c_str () ) );
		if ( name != other && !game->GetWorld ()->GetMailTarget ( address ) && !game->GetWorld ()->GetCompany ( name.c_str () ) && !game->GetWorld ()->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( name.c_str () ) ) ) return name;
	}
	return "";

}

Mission *Traps::Make ( std::string const &newenemy )
{

	if ( !Possible () ) return NULL;

	int const rating = std::max ( 4, std::min ( game->GetWorld ()->GetPlayer ()->rating.uplinkrating, 15 ) );
	int const maxsize = rating < 7 ? 59 : rating < 10 ? 64 : rating < 13 ? 71 : -1;							// As in Offers::Make
	std::string const client = MadeUp ( "" ), victim = MadeUp ( client );
	Company *writer = WorldGenerator::GetRandomCompany ();
	for ( int i = 0; i < 1000 && ( !Relations::Ordinary ( writer ) || newenemy == writer->name ); ++i ) writer = WorldGenerator::GetRandomCompany ();
	if ( client.empty () || victim.empty () || !Relations::Ordinary ( writer ) ) return NULL;

	Computer const *like = Relations::Target ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, writer, maxsize );
	if ( !like ) return NULL;
	Computer *comp = Plot ().doubles.Make ( like, NameGenerator::GenerateInternalServicesServerName ( victim.c_str () ), newenemy, victim, true, false );
	if ( !comp ) return NULL;

	// Written like all others, then the client is taken out

	Mission *mission = MissionGenerator::Generate_StealSingleFile ( writer, comp, rating );
	if ( !mission ) {
		Plot ().doubles.Remove ( comp->ip );
		return NULL;
	}
	Plot ().trail.ProofOn ( comp, newenemy );

	int const percent = TRAP_PAY_LEAST + NumberGenerator::RandomNumber ( TRAP_PAY_MOST - TRAP_PAY_LEAST + 1 );
	int const payment = ( rating * PAYMENT_MISSION_STEALFILE * ( 100 + percent ) / 100 + 50 ) / 100 * 100;
	char contact [SIZE_PERSON_NAME];
	UplinkSnprintf ( contact, sizeof ( contact ), "internal@%s.net", NameGenerator::GenerateEmailDomain ( client.c_str () ) );
	Data const *file = comp->databank.get ( mission->completionB );

	std::ostringstream details;
	details << "Payment for this job is " << payment << " credits." << std::endl
			<< "You will require " << ( file ? file->size : 1 ) << " GigaQuads of storage space." << std::endl
			<< "This job has been assigned an Uplink difficulty of " << rating << "." << std::endl
			<< "An UplinkRating of " << Rating::GetUplinkRatingString ( rating ) << " or above will be sufficient for automatic acceptance." << std::endl << std::endl;

	mission->trap = true;
	game->GetWorld ()->LoadMailAddress ( contact, NULL );											// Mail arrives, but nobody reads it
	mission->SetFullDetails ( Replaced ( Replaced ( mission->GetFullDetails (), mission->contact, contact ), writer->name, client ).c_str () );
	mission->SetEmployer ( client.c_str () );
	mission->SetContact ( contact );
	mission->SetPayment ( payment, (int) ( payment * 1.1 ) );
	mission->SetDifficulty ( rating );
	mission->SetMinRating ( rating );
	mission->SetAcceptRating ( rating );
	mission->SetDetails ( details.str ().c_str () );

	{
		CrissCross::System::MutexHolder lock ( &m );
		state = OFFERED;
		ip = comp->ip;
		enemy = newenemy;
		caught = harmless = false;
		InDays ( until, TRAP_DAYS );
	}
	Dirty ();
	return mission;

}

// ============================================================================
// What becomes of it


void Traps::Caught ( Computer const *comp )
{

	if ( state == NOTHING || ip != comp->ip ) return;
	int const index = Taken ();
	if ( index != -1 ) game->GetWorld ()->GetPlayer ()->RemoveMission ( index );
	if ( caught || harmless ) return;
	{
		CrissCross::System::MutexHolder lock ( &m );
		caught = true;
	}
	Dirty ();

	Company *company = game->GetWorld ()->GetCompany ( enemy.c_str () );
	if ( Relations::Ordinary ( company ) ) Relations::Change ( company, TRAP_OPINION );

	CriminalRecord *record = (CriminalRecord *) RecordGenerator::GetCriminal ( "PLAYER" );
	if ( record ) {
		std::string text = record->getConviction () ? record->getConviction () : "";
		if ( text.find ( "None" ) != std::string::npos ) text = "";
		if ( !text.empty () && text [text.size () - 1] != '\n' ) text += "\n";
		record->setConviction ( ( text + "Unauthorised systems access\n" ).c_str () );
	}

	std::ostringstream body;
	std::string signature;
	std::string const from = Affairs::Friend ( signature );
	body << "Your last client does not exist, and neither does their target. Somebody has written that job only for you, and now they know your address. There is a new line in your criminal record as well." << std::endl
		 << std::endl
		 << "People like that need a signature before they get their money. I would bet that the order still lies on that server. It will be there for about " << TRAIL_DAYS << " days." << std::endl
		 << std::endl
		 << signature;
	Affairs::Write ( from, "That job was a trap", body.str () );

}

void Traps::Withdraw ()
{

	if ( state == NOTHING ) return;

	int const offered = Offered (), taken = Taken ();
	if ( offered != -1 ) {
		Mission *mission = Uplink ()->RemoveMission ( offered );
		if ( mission ) mission->Deleteme ( true );
		Close ();
		return;
	}
	if ( taken == -1 || harmless ) return;

	{
		CrissCross::System::MutexHolder lock ( &m );
		harmless = true;
	}
	Dirty ();
	Affairs::Write ( "internal@uplinkcorp.net", "Your client does not exist", std::string ( "We have checked one of your jobs:\n" ) +
			game->GetWorld ()->GetPlayer ()->missions.get ( taken )->description + "\n\nThere is no such client, so nobody will pay for it. It looks like a trap, and whoever has set it has other worries now.\n\n"
			"You can give the job back. It costs you nothing.\n\nUplink Corporation" );

}

void Traps::Update ()
{

	if ( state == NOTHING ) return;
	bool const late = !game->GetWorld ()->date.Before ( &until );

	if ( state == LEFT ) {
		if ( late ) Close ();
		return;
	}

	// Addresses are not saved

	bool const taken = Taken () != -1;
	Mission const *mission = taken ? game->GetWorld ()->GetPlayer ()->missions.get ( Taken () ) : Offered () != -1 ? Uplink ()->missions.get ( Offered () ) : NULL;
	if ( mission && !game->GetWorld ()->GetMailTarget ( mission->contact ) ) game->GetWorld ()->LoadMailAddress ( mission->contact, NULL );

	if ( state == OFFERED && !taken ) {
		if ( late || Offered () == -1 ) {
			int const index = Offered ();
			Mission *mission = index == -1 ? NULL : Uplink ()->RemoveMission ( index );
			if ( mission ) mission->Deleteme ( true );
			Close ();
		}
		return;
	}

	if ( state == TAKEN && taken ) return;
	{
		CrissCross::System::MutexHolder lock ( &m );
		state = taken ? TAKEN : LEFT;
		if ( !taken ) InDays ( until, TRAIL_DAYS );				// Whoever comes back can still get the order
	}
	Dirty ();

}

// ============================================================================
// One line: state;ip;enemy;until;caught;harmless


void Traps::Load ( DataFormat *data )
{

	char const *text = data->getData ( "traps" );
	std::istringstream fields ( text ? text : "" );
	std::string number, date, was, off;
	std::getline ( fields, number, ';' );
	std::getline ( fields, ip, ';' );
	std::getline ( fields, enemy, ';' );
	std::getline ( fields, date, ';' );
	std::getline ( fields, was, ';' );
	std::getline ( fields, off, ';' );
	state = date.empty () ? NOTHING : atoi ( number.c_str () );
	if ( state != NOTHING ) until.SetDate ( date.c_str () );
	caught = was == "1";
	harmless = off == "1";

}

void Traps::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );
	std::ostringstream text;
	if ( state != NOTHING ) text << state << ";" << ip << ";" << enemy << ";" << const_cast <Date &> ( until ).GetSaveString () << ";" << ( caught ? 1 : 0 ) << ";" << ( harmless ? 1 : 0 );
	data->insert ( "traps", text.str ().c_str (), DataFormat::TYPE_STRING );

}
