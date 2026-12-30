#ifdef WIN32
#include <windows.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/generator/contracts.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/relations.h"
#include "world/generator/worldgenerator.h"

#include "mmgr.h"


// Those of stories and jokes, which no ordinary job is about

static char const *const SPECIAL [] = { "Uplink", "Uplink Laboratories", "Government", "Protovision", "OCP", "Steve Jackson Games", "Introversion Software" };
static int const NUM_SPECIAL = sizeof ( SPECIAL ) / sizeof ( SPECIAL [0] );


static Company *Find ( std::string const &name )
{

	return game->GetWorld ()->GetCompany ( name.c_str () );

}

static std::vector <Company *> AllOrdinary ()
{

	std::vector <Company *> companies;
	DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i )
		if ( all->valid (i) && Relations::Ordinary ( all->get (i) ) ) companies.push_back ( all->get (i) );
	delete all;
	return companies;

}


Relations::Relations ()
{
}

bool Relations::Ordinary ( Company const *company )
{

	if ( !company || ( company->TYPE != COMPANYTYPE_COMMERCIAL && company->TYPE != COMPANYTYPE_INDUSTRIAL && company->TYPE != COMPANYTYPE_ACADEMIC ) ) return false;
	for ( int i = 0; i < NUM_SPECIAL; ++i ) if ( strcmp ( company->name, SPECIAL [i] ) == 0 ) return false;
	if ( game->GetWorld ()->plotgenerator.IsPlotCompany ( company->name ) ) return false;
	return game->GetWorld ()->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( company->name ) ) != NULL;

}

// ============================================================================
// Partners and rivals


static void Shuffle ( std::vector <int> &order )
{

	for ( size_t i = order.size (); i > 1; --i ) std::swap ( order [i - 1], order [NumberGenerator::RandomNumber ( (int) i )] );

}

void Relations::Draw ()
{

	std::vector <Company *> companies, all = AllOrdinary ();
	for ( size_t i = 0; i < all.size (); ++i ) if ( all [i]->partners.empty () ) companies.push_back ( all [i] );
	int const count = (int) companies.size ();
	if ( count < 7 ) return;

	// Everybody stands in two rings, and those beside them are the partners in one and the rivals in the other

	std::vector <int> friends, foes, before ( count ), after ( count );
	for ( int i = 0; i < count; ++i ) friends.push_back (i);
	foes = friends;
	Shuffle ( friends );
	for ( int i = 0; i < count; ++i ) {
		before [friends [i]] = friends [( i + count - 1 ) % count];
		after [friends [i]] = friends [( i + 1 ) % count];
	}

	bool twice = true;
	while ( twice ) {
		Shuffle ( foes );
		twice = false;
		for ( int i = 0; i < count && !twice; ++i ) {
			int const next = foes [( i + 1 ) % count];
			twice = before [foes [i]] == next || after [foes [i]] == next;
		}
	}

	std::vector <std::string> rivals ( count );
	for ( int i = 0; i < count; ++i )
		rivals [foes [i]] = std::string ( companies [foes [( i + count - 1 ) % count]]->name ) + ";" + companies [foes [( i + 1 ) % count]]->name;
	for ( int i = 0; i < count; ++i )
		companies [i]->SetNeighbours ( std::string ( companies [before [i]]->name ) + ";" + companies [after [i]]->name, rivals [i] );

}

std::vector <std::string> Relations::Existing ( std::string const &names )
{

	std::vector <std::string> existing;
	std::string rest = names;
	while ( !rest.empty () ) {
		size_t const end = rest.find ( ';' );
		std::string const name = rest.substr ( 0, end );
		rest = end == std::string::npos ? "" : rest.substr ( end + 1 );
		if ( Find ( name ) ) existing.push_back ( name );
	}
	return existing;

}

std::vector <std::string> Relations::Partners ( Company const *company )
{

	return company ? Existing ( company->partners ) : std::vector <std::string> ();

}

std::vector <std::string> Relations::Rivals ( Company const *company )
{

	return company ? Existing ( company->rivals ) : std::vector <std::string> ();

}

static std::string Pair ( std::string const &company, std::string const &rival )
{

	return company < rival ? company + ";" + rival : rival + ";" + company;

}

bool Relations::Knows ( std::string const &company, std::string const &rival )
{

	return game->GetWorld ()->plotgenerator.relations.known.count ( Pair ( company, rival ) ) != 0;

}

void Relations::Learn ( std::string const &company, std::string const &rival )
{

	std::vector <std::string> const rivals = Rivals ( Find ( company ) );
	if ( std::find ( rivals.begin (), rivals.end (), rival ) == rivals.end () || Knows ( company, rival ) ) return;

	Relations &relations = game->GetWorld ()->plotgenerator.relations;
	{
		CrissCross::System::MutexHolder lock ( &relations.m );
		relations.known.insert ( Pair ( company, rival ) );
	}
	game->GetWorld ()->plotgenerator.Dirty ();

}

// ============================================================================
// Opinions


int Relations::Level ( Company const *company )
{

	int const opinion = company ? company->opinion : 0;
	if ( opinion <= RELATION_HOSTILE )		return HOSTILE;
	if ( opinion <= RELATION_DISTRUSTS )	return DISTRUSTS;
	if ( opinion >= RELATION_TRUSTS )		return TRUSTS;
	if ( opinion >= RELATION_FRIENDLY )		return FRIENDLY;
	return NEUTRAL;

}

char const *Relations::Word ( int level )
{

	static char const *const words [] = { "Hostile", "Distrusts you", "Neutral", "Friendly", "Trusts you" };
	UplinkAssert ( level >= HOSTILE && level <= TRUSTS );
	return words [level];

}

void Relations::Change ( Company *company, int amount )
{

	if ( !Ordinary ( company ) || amount == 0 ) return;
	company->SetOpinion ( std::max ( -100, std::min ( company->opinion + amount, 100 ) ) );

}

void Relations::ChangeAll ( std::vector <std::string> const &names, int amount )
{

	for ( size_t i = 0; i < names.size (); ++i ) Change ( Find ( names [i] ), amount );

}

bool Relations::Counts ( Mission const *mission )
{

	return mission->TYPE != MISSION_PAYFINE && mission->TYPE != MISSION_SPECIAL && mission->TYPE != MISSION_NONE;

}

void Relations::Done ( Mission const *mission )
{

	UplinkAssert ( mission );
	Company *employer = Find ( mission->employer );
	if ( !Counts ( mission ) || !Ordinary ( employer ) ) return;

	int part, parts, bonus;
	char rival [SIZE_COMPANY_NAME];
	if ( ContractGenerator::IsPart ( mission, part, parts, bonus, rival, sizeof ( rival ) ) ) {
		Change ( employer, RELATION_PART );
		return;
	}
	Change ( employer, RELATION_JOB );
	ChangeAll ( Partners ( employer ), RELATION_JOB_PARTNER );

}

void Relations::ContractDone ( Company *employer )
{

	if ( !Ordinary ( employer ) ) return;
	Change ( employer, RELATION_CONTRACT );
	ChangeAll ( Partners ( employer ), RELATION_CONTRACT_PARTNER );

}

void Relations::Failed ( Mission const *mission )
{

	UplinkAssert ( mission );
	if ( Counts ( mission ) ) Change ( Find ( mission->employer ), RELATION_FAILED );

}

void Relations::Discovered ( Computer const *comp )
{

	UplinkAssert ( comp );
	Company *company = Find ( comp->companyname );
	if ( !Ordinary ( company ) ) return;

	// A trace and the logs of the same visit are one discovery

	Relations &relations = game->GetWorld ()->plotgenerator.relations;
	Date yesterday;
	yesterday.SetDate ( &(game->GetWorld ()->date) );
	yesterday.AdvanceDay ( -1 );
	std::map <std::string, Date>::const_iterator const last = relations.found.find ( company->name );
	if ( last != relations.found.end () && last->second.After ( &yesterday ) ) return;

	{
		CrissCross::System::MutexHolder lock ( &relations.m );
		relations.found [company->name].SetDate ( &(game->GetWorld ()->date) );
	}
	game->GetWorld ()->plotgenerator.Dirty ();

	Change ( company, RELATION_CAUGHT );
	ChangeAll ( Partners ( company ), RELATION_CAUGHT_PARTNER );
	ChangeAll ( Rivals ( company ), RELATION_CAUGHT_RIVAL );

}

// ============================================================================
// Jobs


Company *Relations::Client ()
{

	std::vector <Company *> circle;
	DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i )
		if ( all->valid (i) && all->get (i)->opinion > 0 && Ordinary ( all->get (i) ) ) circle.push_back ( all->get (i) );
	delete all;

	Company *client = NULL;
	for ( int i = 0; i <= RELATION_REDRAWS; ++i ) {
		bool const known = (int) circle.size () >= RELATION_CIRCLE_LEAST && NumberGenerator::RandomNumber ( 100 ) < RELATION_CIRCLE;
		client = known ? circle [NumberGenerator::RandomNumber ( (int) circle.size () )] : WorldGenerator::GetRandomCompany ();
		if ( !Refuses ( client ) ) break;
	}
	return client;

}

Computer *Relations::Target ( int TYPE, Company const *employer, int maxsize, int minsize )
{

	UplinkAssert ( employer );
	std::vector <std::string> const rivals = Rivals ( employer );

	if ( !rivals.empty () && NumberGenerator::RandomNumber ( 100 ) < RELATION_RIVAL_TARGET ) {

		// The same conditions as for all others, see WorldGenerator::GetRandomComputer

		std::vector <Computer *> fitting;
		DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
		for ( size_t i = 0; i < all->size (); ++i ) {
			Computer *comp = all->valid (i) ? all->get (i) : NULL;
			if ( !comp || !( comp->TYPE & TYPE ) || !comp->istargetable || !comp->isrunning ) continue;
			if ( std::find ( rivals.begin (), rivals.end (), comp->companyname ) == rivals.end () ) continue;
			int const size = Find ( comp->companyname )->size;
			if ( ( maxsize != -1 && size >= maxsize ) || size < minsize || MissionGenerator::IsIPTargetOfMissions ( comp->ip ) ) continue;
			fitting.push_back ( comp );
		}
		delete all;
		if ( !fitting.empty () ) return fitting [NumberGenerator::RandomNumber ( (int) fitting.size () )];

	}
	return WorldGenerator::GetRandomComputer ( TYPE, employer->name, maxsize, minsize );

}

int Relations::Bonus ( Company const *client )
{

	int const level = Level ( client );
	return std::min ( level == TRUSTS ? BONUS_TRUSTS : level == FRIENDLY ? BONUS_FRIENDLY : 0, BONUS_STANDING_MAX );

}

void Relations::Pay ( Mission *mission, int percent )
{

	UplinkAssert ( mission );
	if ( percent <= 0 || mission->payment <= 0 ) return;

	int const before = mission->payment, most = mission->maxpayment;
	int const payment = ( before * ( 100 + percent ) + 5000 ) / 10000 * 100;
	mission->SetPayment ( std::max ( payment, before ), std::max ( ( most * ( 100 + percent ) + 5000 ) / 10000 * 100, most ) );

	// The page of the job says it as well

	char old [32], now [32];
	UplinkSnprintf ( old, sizeof ( old ), "is %d credits", before );
	UplinkSnprintf ( now, sizeof ( now ), "is %d credits", mission->payment );
	std::string details = mission->GetDetails () ? mission->GetDetails () : "";
	size_t const at = details.find ( old );
	if ( at == std::string::npos ) return;
	details.replace ( at, strlen ( old ), now );
	mission->SetDetails ( details.c_str () );

}

char const *Relations::Refuses ( Company const *client )
{

	if ( !Ordinary ( client ) ) return NULL;
	if ( Level ( client ) == HOSTILE ) return "We remember what you did to us. Find another client.";
	return NULL;

}

char const *Relations::ClientLine ( Mission const *mission )
{

	UplinkAssert ( mission );
	Company const *client = Find ( mission->employer );
	if ( !Counts ( mission ) || !Ordinary ( client ) ) return NULL;

	switch ( Level ( client ) ) {
		case TRUSTS		:	return "The client trusts you.";
		case FRIENDLY	:	return "The client has worked with you before.";
		case DISTRUSTS	:
		case HOSTILE	:	return "The client has heard bad things about you.";
		default			:	return NULL;
	}

}

void Relations::Accepted ( Mission const *mission )
{

	UplinkAssert ( mission );
	VLocation *vl = game->GetWorld ()->GetVLocation ( mission->completionA );
	Computer *comp = vl ? vl->GetComputer () : NULL;
	if ( comp && Counts ( mission ) ) Learn ( mission->employer, comp->companyname );

}

// ============================================================================


void Relations::Update ()
{

	Date *now = &(game->GetWorld ()->date);

	if ( nextdecay.GetYear () < 2000 ) {				// A new game
		CrissCross::System::MutexHolder lock ( &m );
		nextdecay.SetDate ( now );
		nextdecay.AdvanceDay ( RELATION_DECAY_DAYS );
	}

	while ( now->After ( &nextdecay ) ) {

		DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
		for ( size_t i = 0; i < all->size (); ++i ) {
			Company *company = all->valid (i) ? all->get (i) : NULL;
			if ( company && company->opinion != 0 ) company->SetOpinion ( company->opinion + ( company->opinion > 0 ? -1 : 1 ) );
		}
		delete all;

		Date limit;
		limit.SetDate ( now );
		limit.AdvanceDay ( -1 );
		{
			CrissCross::System::MutexHolder lock ( &m );
			nextdecay.AdvanceDay ( RELATION_DECAY_DAYS );
			for ( std::map <std::string, Date>::iterator i = found.begin (); i != found.end (); )
				if ( i->second.Before ( &limit ) ) found.erase ( i++ );
				else ++i;
		}
		game->GetWorld ()->plotgenerator.Dirty ();

	}

}

// ============================================================================
// One line for each thing, its name first


void Relations::Load ( DataFormat *data )
{

	found.clear ();
	known.clear ();
	char const *text = data->getData ( "relations" );
	std::string rest = text ? text : "";

	while ( !rest.empty () ) {

		size_t const end = rest.find ( '\n' );
		std::string const line = rest.substr ( 0, end );
		rest = end == std::string::npos ? "" : rest.substr ( end + 1 );

		std::vector <std::string> fields;
		std::string left = line;
		for ( size_t split = left.find ( ';' ); split != std::string::npos; split = left.find ( ';' ) ) {
			fields.push_back ( left.substr ( 0, split ) );
			left = left.substr ( split + 1 );
		}

		if ( fields.size () >= 2 && fields [0] == "decay" )			nextdecay.SetDate ( fields [1].c_str () );
		else if ( fields.size () >= 3 && fields [0] == "found" )	found [fields [1]].SetDate ( fields [2].c_str () );
		else if ( fields.size () >= 3 && fields [0] == "known" )	known.insert ( fields [1] + ";" + fields [2] );

	}

}

void Relations::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );

	std::string text = "decay;" + std::string ( nextdecay.GetSaveString () ) + ";\n";
	for ( std::map <std::string, Date>::const_iterator i = found.begin (); i != found.end (); ++i )
		text += "found;" + i->first + ";" + i->second.GetSaveString () + ";\n";

	for ( std::set <std::string>::const_iterator i = known.begin (); i != known.end (); ++i ) text += "known;" + *i + ";\n";

	data->insert ( "relations", text.c_str (), DataFormat::TYPE_STRING );

}
