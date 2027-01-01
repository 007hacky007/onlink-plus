#ifdef WIN32
#include <windows.h>
#endif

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
#include "world/connection.h"
#include "world/message.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/generator/computergenerator.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/prototypes.h"
#include "world/generator/relations.h"
#include "world/generator/rival.h"

#include "game/data/satellitedata.h"
#include "world/generator/satellites.h"
#include "mmgr.h"


static char const KEY [] = "Skeleton_Key";

static Prototype const PROTOTYPES [] = {

	{ "Night_Shift",	2,	SOFTWARETYPE_SECURITY,	4 },
	{ "Magpie",			3,	SOFTWARETYPE_FILEUTIL,	5 },
	{ "Long_Ear",		2,	SOFTWARETYPE_OTHER,		5 },
	{ "Mimic",			3,	SOFTWARETYPE_SECURITY,	6 },
	{ "Deep_Freeze",	4,	SOFTWARETYPE_SECURITY,	7 },
	{ KEY,				5,	SOFTWARETYPE_CRACKERS,	8 },

};

// Whoever has such a name builds things. When none fits, any company will do

static char const *const BUILDERS [] = { "Tech", "Soft", "System", "Electronic", "Robotic", "Lab", "Dynamics", "Network", "Comput", "Engineering", "Instruments", "Data" };


Prototypes::Prototypes ()
{

	keyuses = keymade = 0;

}

int Prototypes::Count ()
{

	return sizeof ( PROTOTYPES ) / sizeof ( PROTOTYPES [0] );

}

Prototype const &Prototypes::Get ( int index )
{

	UplinkAssert ( index >= 0 && index < Count () );
	return PROTOTYPES [index];

}

Prototype const *Prototypes::Get ( char const *title )
{

	for ( int i = 0; i < Count (); ++i ) if ( strcmp ( PROTOTYPES [i].title, title ) == 0 ) return &PROTOTYPES [i];
	return NULL;

}

// The Decrypter of that rating opens it

int Prototypes::Encryption ( Prototype const &prototype )
{

	return prototype.minrating < 6 ? 3 : prototype.minrating < 8 ? 5 : 7;

}

bool Prototypes::Owned ( char const *title )
{

	Player *player = game->GetWorld ()->GetPlayer ();
	bool const key = strcmp ( title, KEY ) == 0;
	for ( int i = 0; i < 2; ++i ) {
		DataBank const &memory = player->GetGateway ( i ? GATEWAYSTATUS_SOFTWARE : GATEWAYSTATUS_FILES )->databank;
		for ( size_t j = 0; j < memory.GetDataSize (); ++j ) {
			Data const *file = memory.GetDataFile (j);
			if ( file && strcmp ( file->title, title ) == 0 && !( key && game->GetWorld ()->plotgenerator.prototypes.KeyIsBroken ( file->version ) ) ) return true;
		}
	}
	return false;

}

bool Prototypes::KeyIsBroken ( float version ) const
{

	return KeyUsesLeft () <= 0 || (int) version < keymade;

}

std::string Prototypes::Where ( char const *title ) const
{

	std::map <std::string, Place>::const_iterator const found = places.find ( title );
	return found == places.end () ? "" : found->second.ip;

}

static Computer *At ( std::string const &ip )
{

	VLocation *vl = ip.empty () ? NULL : game->GetWorld ()->GetVLocation ( ip.c_str () );
	return vl ? vl->GetComputer () : NULL;

}

static void TakeAway ( Computer *comp, char const *title )
{

	for ( size_t i = 0; comp && i < comp->databank.GetDataSize (); ++i ) {
		Data *file = comp->databank.GetDataFile (i);
		if ( file && strcmp ( file->title, title ) == 0 ) comp->databank.RemoveDataFile (i);
	}

}

Computer *Prototypes::Home ( Prototype const &prototype ) const
{

	int const largest = prototype.minrating < 6 ? 59 : prototype.minrating < 8 ? 64 : 71;		// Access control begins at 72
	std::vector <Computer *> builders, others;

	// Somebody who can go there finds some of them in a place without a cable

	if ( Satellites::TunerVersion () > 0 && NumberGenerator::RandomNumber ( PLACE_PROTOTYPE_ONE_IN ) == 0 ) {
		std::vector <Computer *> remote;
		Satellites const &satellites = TheSatellites ();
		for ( int i = 0; i < (int) satellites.NumPlaces (); ++i ) {
			Computer *comp = At ( satellites.GetPlace ( i ).ip );
			bool taken = !comp || !comp->isrunning || !Relations::Ordinary ( game->GetWorld ()->GetCompany ( comp->companyname ) );
			for ( std::map <std::string, Place>::const_iterator j = places.begin (); j != places.end (); ++j ) taken = taken || At ( j->second.ip ) == comp;
			if ( !taken ) remote.push_back ( comp );
		}
		if ( !remote.empty () ) return remote [NumberGenerator::RandomNumber ( (int) remote.size () )];
	}

	DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i ) {

		Company const *company = all->valid (i) ? all->get (i) : NULL;
		if ( !company || company->size > largest || !Relations::Ordinary ( company ) ) continue;

		bool taken = false, builder = false;
		for ( std::map <std::string, Place>::const_iterator j = places.begin (); j != places.end (); ++j ) taken = taken || ( At ( j->second.ip ) && strcmp ( At ( j->second.ip )->companyname, company->name ) == 0 );
		if ( taken ) continue;
		for ( size_t j = 0; j < sizeof ( BUILDERS ) / sizeof ( BUILDERS [0] ); ++j ) builder = builder || strstr ( company->name, BUILDERS [j] );

		for ( int j = 0; j < ( prototype.minrating < 8 ? 1 : 2 ); ++j ) {
			Computer *comp = game->GetWorld ()->GetComputer ( j ? NameGenerator::GenerateCentralMainframeName ( company->name ) : NameGenerator::GenerateInternalServicesServerName ( company->name ) );
			if ( comp && comp->isrunning && comp->istargetable && !MissionGenerator::IsIPTargetOfMissions ( comp->ip ) ) ( builder ? builders : others ).push_back ( comp );
		}

	}
	delete all;

	std::vector <Computer *> const &homes = builders.empty () ? others : builders;
	return homes.empty () ? NULL : homes [NumberGenerator::RandomNumber ( (int) homes.size () )];

}

bool Prototypes::Put ( Prototype const &prototype, Computer *comp )
{

	UplinkAssert ( comp );
	if ( comp->databank.generate ) generateRandomData ( comp );

	bool const key = strcmp ( prototype.title, KEY ) == 0;
	Data *file = new Data ();
	file->SetTitle ( prototype.title );
	file->SetDetails ( DATATYPE_PROGRAM, prototype.size, Encryption ( prototype ), 0, 0, key ? keymade + 1.0f : 1.0f, prototype.softwareTYPE );
	if ( comp->databank.FindValidPlacement ( file ) == (size_t) -1 ) comp->databank.setSize ( comp->databank.GetSize () + prototype.size + 2 );
	if ( !comp->databank.insert ( file ) ) {
		file->Deleteme ( true );
		return false;
	}

	CrissCross::System::MutexHolder lock ( &m );
	places [prototype.title].ip = comp->ip;
	if ( key ) {
		keyuses = 0;
		++keymade;
	}
	return true;

}

void Prototypes::UseKey ()
{

	{
		CrissCross::System::MutexHolder lock ( &m );
		++keyuses;
	}
	game->GetWorld ()->plotgenerator.Dirty ();
	if ( KeyUsesLeft () > 0 ) return;

	Player *player = game->GetWorld ()->GetPlayer ();
	TakeAway ( player->GetGateway ( GATEWAYSTATUS_FILES ), KEY );
	TakeAway ( player->GetGateway ( GATEWAYSTATUS_SOFTWARE ), KEY );
	TakeAway ( At ( Where ( KEY ) ), KEY );									// Used up on the day it was found

}

void Prototypes::Look ()
{

	Date *now = &(game->GetWorld ()->date);
	Player *player = game->GetWorld ()->GetPlayer ();
	std::string const visited = player->IsConnected () ? player->GetConnection ()->GetTarget () : "";

	// What has become of those that were somewhere

	int placed = 0;
	for ( int i = 0; i < Count (); ++i ) {

		char const *title = PROTOTYPES [i].title;
		Place place;
		std::map <std::string, Place>::const_iterator const old = places.find ( title );
		if ( old != places.end () ) {
			place.ip = old->second.ip;
			place.owned = old->second.owned;
			place.again.SetDate ( &(old->second.again) );
		}
		Computer *home = At ( place.ip );
		bool lost = false;

		if ( Owned ( title ) ) {
			place.owned = true;
			if ( !place.ip.empty () && place.ip != visited ) {				// They have heard of the visit, and keep it somewhere else now
				TakeAway ( home, title );
				place.ip = "";
			}
		}
		else if ( place.owned ) {
			place.owned = false;
			TakeAway ( home, title );
			place.ip = "";
			lost = true;
		}
		else if ( !place.ip.empty () && !home ) place.ip = "";				// Another home, at once
		else if ( home && !home->databank.ContainsData ( title ) ) {
			place.ip = "";
			lost = true;
		}

		if ( lost ) {
			place.again.SetDate ( now );
			place.again.AdvanceDay ( PROTOTYPE_AGAIN_DAYS );
		}
		if ( !place.ip.empty () ) ++placed;

		CrissCross::System::MutexHolder lock ( &m );
		Place &saved = places [title];
		saved.ip = place.ip;
		saved.owned = place.owned;
		saved.again.SetDate ( &(place.again) );

	}

	// New ones, for the rival first

	int const rating = player->rating.uplinkrating;
	std::vector <int> free;
	for ( int i = 0; i < Count (); ++i ) {
		Place const &place = places [PROTOTYPES [i].title];
		Date again;
		again.SetDate ( &(place.again) );
		if ( place.ip.empty () && !place.owned && PROTOTYPES [i].minrating <= rating && !now->Before ( &again ) ) free.push_back (i);
	}

	Rival const &rival = game->GetWorld ()->plotgenerator.rival;
	Agent const *agent = rival.State () == Rival::ACTIVE ? rival.Get () : NULL;

	while ( placed < PROTOTYPES_AT_ONCE && !free.empty () ) {

		size_t const which = NumberGenerator::RandomNumber ( (int) free.size () );
		Prototype const &prototype = PROTOTYPES [free [which]];
		free.erase ( free.begin () + which );

		Computer *comp = agent && rivalhad != agent->name ? At ( agent->localhost ) : NULL;
		bool const theirs = comp != NULL;
		if ( !comp ) comp = Home ( prototype );
		if ( !comp || !Put ( prototype, comp ) ) continue;
		++placed;

		if ( theirs ) {
			CrissCross::System::MutexHolder lock ( &m );
			rivalhad = agent->name;
		}

	}

	game->GetWorld ()->plotgenerator.Dirty ();

}

void Prototypes::Update ()
{

	Date *now = &(game->GetWorld ()->date);
	if ( now->Before ( &next ) || game->GetWorld ()->GetPlayer ()->rating.uplinkrating < PROTOTYPES [0].minrating ) return;
	{
		CrissCross::System::MutexHolder lock ( &m );
		next.SetDate ( now );
		next.AdvanceDay ( 1 );
	}
	Look ();

}

// ============================================================================
// Hearsay


bool Prototypes::Hint ( std::string &title, std::string &company, bool places ) const
{

	std::vector <std::string> titles, companies;
	for ( std::map <std::string, Place>::const_iterator i = this->places.begin (); i != this->places.end (); ++i ) {
		Computer const *comp = At ( i->second.ip );
		int const place = comp ? TheSatellites ().PlaceOf ( comp->ip ) : -1;
		bool const far_ = place != -1;
		if ( far_ && ( !places || !TheSatellites ().GetPlace ( place ).known ) ) continue;
		if ( !comp || i->second.owned || !Relations::Ordinary ( game->GetWorld ()->GetCompany ( comp->companyname ) ) ) continue;
		titles.push_back ( i->first );
		companies.push_back ( far_ ? comp->name : comp->companyname );
	}
	if ( titles.empty () ) return false;

	int const which = NumberGenerator::RandomNumber ( (int) titles.size () );
	title = titles [which];
	company = companies [which];
	return true;

}

void Prototypes::Tell ( Company const *company ) const
{

	UplinkAssert ( company );
	std::string title, where;
	if ( !Hint ( title, where, false ) || where == company->name ) return;

	Message *message = new Message ();
	message->SetTo ( "PLAYER" );
	message->SetFrom ( ( std::string ( "internal@" ) + NameGenerator::GenerateEmailDomain ( company->name ) + ".net" ).c_str () );
	message->SetSubject ( "Something you should know" );
	message->SetBody ( ( "You have done a lot for us, so we tell you something that is not in the news.\n\n" + where + " has built a program that no shop sells. They call it " + title +
						 ". It is said to lie on one of their own servers, encrypted, and nobody is allowed to talk about it.\n\nYou have not heard this from us.\n\nThe management of " +
						 company->name + "\n" ).c_str () );
	message->Send ();

}

// ============================================================================
// Lines: title;address;owned;again


void Prototypes::Load ( DataFormat *data )
{

	char const *text = data->getData ( "prototypes" );
	std::string rest = text ? text : "";

	while ( !rest.empty () ) {

		size_t const end = rest.find ( '\n' );
		std::string line = rest.substr ( 0, end );
		rest = end == std::string::npos ? "" : rest.substr ( end + 1 );

		std::vector <std::string> parts;
		for ( size_t split = line.find ( ';' ); split != std::string::npos; split = line.find ( ';' ) ) {
			parts.push_back ( line.substr ( 0, split ) );
			line = line.substr ( split + 1 );
		}
		parts.push_back ( line );

		if ( parts.size () == 2 && parts [0] == "next" ) next.SetDate ( parts [1].c_str () );
		else if ( parts.size () == 2 && parts [0] == "rivalhad" ) rivalhad = parts [1];
		else if ( parts.size () == 2 && parts [0] == "keyuses" ) keyuses = atoi ( parts [1].c_str () );
		else if ( parts.size () == 2 && parts [0] == "keymade" ) keymade = atoi ( parts [1].c_str () );
		else if ( parts.size () == 4 && Get ( parts [0].c_str () ) ) {
			Place &place = places [parts [0]];
			place.ip = parts [1];
			place.owned = parts [2] == "1";
			place.again.SetDate ( parts [3].c_str () );
		}

	}

}

void Prototypes::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );

	std::string text;
	char made [32];
	UplinkSnprintf ( made, sizeof ( made ), "keymade;%d\n", keymade );
	if ( !places.empty () ) text = std::string ( "next;" ) + next.GetSaveString () + "\nrivalhad;" + rivalhad + "\nkeyuses;" + (char) ( '0' + keyuses ) + "\n" + made;
	for ( std::map <std::string, Place>::const_iterator i = places.begin (); i != places.end (); ++i )
		text += i->first + ";" + i->second.ip + ( i->second.owned ? ";1;" : ";0;" ) + i->second.again.GetSaveString () + "\n";
	data->insert ( "prototypes", text.c_str (), DataFormat::TYPE_STRING );

}
