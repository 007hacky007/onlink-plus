
#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/data/data.h"

#include "lib/synchronizer/dataformat.h"

#include "world/world.h"
#include "world/connection.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/computer/lancomputer.h"
#include "world/computer/logbank.h"
#include "world/computer/recordbank.h"

#include "world/generator/backdoors.h"
#include "world/generator/jobs.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/recordgenerator.h"
#include "world/generator/sniffers.h"

#include "mmgr.h"


static char const *const LOGTEXT = "Network card set to promiscuous mode";


static Computer *GetComputer ( std::string const &ip )
{

	VLocation *vl = game->GetWorld ()->GetVLocation ( ip.c_str () );
	Computer *comp = vl ? vl->GetComputer () : NULL;
	return comp && comp->isrunning ? comp : NULL;

}


int Sniffers::Detector ( Computer const *comp )
{

	UplinkAssert ( comp );
	if ( strcmp ( comp->companyname, "PLAYER" ) == 0 || strcmp ( comp->companyname, "Uplink" ) == 0 ) return 0;

	Company *company = game->GetWorld ()->GetCompany ( comp->companyname );
	if ( !company ) return 0;

	if ( comp->TYPE == COMPUTER_TYPE_CENTRALMAINFRAME ) return 3;
	if ( comp->TYPE == COMPUTER_TYPE_LAN ) return company->size >= 65 ? 3 : 2;
	if ( comp->TYPE == COMPUTER_TYPE_INTERNALSERVICESMACHINE ) return company->size >= 60 ? 2 : 1;
	return 0;

}

bool Sniffers::Possible ( Computer *comp, int system )
{

	if ( Detector ( comp ) == 0 ) return false;
	if ( comp->TYPE != COMPUTER_TYPE_LAN ) return system == -1;
	return comp->GetOBJECTID () == OID_LANCOMPUTER && ( (LanComputer *) comp )->systems.valid ( system );

}

std::string Sniffers::Stamp ( Date const *date )
{

	char text [32];
	UplinkSnprintf ( text, sizeof ( text ), "%04d%02d%02d%02d%02d%02d", date->GetYear (), date->GetMonth (), date->GetDay (),
					 date->GetHour (), date->GetMinute (), date->GetSecond () );
	return text;

}

std::string Sniffers::Source ( char const *contents )
{

	std::string const text = contents;
	return text.substr ( 0, text.rfind ( ';' ) );

}

std::string Sniffers::Captured ( char const *contents )
{

	std::string const text = contents;
	return text.substr ( text.rfind ( ';' ) + 1 );

}

std::string Sniffers::Describe ( Data const *data )
{

	if ( !data || data->TYPE != DATATYPE_DATA || !data->contents || strncmp ( data->title, "capture_", 8 ) != 0 ) return "";
	std::string const source = Source ( data->contents );
	Computer const *comp = GetComputer ( source.substr ( 0, source.find ( ';' ) ) );
	return ( comp ? std::string ( "CAPTURED TRAFFIC OF " ) + comp->companyname + "\n\n" : "" ) + "There is no text in this file.\nOnly a program can put these packets together.";

}

int Sniffers::Index ( char const *ip, int system ) const
{

	for ( size_t i = 0; i < posts.size (); ++i )
		if ( posts [i].ip == ip && posts [i].system == system ) return (int) i;
	return -1;

}

Sniffers::Post const *Sniffers::Find ( char const *ip, int system ) const
{

	return Get ( Index ( ip, system ) );

}

Sniffers::Post const *Sniffers::Get ( size_t index ) const
{

	return index < posts.size () ? &posts [index] : NULL;

}

size_t Sniffers::Count () const
{

	return posts.size ();

}

void Sniffers::Erase ( int index )
{

	{
		CrissCross::System::MutexHolder lock ( &m );
		posts.erase ( posts.begin () + index );
	}
	game->GetWorld ()->plotgenerator.Dirty ();

}

char const *Sniffers::Install ( Computer *comp, int system, float version )
{

	UplinkAssert ( comp );
	if ( !Possible ( comp, system ) ) return "No traffic here";

	// One for each computer

	for ( size_t i = 0; i < posts.size (); ++i )
		if ( posts [i].ip == comp->ip ) return "Already installed";
	if ( posts.size () >= SNIFFER_MAXPOSTS ) return "Five are enough";

	Post post;
	post.ip = comp->ip;
	post.system = system;
	post.version = version;
	post.days = 0;
	post.suspicion = 0.0f;
	post.since.SetDate ( &(game->GetWorld ()->date) );
	post.nextday.SetDate ( &(game->GetWorld ()->date) );
	post.nextday.AdvanceDay ( 1 );

	Connection *connection = game->GetWorld ()->GetPlayer ()->GetConnection ();
	AccessLog *log = new AccessLog ();
	log->SetProperties ( &(game->GetWorld ()->date), connection->GetGhost (), "PLAYER" );
	log->SetData1 ( LOGTEXT );
	char route [16];										// As on the logs of the connection, so that it can be followed
	UplinkSnprintf ( route, sizeof ( route ), "%d", connection->bounceid );
	log->SetData2 ( route );
	comp->logbank.AddLog ( log );

	{
		CrissCross::System::MutexHolder lock ( &m );
		posts.push_back ( post );
	}
	game->GetWorld ()->plotgenerator.Dirty ();
	return NULL;

}

bool Sniffers::FindLogin ( Computer *comp, std::string &ip, std::string &name, std::string &code )
{

	Player *player = game->GetWorld ()->GetPlayer ();
	std::vector <Computer *> others;
	std::vector <LogInRecord *> logins;

	DArray <VLocation *> *places = game->GetWorld ()->locations.ConvertToDArray ();
	for ( size_t i = 0; i < places->size (); ++i ) {

		Computer *other = places->valid (i) ? places->get (i)->GetComputer () : NULL;
		if ( !other || other == comp || !other->isrunning || strcmp ( other->companyname, comp->companyname ) != 0 ) continue;
		if ( !Backdoors::Possible ( other ) || player->HasAccount ( other->ip ) != -1 ) continue;
		if ( other->TYPE == COMPUTER_TYPE_PUBLICBANKSERVER ) continue;					// Those are the accounts of its customers

		// Somebody who works there, never the administrator

		LogInRecord *login = NULL;
		for ( int j = other->recordbank.FindNextRecord ( OID_LOGINRECORD ); j != -1; j = other->recordbank.FindNextRecord ( OID_LOGINRECORD, j ) ) {
			LogInRecord *record = (LogInRecord *) other->recordbank.GetRecord ( j );
			if ( !login && record->getSecurity () != 1 && strcmp ( record->getName (), RECORDBANK_ADMIN ) != 0 ) login = record;
		}
		if ( !login ) continue;
		others.push_back ( other );
		logins.push_back ( login );

	}
	delete places;

	if ( others.empty () ) return false;
	int const index = NumberGenerator::RandomNumber ( (int) others.size () );
	ip = others [index]->ip;
	name = logins [index]->getName ();
	code = logins [index]->getPassword ();
	return true;

}

std::string Sniffers::GiveLogin ( Computer *comp )
{

	std::string ip, name, code;
	if ( !FindLogin ( comp, ip, name, code ) ) return "";
	game->GetWorld ()->GetPlayer ()->GiveOrRemoveCode ( ip.c_str (), name.c_str (), code.c_str () );
	return ip + "  " + name + " / " + code;

}

char const *Sniffers::Collect ( char const *ip, int system, std::string &login )
{

	login = "";
	int const index = Index ( ip, system );
	if ( index == -1 ) return "Nothing installed";
	int const days = posts [index].days;
	if ( days < 1 ) return "Nothing captured yet";

	char title [SIZE_DATA_TITLE];
	UplinkSnprintf ( title, sizeof ( title ), "capture_%06d", NumberGenerator::RandomNumber ( 1000000 ) );

	// The text tells the client whose traffic it is, and when it was fetched

	char contents [96];
	UplinkSnprintf ( contents, sizeof ( contents ), "%s;%d;%s", ip, system, Stamp ( &(game->GetWorld ()->date) ).c_str () );

	Data *data = new Data ();
	data->SetTitle ( title );
	data->SetDetails ( DATATYPE_DATA, days, 0, 0, 0, 1.0f, SOFTWARETYPE_NONE, contents );
	if ( !game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank.insert ( data ) ) {
		data->Deleteme ( true );
		return "Not enough free memory";
	}

	{
		CrissCross::System::MutexHolder lock ( &m );
		posts [index].days = 0;
	}
	game->GetWorld ()->plotgenerator.Dirty ();

	Computer *comp = GetComputer ( ip );
	if ( comp && days >= 3 && NumberGenerator::RandomNumber ( 3 ) == 0 ) login = GiveLogin ( comp );
	return NULL;

}

void Sniffers::Remove ( char const *ip, int system )
{

	int const index = Index ( ip, system );
	if ( index != -1 ) Erase ( index );

}

void Sniffers::Forget ( char const *ip )
{

	for ( size_t i = posts.size (); i-- > 0; ) if ( posts [i].ip == ip ) Erase ( (int) i );

}

void Sniffers::Noticed ( char const *ip )
{

	for ( size_t i = 0; i < posts.size (); ++i ) {
		if ( posts [i].ip != ip ) continue;
		{
			CrissCross::System::MutexHolder lock ( &m );
			posts [i].suspicion += SNIFFER_NOTICED;
		}
		game->GetWorld ()->plotgenerator.Dirty ();
	}

}

void Sniffers::MarkLog ( char const *ip )
{

	Computer *comp = GetComputer ( ip );
	if ( !comp ) return;

	// Who left it?  Without a log nobody knows

	for ( size_t i = 0; i < comp->logbank.logs.size (); ++i ) {
		AccessLog *log = comp->logbank.logs.valid (i) ? comp->logbank.logs.get (i) : NULL;
		if ( log && log->data1 && strcmp ( log->data1, LOGTEXT ) == 0 && log->SUSPICIOUS == LOG_NOTSUSPICIOUS )
			log->SetSuspicious ( LOG_SUSPICIOUS );
	}

}

void Sniffers::Update ()
{

	Player *player = game->GetWorld ()->GetPlayer ();

	for ( size_t i = 0; i < posts.size (); ++i ) {

		// Not while the player is inside

		if ( player->IsConnected () && posts [i].ip == player->GetConnection ()->GetTarget () ) continue;

		Computer *comp = GetComputer ( posts [i].ip );
		if ( !comp || !Possible ( comp, posts [i].system ) ) {
			Erase ( (int) i-- );
			continue;
		}

		float const daily = std::max ( (float) SNIFFER_LEAST, SNIFFER_BASE + SNIFFER_PERLEVEL * Detector ( comp ) - SNIFFER_PERVERSION * ( posts [i].version - 1 ) );

		while ( posts [i].suspicion < 100.0f && game->GetWorld ()->date.After ( &posts [i].nextday ) ) {
			float const chance = SNIFFER_LOW + ( SNIFFER_HIGH - SNIFFER_LOW ) * NumberGenerator::RandomNumber ( 1001 ) / 1000.0f;
			{
				CrissCross::System::MutexHolder lock ( &m );
				posts [i].nextday.AdvanceDay ( 1 );
				posts [i].suspicion += daily * chance;
				++posts [i].days;
			}
			game->GetWorld ()->plotgenerator.Dirty ();
		}

		if ( posts [i].suspicion >= 100.0f ) {
			std::string const ip = posts [i].ip;
			int const system = posts [i].system;
			MarkLog ( ip.c_str () );
			Erase ( (int) i-- );
			Jobs::SnifferFound ( ip, system );
		}

	}

}


// One text for all: address;system;version;days;suspicion;date|

void Sniffers::Load ( DataFormat *data )
{

	posts.clear ();
	char const *text = data->getData ( "sniffers" );
	std::string rest = text ? text : "";

	while ( !rest.empty () ) {

		size_t const end = rest.find ( '|' );
		std::string part = rest.substr ( 0, end );
		rest = end == std::string::npos ? "" : rest.substr ( end + 1 );

		std::vector <std::string> fields;
		for ( size_t split = part.find ( ';' ); fields.size () < 5 && split != std::string::npos; split = part.find ( ';' ) ) {
			fields.push_back ( part.substr ( 0, split ) );
			part = part.substr ( split + 1 );
		}
		if ( fields.size () < 5 ) continue;

		Post post;
		post.ip = fields [0];
		post.system = atoi ( fields [1].c_str () );
		post.version = (float) atoi ( fields [2].c_str () );
		post.days = atoi ( fields [3].c_str () );
		post.suspicion = atoi ( fields [4].c_str () ) / 100.0f;		// No point or comma, whatever the language is
		size_t const since = part.find ( ';' );
		post.nextday.SetDate ( part.substr ( 0, since ).c_str () );
		if ( since == std::string::npos )	post.since.SetDate ( &(game->GetWorld ()->date) );
		else								post.since.SetDate ( part.substr ( since + 1 ).c_str () );
		posts.push_back ( post );

	}

}

void Sniffers::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );
	std::string text;
	for ( size_t i = 0; i < posts.size (); ++i ) {
		char numbers [96];
		UplinkSnprintf ( numbers, sizeof ( numbers ), ";%d;%d;%d;%d;", posts [i].system, (int) posts [i].version, posts [i].days,
						 (int) ( posts [i].suspicion * 100 + 0.5f ) );
		text += posts [i].ip + numbers + posts [i].nextday.GetSaveString () + ";" + posts [i].since.GetSaveString () + "|";
	}
	data->insert ( "sniffers", text.c_str (), DataFormat::TYPE_STRING );

}
