#ifdef WIN32
#include <windows.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <vector>

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/agent.h"
#include "world/message.h"
#include "world/player.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/offers.h"
#include "world/generator/relations.h"
#include "world/generator/worldgenerator.h"

#include "mmgr.h"


static char const *const OFFER = "Private offer";
static char const *const ACCEPTED = "Private offer accepted";

// What honourable and ruthless companies want.  The kind of the job and how they write about it

struct Wish {
	int side;
	int kind;
	char const *text;
};

static Wish const WISHES [] = {
	{  1, MISSION_DESTROYFILE,		"A company has files that it should never have had. We want them destroyed, not copied. Nobody shall make money from them, we neither." },
	{  1, MISSION_REMOVECOMPUTER,	"There is a computer that does nothing but harm. We have asked its owner politely, and more than once. Now we want it to be gone." },
	{  1, MISSION_CLOSEACCOUNT,		"Somebody pays for a dirty business from one account. Without the account there is no business. Close it for us." },
	{ -1, MISSION_FRAMEUSER,		"Somebody is in our way and has done nothing that a court would mind. We would like you to help the court a little." },
	{ -1, MISSION_TRACEUSER,		"One of your colleagues has been in our computers. We want the name. What happens afterwards need not bother you." },
	{ -1, MISSION_REMOVEUSER,		"A certain person has to disappear from every computer there is, as if there had never been anybody of this name." }
};
static int const NUM_WISHES = sizeof ( WISHES ) / sizeof ( WISHES [0] );


Offers::Offers ()
{

	kind = MISSION_NONE;

}

static std::string Address ( char const *company )
{

	return std::string ( "internal@" ) + NameGenerator::GenerateEmailDomain ( company ) + ".net";

}

static void Write ( char const *from, char const *subject, std::string const &body )
{

	Message *message = new Message ();
	message->SetTo ( "PLAYER" );
	message->SetFrom ( from );
	message->SetSubject ( subject );
	message->SetBody ( body.c_str () );
	message->Send ();

}

int Offers::Side ()
{

	int const points = game->GetWorld ()->GetPlayer ()->rating.neuromancerscore;
	return points < REPUTATION_RUTHLESS ? -1 : points >= REPUTATION_HONOURABLE ? 1 : 0;

}

void Offers::Forget ()
{

	{
		CrissCross::System::MutexHolder lock ( &m );
		company = "";
		kind = MISSION_NONE;
	}
	game->GetWorld ()->plotgenerator.Dirty ();

}

bool Offers::Send ()
{

	int const side = Side ();
	if ( side == 0 || !company.empty () || game->GetWorld ()->GetPlayer ()->rating.uplinkrating < OFFER_MINRATING ) return false;

	std::vector <Company *> possible;
	DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i )
		if ( all->valid (i) && Relations::Character ( all->get (i) ) == side && !Relations::Refuses ( all->get (i) ) ) possible.push_back ( all->get (i) );
	delete all;
	if ( possible.empty () ) return false;
	Company const *client = possible [NumberGenerator::RandomNumber ( (int) possible.size () )];

	std::vector <Wish const *> wishes;
	for ( int i = 0; i < NUM_WISHES; ++i ) if ( WISHES [i].side == side ) wishes.push_back ( &(WISHES [i]) );
	Wish const *wish = wishes [NumberGenerator::RandomNumber ( (int) wishes.size () )];

	{
		CrissCross::System::MutexHolder lock ( &m );
		company = client->name;
		kind = wish->kind;
		until.SetDate ( &(game->GetWorld ()->date) );
		until.AdvanceDay ( OFFER_ANSWER_DAYS );
	}
	game->GetWorld ()->plotgenerator.Dirty ();

	std::string body = side > 0 ? "People say that you have principles. That is rare in your trade, and it is why we write to you and not to Uplink.\n\n"
								: "People say that you do not ask many questions. We like that, and it is why we write to you and not to Uplink.\n\n";
	body += wish->text;
	body += "\n\nWe pay a quarter more than what is usual for such a job, when it is done.\n\n"
			"Reply to this mail to accept. We wait for five days, then we ask somebody else.\n";
	Write ( Address ( client->name ).c_str (), OFFER, body );
	return true;

}

// Another agent breaks into a computer of the client, and leaves a trail that ends at home

static Mission *MakeTrace ( Company *employer )
{

	Computer *comp = game->GetWorld ()->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( employer->name ) );
	if ( !comp || !comp->isrunning ) return NULL;

	Agent *hacker = WorldGenerator::GetRandomAgent ();
	if ( !hacker || strcmp ( hacker->name, "PLAYER" ) == 0 ) return NULL;

	hacker->Connect ( comp->ip );
	Date when;
	when.SetDate ( &(game->GetWorld ()->date) );
	hacker->connection.Disconnect ();
	hacker->connection.Reset ();
	return MissionGenerator::Generate_TraceHacker ( comp, hacker, &when, MINDIFFICULTY_MISSION_TRACEUSER );

}

Mission *Offers::Make ( Company *employer, int kind )
{

	int const rating = std::max ( 4, std::min ( game->GetWorld ()->GetPlayer ()->rating.uplinkrating, 12 ) );
	int const maxsize = rating < 7 ? 59 : rating < 10 ? 64 : rating < 13 ? 71 : -1;

	switch ( kind ) {

		case MISSION_DESTROYFILE :
		{
			Computer *target = Relations::Target ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, employer, maxsize );
			return target ? MissionGenerator::Generate_DestroySingleFile ( employer, target, rating ) : NULL;
		}

		case MISSION_REMOVECOMPUTER :
		{
			Computer *target = Relations::Target ( COMPUTER_TYPE_INTERNALSERVICESMACHINE | COMPUTER_TYPE_CENTRALMAINFRAME, employer, maxsize );
			return target ? MissionGenerator::Generate_RemoveComputer ( employer, target, rating ) : NULL;
		}

		case MISSION_CLOSEACCOUNT :		return MissionGenerator::Generate_RemoveRecord_CloseAccount ( employer );
		case MISSION_FRAMEUSER :		return MissionGenerator::Generate_FrameUser ( employer, rating, NULL, NULL );
		case MISSION_TRACEUSER :		return MakeTrace ( employer );
		case MISSION_REMOVEUSER :		return MissionGenerator::Generate_RemoveUser ( employer );
		default :						return NULL;

	}

}

bool Offers::PlayerWrites ( Message *message )
{

	UplinkAssert ( message );
	Player *player = game->GetWorld ()->GetPlayer ();

	// The answer to a mail repeats its subject

	Message *offer = NULL;
	for ( size_t i = 0; i < player->messages.size (); ++i ) {
		Message *mail = player->messages.get (i);
		if ( strncmp ( mail->GetSubject (), OFFER, strlen ( OFFER ) ) == 0 && strcmp ( mail->from, message->to ) == 0 &&
			 strstr ( message->GetBody (), OFFER ) && ( !offer || strcmp ( mail->GetSubject (), OFFER ) == 0 ) ) offer = mail;	// Rather one without an answer
	}
	if ( !offer ) return false;

	Company *client = company.empty () ? NULL : game->GetWorld ()->GetCompany ( company.c_str () );
	bool const waiting = client && Address ( client->name ) == message->to && strcmp ( offer->GetSubject (), ACCEPTED ) != 0 &&
						 game->GetWorld ()->date.Before ( &until ) && !Relations::Refuses ( client );

	Mission *mission = NULL;
	for ( int i = 0; i < 20 && waiting && !mission; ++i ) mission = Make ( client, kind );
	if ( waiting ) Forget ();

	if ( !mission ) {
		Write ( message->to, "Too late", "The matter has been settled in the meantime. Somebody else was faster. We may write to you again.\n" );
		return true;
	}

	// It was put on the list for everybody

	CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	UplinkAssert ( uplink );
	int const index = uplink->missions.find ( mission );
	if ( index != -1 ) uplink->RemoveMission ( index );

	Relations::Pay ( mission, BONUS_MAX );
	mission->SetRace ( Mission::RACE_NEVER );
	player->GiveMission ( mission, OFFER_DUE_DAYS );
	offer->SetSubject ( ACCEPTED );

	char payment [32];
	UplinkSnprintf ( payment, sizeof ( payment ), "%d", mission->payment );
	Write ( message->to, "We have an agreement", std::string ( "Good. This is what we need:\n\n" ) + mission->description +
			"\n\nYou will find the details in your mission list. We pay " + payment + " credits when it is done.\n" );
	return true;

}

void Offers::Update ()
{

	Date *now = &(game->GetWorld ()->date);

	if ( !company.empty () && !now->Before ( &until ) ) Forget ();

	bool const first = next.GetYear () < 2000;
	if ( !first && now->Before ( &next ) ) return;
	if ( !first ) Send ();

	{
		CrissCross::System::MutexHolder lock ( &m );
		next.SetDate ( now );
		next.AdvanceDay ( OFFER_DAYS - 2 + NumberGenerator::RandomNumber ( 5 ) );
	}
	game->GetWorld ()->plotgenerator.Dirty ();

}

void Offers::Load ( DataFormat *data )
{

	char const *text = data->getData ( "offernext" );
	if ( text ) next.SetDate ( text );
	text = data->getData ( "offercompany" );
	company = text ? text : "";
	kind = data->getInt ( "offerkind" );
	text = data->getData ( "offeruntil" );
	if ( text ) until.SetDate ( text );

}

void Offers::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );
	data->insert ( "offernext", next.GetSaveString ().c_str (), DataFormat::TYPE_STRING );
	data->insert ( "offercompany", company.c_str (), DataFormat::TYPE_STRING );
	data->insert ( "offerkind", kind );
	data->insert ( "offeruntil", until.GetSaveString ().c_str (), DataFormat::TYPE_STRING );

}
