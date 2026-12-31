#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

#include "gucci.h"
#include "soundgarden.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/diary.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/connection.h"
#include "world/message.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/recordbank.h"
#include "world/computer/securitysystem.h"
#include "world/generator/computergenerator.h"
#include "world/generator/doubles.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/relations.h"
#include "world/generator/surprises.h"
#include "world/generator/traps.h"
#include "world/generator/worldgenerator.h"

#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/worldmap/worldmap_interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/remoteinterfacescreen.h"

#include "mmgr.h"


static Player *Me ()
{

	return game->GetWorld ()->GetPlayer ();

}

static Computer *At ( std::string const &ip )
{

	VLocation *vl = ip.empty () ? NULL : game->GetWorld ()->GetVLocation ( ip.c_str () );
	return vl ? vl->GetComputer () : NULL;

}

static std::string Replaced ( std::string text, std::string const &from, std::string const &to )	// An address, not a part of a longer one
{

	for ( size_t at = text.find ( from ); at != std::string::npos; at = text.find ( from, at ) ) {
		size_t const end = at + from.size ();
		bool const alone = ( at == 0 || !strchr ( "0123456789.", text [at - 1] ) ) && ( end >= text.size () || !strchr ( "0123456789", text [end] ) );
		if ( alone ) text.replace ( at, from.size (), to );
		at += alone ? to.size () : 1;
	}
	return text;

}

// ============================================================================


void Doubles::Dirty ()
{

	game->GetWorld ()->plotgenerator.Dirty ();

}

Doubles::Double const *Doubles::Find ( char const *ip ) const
{

	for ( size_t i = 0; i < doubles.size (); ++i ) if ( doubles [i].ip == ip ) return &doubles [i];
	return NULL;

}

bool Doubles::Is ( char const *ip ) const
{

	return Find ( ip ) != NULL;

}

std::string Doubles::RealOne ( char const *ip ) const
{

	Double const *found = Find ( ip );
	return found ? found->real : "";

}

bool Doubles::Since ( char const *ip, Date &since ) const
{

	Double const *found = Find ( ip );
	if ( found ) since.SetDate ( const_cast <Date *> ( &found->since ) );
	return found != NULL;

}

// The same kind of computer with the same security, but nobody is behind it

Computer *Doubles::Make ( Computer const *real, std::string const &name, std::string const &owner, std::string const &shown, bool withfiles, bool job )
{

	UplinkAssert ( real );
	if ( name.size () >= SIZE_COMPUTER_NAME || game->GetWorld ()->GetComputer ( name.c_str () ) ) return NULL;

	VLocation *vl = WorldGenerator::GenerateLocation ();
	vl->SetListed ( false );

	Computer *comp = new Computer ();
	comp->SetTYPE ( real->TYPE );
	comp->SetName ( name.c_str () );
	comp->SetCompanyName ( owner.c_str () );
	comp->SetIP ( vl->ip );
	comp->SetMAC ( NameGenerator::GenerateMACAddress () );
	comp->SetTraceSpeed ( real->tracespeed > 0 ? real->tracespeed : TRACESPEED_INTERNALSERVICESMACHINE );
	comp->SetTraceAction ( COMPUTER_TRACEACTION_DISCONNECT );
	comp->SetIsTargetable ( false );
	comp->SetIsExternallyOpen ( real->isexternallyopen );

	static int const TYPES [] = { SECURITY_TYPE_PROXY, SECURITY_TYPE_FIREWALL, SECURITY_TYPE_ENCRYPTION, SECURITY_TYPE_MONITOR };
	for ( size_t i = 0; i < sizeof ( TYPES ) / sizeof ( TYPES [0] ); ++i ) {
		SecuritySystem const *system = const_cast <Computer *> ( real )->security.GetSystemType ( TYPES [i] );
		if ( system ) comp->security.AddSystem ( TYPES [i], system->level );
	}

	if ( real->TYPE == COMPUTER_TYPE_CENTRALMAINFRAME )	generateCentralMainframeScreens ( comp );
	else												generateInternalServicesMachineScreens ( comp );
	for ( size_t i = 0; i < comp->screens.size (); ++i ) if ( comp->screens.valid (i) ) comp->screens.get (i)->SetMainTitle ( shown.c_str () );
	game->GetWorld ()->CreateComputer ( comp );

	LogInRecord *record = new LogInRecord ();
	record->setName ( "admin" );
	record->setPassword ( NameGenerator::GeneratePassword () );
	record->setSecurity ( 1 );
	comp->recordbank.AddRecord ( record );

	comp->databank.setGenerate ( false );
	comp->logbank.setGenerate ( false );
	comp->databank.setSize ( 40 );
	for ( int i = 0; withfiles && i < DOUBLE_FILES; ++i ) {
		Data *file = new Data ();
		file->SetTitle ( NameGenerator::GenerateDataName ( shown.c_str (), DATATYPE_DATA ) );
		file->SetDetails ( DATATYPE_DATA, 1 + NumberGenerator::RandomNumber ( 6 ), 0, 0 );
		if ( !comp->databank.insert ( file ) ) file->Deleteme ( true );
	}

	Double made;
	made.ip = comp->ip;
	if ( job ) made.real = real->ip;
	made.since.SetDate ( &(game->GetWorld ()->date) );
	made.job = job;
	made.gone = false;
	{
		CrissCross::System::MutexHolder lock ( &m );
		doubles.push_back ( made );
	}
	Dirty ();
	return comp;

}

void Doubles::Remove ( std::string const &ip )
{

	for ( size_t i = 0; i < doubles.size (); ++i ) if ( doubles [i].ip == ip ) {
		CrissCross::System::MutexHolder lock ( &m );
		doubles [i].gone = true;
	}
	Dirty ();

}

// Maps and lists of links keep addresses for a moment longer than the player

bool Doubles::InUse ()
{

	if ( Me ()->IsConnected () ) return true;
	LocalInterface *panel = game->GetInterface ()->GetLocalInterface ();
	return panel->InScreen () == SCREEN_CONNECTION || WorldMapInterface::IsVisibleWorldMapInterface () == WORLDMAP_LARGE;

}

// ============================================================================
// Jobs with the wrong address


Mission *Doubles::JobOf ( std::string const &real )
{

	for ( size_t i = 0; i < Me ()->missions.size (); ++i ) {
		Mission *mission = Me ()->missions.get (i);
		if ( mission->surprise == SURPRISE_DOUBLE && real == mission->completionA ) return mission;
	}
	return NULL;

}

void Doubles::Readdress ( Mission *mission, std::string const &from, std::string const &to )
{

	if ( mission->GetFullDetails () ) mission->SetFullDetails ( Replaced ( mission->GetFullDetails (), from, to ).c_str () );

	std::vector <std::string> links;
	for ( size_t i = 0; i < mission->links.size (); ++i ) links.push_back ( mission->links.get (i) == from ? to : std::string ( mission->links.get (i) ) );
	DeleteLListData ( &(mission->links), "links", mission );
	for ( size_t i = 0; i < links.size (); ++i ) mission->GiveLink ( links [i].c_str () );
	mission->Dirty ();

}

void Doubles::Accepted ( Mission *mission )
{

	if ( mission->surprise != SURPRISE_UNDECIDED || !Surprises::Possible ( mission ) ) return;
	bool const forced = Surprises::forced == SURPRISE_DOUBLE;
	if ( !forced && ( Surprises::forced != SURPRISE_UNDECIDED || Me ()->rating.uplinkrating < DOUBLE_RATING || NumberGenerator::RandomNumber ( DOUBLE_ONE_IN ) != 0 ) ) return;
	if ( forced ) Surprises::forced = SURPRISE_UNDECIDED;

	Computer const *real = At ( mission->completionA );
	std::string const text = mission->GetFullDetails () ? mission->GetFullDetails () : "";
	if ( text.find ( real->ip ) == std::string::npos ) return;

	Computer const *comp = Make ( real, std::string ( real->companyname ) + ( real->TYPE == COMPUTER_TYPE_CENTRALMAINFRAME ? " Central Main Frame" : " Internal Service Machine" ),
								  real->companyname, real->companyname, true, true );
	if ( !comp ) return;
	Readdress ( mission, real->ip, comp->ip );
	mission->surprise = SURPRISE_DOUBLE;
	mission->Dirty ();

}

// Paid with the job, whoever has found the right server and how

void Doubles::MissionCompleted ( Mission *mission )
{

	if ( mission->surprise != SURPRISE_DOUBLE ) return;
	mission->surprise = SURPRISE_NONE;
	int const extra = mission->payment / 100 * DOUBLE_EXTRA;
	if ( extra <= 0 ) return;
	Me ()->ChangeBalance ( extra, "Anonymous benefactor" );

	std::ostringstream body;
	body << "The address we gave you was wrong. Somebody has put up a server there that only looks like the target, to catch people like you. "
			"You have found the right one all the same." << std::endl
		 << std::endl
		 << "We have paid you another " << extra << " credits for that.";
	Message *message = new Message ();
	message->SetTo ( "PLAYER" );
	message->SetFrom ( mission->contact );
	message->SetSubject ( "The address was wrong" );
	message->SetBody ( body.str ().c_str () );
	message->Send ();

}

// ============================================================================
// Their trace


void Doubles::PlayerConnects ( char const *ip )
{

	if ( Is ( ip ) ) Me ()->GetConnection ()->BeginTrace ();

}

bool Doubles::Silent ( Connection const *connection )
{

	return connection->TraceInProgress () && connection->traceprogress * 2 < (int) connection->GetSize () - 1 &&
		   game->GetWorld ()->plotgenerator.doubles.Is ( const_cast <Connection *> ( connection )->GetTarget () );

}

bool Doubles::Caught ( Computer *comp )
{

	Double const *found = Find ( comp->ip );
	if ( !found ) return false;
	bool const job = found->job, before = found->gone;
	std::string const real = found->real;
	Diary::Write ( "caught", comp->name );

	Connection *connection = Me ()->GetConnection ();
	if ( connection->Connected () && strcmp ( connection->GetTarget (), comp->ip ) == 0 ) {
		connection->Disconnect ();
		connection->Reset ();
		game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();
		game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 2 );
	}
	if ( !job ) {
		game->GetWorld ()->plotgenerator.traps.Caught ( comp );
		return true;
	}

	if ( before ) return true;										// It is only still there because a map shows it
	Company *company = game->GetWorld ()->GetCompany ( comp->companyname );
	if ( Relations::Ordinary ( company ) ) Relations::Change ( company, DOUBLE_OPINION );
	Message *warning = new Message ();
	warning->SetTo ( "PLAYER" );
	warning->SetFrom ( comp->companyname );
	warning->SetSubject ( "This was not our server" );
	warning->SetBody ( "You have just tried to break into one of our computers. It was not one of our computers. It was put there for visitors like you.\n\n"
					   "We have cut your line and we know your address. We leave it at that, because there was nothing on it to steal. Next time it may be the real one, and then we call the police." );
	warning->Send ();

	Mission *mission = JobOf ( real );
	Computer const *right = At ( real );
	if ( mission && right ) {
		Readdress ( mission, comp->ip, real );
		std::ostringstream body;
		body << "We are sorry. The address we gave you belongs to a server that only looks like the target. This is the right one:" << std::endl
			 << std::endl
			 << "   LOCATION: " << right->name << std::endl
			 << "   IP      : " << right->ip << std::endl
			 << std::endl
			 << "We pay you " << DOUBLE_EXTRA << " percent more for the trouble when the job is done." << std::endl
			 << std::endl
			 << "A program like Traceroute shows you such a server before you connect to it.";
		Message *message = new Message ();
		message->SetTo ( "PLAYER" );
		message->SetFrom ( mission->contact );
		message->SetSubject ( "The right address" );
		message->SetBody ( body.str ().c_str () );
		message->GiveLink ( right->ip );
		message->Send ();
	}
	Remove ( comp->ip );
	return true;

}

void Doubles::Update ()
{

	for ( size_t i = 0; i < doubles.size (); ++i ) {

		if ( !doubles [i].gone && ( !doubles [i].job || JobOf ( doubles [i].real ) ) ) continue;
		if ( InUse () ) return;

		Computer *comp = At ( doubles [i].ip );
		{
			CrissCross::System::MutexHolder lock ( &m );
			doubles.erase ( doubles.begin () + i );
		}
		if ( comp ) game->GetWorld ()->RemoveComputer ( comp );

		// The gateway shows the links of the player when they are not connected

		RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();
		if ( remote->IsVisible () && remote->GetInterfaceScreen ()->ScreenID () == SCREEN_LINKSSCREEN ) remote->RunScreen ( 0 );
		Dirty ();
		return;												// The next one next time

	}

}

// ============================================================================
// Lines: ip;real;since;job;gone


void Doubles::Load ( DataFormat *data )
{

	char const *text = data->getData ( "doubles" );
	std::istringstream lines ( text ? text : "" );
	std::string line;
	while ( std::getline ( lines, line ) ) {

		std::istringstream fields ( line );
		Double read;
		std::string since, job, gone;
		std::getline ( fields, read.ip, ';' );
		std::getline ( fields, read.real, ';' );
		std::getline ( fields, since, ';' );
		std::getline ( fields, job, ';' );
		std::getline ( fields, gone, ';' );
		if ( read.ip.empty () || since.empty () ) continue;
		read.since.SetDate ( since.c_str () );
		read.job = job == "1";
		read.gone = gone == "1";
		doubles.push_back ( read );

	}

}

void Doubles::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );
	std::string text;
	for ( size_t i = 0; i < doubles.size (); ++i )
		text += doubles [i].ip + ";" + doubles [i].real + ";" + const_cast <Date &> ( doubles [i].since ).GetSaveString () + ";" + ( doubles [i].job ? "1" : "0" ) + ";" + ( doubles [i].gone ? "1" : "0" ) + "\n";
	data->insert ( "doubles", text.c_str (), DataFormat::TYPE_STRING );

}
