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
#include "app/serialise.h"

#include "game/game.h"
#include "game/diary.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/computer/logbank.h"
#include "world/computer/securitysystem.h"
#include "world/generator/alerts.h"
#include "world/generator/doubles.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/relations.h"

#include "mmgr.h"


static Computer *At ( char const *ip )
{

	VLocation *vl = ip && ip [0] ? game->GetWorld ()->GetVLocation ( ip ) : NULL;
	return vl ? vl->GetComputer () : NULL;

}

static bool IsOf ( char const *ip, std::string const &company )
{

	Computer const *comp = At ( ip );
	return comp && company == comp->companyname && !game->GetWorld ()->plotgenerator.doubles.Is ( comp->ip );

}

// ============================================================================


void Alerts::Dirty ()
{

	game->GetWorld ()->plotgenerator.Dirty ();

}

bool Alerts::On ( std::string const &company ) const
{

	return until.count ( company ) != 0;

}

bool Alerts::Target ( Mission const *mission ) const
{

	if ( until.empty () ) return false;
	Computer const *comp = At ( mission->completionA );
	return comp && On ( comp->companyname ) && IsOf ( comp->ip, comp->companyname );

}

bool Alerts::Visit ( char const *ip ) const
{

	if ( until.empty () ) return false;
	Computer const *comp = At ( ip );
	return comp && On ( comp->companyname ) && IsOf ( ip, comp->companyname ) && comp->tracespeed > 0 && comp->traceaction > 0 &&
		   NumberGenerator::RandomNumber ( ALERT_ADMIN_ONE_IN ) == 0;

}

bool Alerts::Busy ( std::string const &company )
{

	Player *player = game->GetWorld ()->GetPlayer ();
	if ( player->IsConnected () && IsOf ( player->GetConnection ()->GetTarget (), company ) ) return true;
	for ( size_t i = 0; i < player->missions.size (); ++i ) if ( IsOf ( player->missions.get (i)->completionA, company ) ) return true;
	return false;

}

std::vector <Computer *> Alerts::ComputersOf ( std::string const &company )
{

	std::vector <Computer *> found;
	DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i ) {
		Computer *comp = all->valid (i) ? all->get (i) : NULL;
		if ( comp && IsOf ( comp->ip, company ) ) found.push_back ( comp );
	}
	delete all;
	return found;

}

int Alerts::Count ( std::string const &company ) const
{

	int count = 0;
	for ( size_t i = 0; i < hacks.size (); ++i ) if ( hacks [i].company == company ) ++count;
	return count;

}

void Alerts::Forget ( std::string const &company )
{

	CrissCross::System::MutexHolder lock ( &m );
	for ( size_t i = hacks.size (); i-- > 0; ) if ( hacks [i].company == company ) hacks.erase ( hacks.begin () + i );

}

// ============================================================================


void Alerts::Noticed ( Computer *comp, AccessLog const *log )
{

	UplinkAssert ( comp );
	UplinkAssert ( log );
	if ( game->GetWorld ()->GetPlayer ()->rating.uplinkrating < AFFAIR_RATING_FRAMING || On ( comp->companyname ) ||
		 !Relations::Ordinary ( game->GetWorld ()->GetCompany ( comp->companyname ) ) ) return;

	// All logs of one visit are one hack, on whatever computer of the company they lie

	Date before, after;
	before.SetDate ( const_cast <Date *> ( &log->date ) );
	before.AdvanceDay ( -1 );
	after.SetDate ( const_cast <Date *> ( &log->date ) );
	after.AdvanceDay ( 1 );
	for ( size_t i = 0; i < hacks.size (); ++i )
		if ( hacks [i].company == comp->companyname && hacks [i].when.After ( &before ) && hacks [i].when.Before ( &after ) ) return;

	Hack hack;
	hack.company = comp->companyname;
	hack.when.SetDate ( const_cast <Date *> ( &log->date ) );
	{
		CrissCross::System::MutexHolder lock ( &m );
		hacks.push_back ( hack );
	}
	Dirty ();

}

// The level that belongs to the alert is kept apart, so that it can be taken back

void Alerts::Begin ( std::string const &company )
{

	std::vector <Computer *> const computers = ComputersOf ( company );
	for ( size_t i = 0; i < computers.size (); ++i )
		for ( int j = 0; j < computers [i]->security.NumSystems (); ++j ) {
			SecuritySystem *system = computers [i]->security.GetSystem (j);
			if ( !system || system->raised || system->TYPE <= SECURITY_TYPE_NONE || system->TYPE >= SECURITY_TYPE_GATEWAY || system->level + ALERT_LEVEL > ALERT_LEVEL_MOST ) continue;
			system->raised = ALERT_LEVEL;
			system->SetLevel ( system->level + ALERT_LEVEL );
		}

	Forget ( company );
	{
		CrissCross::System::MutexHolder lock ( &m );
		Date &end = until [company];
		end.SetDate ( &(game->GetWorld ()->date) );
		end.AdvanceDay ( ALERT_DAYS );
	}
	Dirty ();
	Diary::Write ( "alert", company );

}

void Alerts::End ( std::string const &company )
{

	std::vector <Computer *> const computers = ComputersOf ( company );
	for ( size_t i = 0; i < computers.size (); ++i )
		for ( int j = 0; j < computers [i]->security.NumSystems (); ++j ) {
			SecuritySystem *system = computers [i]->security.GetSystem (j);
			if ( !system || !system->raised ) continue;
			float const level = system->level - system->raised;
			system->raised = 0;
			system->SetLevel ( level );
		}
	{
		CrissCross::System::MutexHolder lock ( &m );
		until.erase ( company );
	}
	Dirty ();

}

void Alerts::Update ()
{

	Date *now = &(game->GetWorld ()->date);

	for ( std::map <std::string, Date>::const_iterator i = until.begin (); i != until.end (); ++i )
		if ( !now->Before ( &(i->second) ) ) {
			std::string const company = i->first;
			End ( company );
			return;											// The next one next time
		}
	if ( hacks.empty () ) return;

	Date limit;
	limit.SetDate ( now );
	limit.AdvanceDay ( -ALERT_WINDOW_DAYS );
	for ( size_t i = hacks.size (); i-- > 0; )
		if ( hacks [i].when.Before ( &limit ) ) {
			{
				CrissCross::System::MutexHolder lock ( &m );
				hacks.erase ( hacks.begin () + i );
			}
			Dirty ();
		}

	for ( size_t i = 0; i < hacks.size () && until.size () < ALERT_MOST; ++i ) {
		std::string const company = hacks [i].company;
		if ( Count ( company ) < ALERT_HACKS || Busy ( company ) || !Relations::Ordinary ( game->GetWorld ()->GetCompany ( company.c_str () ) ) ) continue;
		Begin ( company );
		return;
	}

}

// ============================================================================
// Lines: on;company;until and hack;company;when


void Alerts::Load ( DataFormat *data )
{

	char const *text = data->getData ( "alerts" );
	std::istringstream lines ( text ? text : "" );
	std::string line;
	while ( std::getline ( lines, line ) ) {
		std::istringstream fields ( line );
		std::string kind, company, date;
		std::getline ( fields, kind, ';' );
		std::getline ( fields, company, ';' );
		std::getline ( fields, date, ';' );
		if ( company.empty () || date.empty () ) continue;
		if ( kind == "on" ) until [company].SetDate ( date.c_str () );
		else {
			Hack hack;
			hack.company = company;
			hack.when.SetDate ( date.c_str () );
			hacks.push_back ( hack );
		}
	}

}

void Alerts::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );
	std::string text;
	for ( std::map <std::string, Date>::const_iterator i = until.begin (); i != until.end (); ++i ) text += "on;" + i->first + ";" + const_cast <Date &> ( i->second ).GetSaveString () + "\n";
	for ( size_t i = 0; i < hacks.size (); ++i ) text += "hack;" + hacks [i].company + ";" + const_cast <Date &> ( hacks [i].when ).GetSaveString () + "\n";
	data->insert ( "alerts", text.c_str (), DataFormat::TYPE_STRING );

}
