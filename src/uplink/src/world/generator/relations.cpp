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
#include "world/company/company.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/generator/contracts.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/relations.h"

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

	}

}

void Relations::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );

	std::string text = "decay;" + std::string ( nextdecay.GetSaveString () ) + ";\n";
	for ( std::map <std::string, Date>::const_iterator i = found.begin (); i != found.end (); ++i )
		text += "found;" + i->first + ";" + i->second.GetSaveString () + ";\n";

	data->insert ( "relations", text.c_str (), DataFormat::TYPE_STRING );

}
