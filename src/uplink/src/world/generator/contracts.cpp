
#include "stdafx.h"

#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <sstream>
#include <string>

#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/message.h"
#include "world/player.h"
#include "world/company/company.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/generator/contracts.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/relations.h"
#include "world/generator/routes.h"
#include "world/generator/sidestory.h"
#include "world/generator/worldgenerator.h"

#include "mmgr.h"


static int const MINRATING_CONTRACT = 4;
static int const PROB_CONTRACT = 25;				// Percent, after a mission
static int const BONUS_CONTRACT = 500;				// For every part and point of difficulty
static int const DAYS_CONTRACT = 14;				// For every part

static char const *const OFFER = "Contract offer: ";
static char const *const ACCEPTED = "Contract accepted: ";
static char const *const MARK = "CONTRACT %d %d %d %63[^\n]";


bool ContractGenerator::IsPart ( Mission const *mission, int &part, int &parts, int &bonus, char *rival, unsigned int size )
{

	char name [64];
	if ( sscanf ( mission->completionE, MARK, &part, &parts, &bonus, name ) != 4 ) return false;
	UplinkStrncpy ( rival, name, size );
	return true;

}

// One contract at a time is enough

static bool IsBusy ()
{

	Player *player = game->GetWorld ()->GetPlayer ();

	int part, parts, bonus;
	char rival [64];

	for ( size_t i = 0; i < player->missions.size (); ++i )
		if ( ContractGenerator::IsPart ( player->missions.get (i), part, parts, bonus, rival, sizeof ( rival ) ) ) return true;

	for ( size_t i = 0; i < player->messages.size (); ++i )
		if ( strncmp ( player->messages.get (i)->GetSubject (), OFFER, strlen ( OFFER ) ) == 0 ) return true;

	return false;

}

static void Write ( char const *from, std::string const &subject, std::string const &body )
{

	Message *message = new Message ();
	message->SetTo ( "PLAYER" );
	message->SetFrom ( from );
	message->SetSubject ( subject.c_str () );
	message->SetBody ( body.c_str () );
	message->Send ();

}

static Computer *RivalComputer ( char const *rival, bool mainframe )
{

	return game->GetWorld ()->GetComputer ( mainframe ? NameGenerator::GenerateCentralMainframeName ( rival )
													  : NameGenerator::GenerateInternalServicesServerName ( rival ) );

}

static int PartsFor ( int rating )
{

	return rating < 7 ? 3 : rating < 10 ? 4 : 5;

}

bool ContractGenerator::MakeOffer ( Company *employer )
{

	UplinkAssert ( employer );
	if ( IsBusy () ) return false;

	// Rivals as large as those of the ordinary missions for this rating

	int const rating = game->GetWorld ()->GetPlayer ()->rating.uplinkrating;
	int const maxsize = rating < 7 ? 54 : rating < 10 ? 64 : rating < 13 ? 71 : -1;

	Computer *target = Relations::Target ( COMPUTER_TYPE_CENTRALMAINFRAME, employer, maxsize );
	if ( !target || Routes::Limit ( target ) ) target = Routes::GetRandomComputer ( COMPUTER_TYPE_CENTRALMAINFRAME, employer->name, maxsize );
	if ( !target || Routes::Limit ( target ) || ( maxsize != -1 && game->GetWorld ()->GetCompany ( target->companyname )->size >= maxsize ) ) return false;

	std::string const rival = target->companyname;
	if ( rival == employer->name || rival.size () > 38 || !RivalComputer ( rival.c_str (), false ) ) return false;

	int const parts = PartsFor ( rating );

	char contact [SIZE_PERSON_NAME];
	UplinkSnprintf ( contact, sizeof ( contact ), "internal@%s.net", NameGenerator::GenerateEmailDomain ( employer->name ) );

	std::ostringstream body;
	body << "We are impressed with your work for us and would like to offer you more of it." << std::endl
		 << std::endl
		 << "This is not on the mission list of Uplink. We have a problem with " << rival << ", and we want it solved in "
		 << parts << " steps by one agent only." << std::endl
		 << std::endl
		 << "Every step is paid like an ordinary job. When all of them are done you receive a bonus, which grows with your "
			"Uplink rating." << std::endl
		 << std::endl
		 << "Reply to this mail to accept, we take every answer as a yes. You will then hear from us about the first step." << std::endl
		 << "If you are not interested, delete it." << std::endl;

	Write ( contact, OFFER + rival, body.str () );
	return true;

}

// Finds, breaks and takes away: every contract ends with the mainframe

static Mission *MakePart ( Company *employer, char const *rival, int part, int parts, int difficulty )
{

	Computer *server = RivalComputer ( rival, false );
	Computer *mainframe = RivalComputer ( rival, true );
	if ( !server || !mainframe ) return NULL;

	if ( part == parts )	return MissionGenerator::Generate_RemoveComputer ( employer, mainframe, difficulty );

	switch ( part ) {
		case 1  :			return MissionGenerator::Generate_StealSingleFile ( employer, server, difficulty );
		case 2  :			return MissionGenerator::Generate_PlantFile ( employer, server, difficulty );
		case 3  :			return MissionGenerator::Generate_DestroySingleFile ( employer, server, difficulty );
		default :			return MissionGenerator::Generate_StealSingleFile ( employer, mainframe, difficulty );
	}

}

static bool GivePart ( Company *employer, std::string const &rival, int part, int parts, int bonus )
{

	Player *player = game->GetWorld ()->GetPlayer ();
	int const difficulty = std::max ( 4, std::min ( player->rating.uplinkrating, 12 ) );

	Mission *mission = NULL;
	for ( int i = 0; i < 20 && !mission; ++i ) mission = MakePart ( employer, rival.c_str (), part, parts, difficulty );
	if ( !mission ) return false;

	// It was put on the list for everybody

	CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	UplinkAssert ( uplink );
	for ( int i = 0; i < (int) uplink->missions.size (); ++i )
		if ( uplink->missions.get (i) == mission ) {
			uplink->RemoveMission (i);
			break;
		}

	char mark [SIZE_MISSION_COMPLETION];
	UplinkSnprintf ( mark, sizeof ( mark ), "CONTRACT %d %d %d %s", part, parts, bonus, rival.c_str () );
	UplinkStrncpy ( mission->completionE, mark, sizeof ( mission->completionE ) );

	player->GiveMission ( mission, DAYS_CONTRACT );

	std::ostringstream body;
	body << "Step " << part << " of " << parts << " against " << rival << ":" << std::endl
		 << mission->description << std::endl
		 << std::endl;

	if ( part == 1 )			body << "We want to know what they know before we begin." << std::endl;
	else if ( part == parts )	body << "This is the last step. Take their mainframe down." << std::endl;
	else						body << "Good work. They still have no idea what is coming." << std::endl;

	body << std::endl
		 << "You will find the details in your mission list. This step pays " << mission->payment << " credits." << std::endl;

	Write ( mission->contact, "Contract against " + rival, body.str () );
	return true;

}

bool ContractGenerator::PlayerWrites ( Message *message )
{

	UplinkAssert ( message );

	Player *player = game->GetWorld ()->GetPlayer ();

	for ( size_t i = 0; i < player->messages.size (); ++i ) {

		// The answer to a mail repeats its subject

		Message *offer = player->messages.get (i);
		std::string const subject = offer->GetSubject ();
		if ( subject.compare ( 0, strlen ( OFFER ), OFFER ) != 0 ) continue;
		if ( strcmp ( offer->from, message->to ) != 0 || !strstr ( message->GetBody (), subject.c_str () ) ) continue;

		std::string const rival = subject.substr ( strlen ( OFFER ) );
		int const rating = player->rating.uplinkrating;
		int const parts = PartsFor ( rating );
		int const bonus = parts * std::max ( rating, MINRATING_CONTRACT ) * BONUS_CONTRACT;

		// Whose address is it?

		Company *employer = NULL;
		DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
		for ( size_t c = 0; c < all->size () && !employer; ++c ) {
			if ( !all->valid (c) ) continue;
			char contact [SIZE_PERSON_NAME];
			UplinkSnprintf ( contact, sizeof ( contact ), "internal@%s.net", NameGenerator::GenerateEmailDomain ( all->get (c)->name ) );
			if ( strcmp ( contact, offer->from ) == 0 ) employer = all->get (c);
		}
		delete all;

		if ( !employer || Relations::Refuses ( employer ) || !GivePart ( employer, rival, 1, parts, bonus ) ) {
			offer->SetSubject ( ( std::string ( "Contract withdrawn: " ) + rival ).c_str () );
			Write ( message->to, "Contract withdrawn", "The matter has been settled in the meantime. We will contact you again.\n" );
		}
		else
			offer->SetSubject ( ( ACCEPTED + rival ).c_str () );

		return true;

	}

	return false;

}

void ContractGenerator::MissionCompleted ( Mission const *mission )
{

	UplinkAssert ( mission );

	Player *player = game->GetWorld ()->GetPlayer ();
	Company *employer = game->GetWorld ()->GetCompany ( mission->employer );
	if ( !employer ) return;

	int part, parts, bonus;
	char name [64];

	if ( IsPart ( mission, part, parts, bonus, name, sizeof ( name ) ) ) {

		std::string const rival = name;

		if ( part < parts && GivePart ( employer, rival, part + 1, parts, bonus ) ) return;

		if ( part < parts ) bonus = bonus * part / parts;				// The rival is gone, for the rest nothing is due

		std::ostringstream body;
		body << "Our business with " << rival << " is finished." << std::endl
			 << std::endl
			 << "Bonus transferred : " << bonus << "c" << std::endl
			 << std::endl
			 << "It was a pleasure to work with you." << std::endl;

		player->ChangeBalance ( bonus, "Contract bonus" );
		player->rating.ChangeUplinkScore ( mission->difficulty );
		Relations::ContractDone ( employer );
		Write ( mission->contact, "Contract fulfilled", body.str () );
		return;

	}

	// Only for missions that somebody other than the plot has given

	if ( mission->TYPE == MISSION_SPECIAL || mission->TYPE >= 20 || game->GetWorld ()->plotgenerator.IsPlotCompany ( mission->employer ) ) return;
	if ( player->rating.uplinkrating < MINRATING_CONTRACT || employer->TYPE == COMPANYTYPE_GOVERNMENT ) return;
	int const chance = Relations::Level ( employer ) == Relations::TRUSTS ? PROB_CONTRACT_TRUSTS : PROB_CONTRACT;
	if ( !Relations::Refuses ( employer ) && NumberGenerator::RandomNumber ( 100 ) < chance ) MakeOffer ( employer );

}
