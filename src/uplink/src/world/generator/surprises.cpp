#include "stdafx.h"

#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <sstream>
#include <string>

#include "gucci.h"
#include "soundgarden.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/connection.h"
#include "world/message.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/logbank.h"
#include "world/computer/securitysystem.h"
#include "world/generator/computergenerator.h"
#include "world/generator/contracts.h"
#include "world/generator/doubles.h"
#include "world/generator/alerts.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/surprises.h"
#include "interface/taskmanager/smalltools.h"

#include "mmgr.h"


static int const MIN_RATING = 3;
static int const MIN_RATING_MAINFRAME = 7;					// A file does not move there for others
static int const ONE_IN = 6;

int Surprises::forced = SURPRISE_UNDECIDED;


static Computer *GetComputer ( char const *ip )
{

	VLocation *vl = ip && ip [0] ? game->GetWorld ()->GetVLocation ( ip ) : NULL;
	return vl ? vl->GetComputer () : NULL;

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


// ============================================================================


Surprises::Surprises ()
{

	watching = false;
	bounceid = 0;
	loggedin = false;

}

bool Surprises::Possible ( Mission const *mission )
{

	if ( mission->trap || mission->TYPE != MISSION_STEALFILE && mission->TYPE != MISSION_DESTROYFILE && mission->TYPE != MISSION_PLANTFILE &&
		 mission->TYPE != MISSION_REMOVECOMPUTER ) return false;

	int part, parts, bonus;
	char rival [64];
	if ( ContractGenerator::IsPart ( mission, part, parts, bonus, rival, sizeof ( rival ) ) ) return false;

	// Only the ordinary computers of ordinary companies

	Computer *comp = GetComputer ( mission->completionA );
	return comp && ( comp->TYPE == COMPUTER_TYPE_INTERNALSERVICESMACHINE || comp->TYPE == COMPUTER_TYPE_CENTRALMAINFRAME ) &&
		   strcmp ( comp->companyname, "Uplink" ) != 0 && strcmp ( mission->employer, "Uplink" ) != 0 &&
		   !game->GetWorld ()->plotgenerator.IsPlotCompany ( comp->companyname ) &&
		   !game->GetWorld ()->plotgenerator.IsPlotCompany ( mission->employer );

}

// The other one of the two computers with files that every company has

static Computer *OtherComputer ( Computer const *comp )
{

	return game->GetWorld ()->GetComputer ( comp->TYPE == COMPUTER_TYPE_CENTRALMAINFRAME ?
											NameGenerator::GenerateInternalServicesServerName ( comp->companyname ) :
											NameGenerator::GenerateCentralMainframeName ( comp->companyname ) );

}

bool Surprises::CanMove ( Mission const *mission )
{

	if ( mission->TYPE != MISSION_STEALFILE && mission->TYPE != MISSION_DESTROYFILE ) return false;
	if ( strcmp ( mission->completionB, "ALL" ) == 0 ) return false;

	Computer *from = GetComputer ( mission->completionA );
	Computer *to = OtherComputer ( from );
	if ( !to || !to->isrunning || !from->databank.get ( mission->completionB ) ) return false;

	return to->TYPE != COMPUTER_TYPE_CENTRALMAINFRAME ||
		   game->GetWorld ()->GetPlayer ()->rating.uplinkrating >= MIN_RATING_MAINFRAME;

}

static void RemoveFile ( Computer *comp, char const *title )
{

	if ( !comp ) return;

	for ( size_t i = 0; i < comp->databank.GetDataSize (); ++i ) {
		Data *data = comp->databank.GetDataFile (i);
		if ( data && strcmp ( data->title, title ) == 0 ) comp->databank.RemoveDataFile (i);
	}

}

void Surprises::Move ( Mission *mission )
{

	Computer *from = GetComputer ( mission->completionA );
	Computer *to = OtherComputer ( from );

	if ( to->databank.generate ) generateRandomData ( to );

	Data *data = new Data ( from->databank.get ( mission->completionB ) );
	data->position = -1;
	if ( to->databank.FindValidPlacement ( data ) == (size_t) -1 ) to->databank.setSize ( to->databank.GetSize () + data->size + 2 );
	if ( !to->databank.insert ( data ) ) {
		data->Deleteme ( true );
		mission->surprise = SURPRISE_NONE;
		return;
	}

	// The copies as well

	RemoveFile ( from, mission->completionB );
	RemoveFile ( GetComputer ( from->gatewayip ), mission->completionB );
	RemoveFile ( GetComputer ( from->serverip ), mission->completionB );

	UplinkStrncpy ( mission->completionA, to->ip, sizeof ( mission->completionA ) );

	// What the player has got in advance grows as well

	int const before = mission->payment;
	mission->SetPayment ( mission->payment / 5 * 6, mission->maxpayment / 5 * 6 );
	int const extra = mission->paymentmethod == MISSIONPAYMENT_ALLATSTART ? mission->payment - before :
					  mission->paymentmethod == MISSIONPAYMENT_HALFATSTART ? mission->payment / 2 - before / 2 : 0;
	if ( extra > 0 ) game->GetWorld ()->GetPlayer ()->ChangeBalance ( extra, "Anonymous benefactor" );
	mission->GiveLink ( to->ip );
	game->GetWorld ()->GetPlayer ()->GiveLink ( to->ip );

	std::ostringstream body;
	body << "We have just learned that " << from->companyname << " has moved the file " << mission->completionB
		 << " to another computer." << std::endl
		 << std::endl
		 << "TARGET COMPUTER DATA :" << std::endl
		 << "   LOCATION: " << to->name << std::endl
		 << "   IP      : " << to->ip << std::endl
		 << std::endl
		 << "We are sorry for the trouble. The payment for this job is now " << mission->payment << " credits." << std::endl;
	if ( extra > 0 )
		body << "You were paid in advance, so we have sent you another " << extra << " credits at once." << std::endl;
	Write ( mission->contact, "The file has moved", body.str () );

	std::string const details = std::string ( "THE FILE HAS MOVED :\n   LOCATION: " ) + to->name + "\n   IP      : " + to->ip + "\n\n" +
								( mission->GetFullDetails () ? mission->GetFullDetails () : "" );
	mission->SetFullDetails ( details.c_str () );

}

// One level more for what is there, and a proxy for those who have none

bool Surprises::Strengthen ( Mission const *mission )
{

	int const TYPES [] = { SECURITY_TYPE_PROXY, SECURITY_TYPE_FIREWALL, SECURITY_TYPE_MONITOR };
	Computer *comp = GetComputer ( mission->completionA );
	bool stronger = false;

	for ( size_t i = 0; i < sizeof ( TYPES ) / sizeof ( TYPES [0] ); ++i ) {

		SecuritySystem *system = comp->security.GetSystemType ( TYPES [i] );

		if ( system && system->level < 5.0f ) {
			system->SetLevel ( system->level + 1.0f );
			stronger = true;
		}
		else if ( !system && TYPES [i] == SECURITY_TYPE_PROXY ) {
			comp->security.AddSystem ( SECURITY_TYPE_PROXY, 1.0f );
			stronger = true;
		}

	}

	return stronger;

}

void Surprises::Decide ( Mission *mission )
{

	mission->surprise = SURPRISE_NONE;

	if ( forced != SURPRISE_UNDECIDED ) {
		mission->surprise = forced;
		forced = SURPRISE_UNDECIDED;
	}
	else {

		// Those with a fake server are drawn already, and all together stay one in six

		int const rating = game->GetWorld ()->GetPlayer ()->rating.uplinkrating;
		bool const happens = rating >= DOUBLE_RATING ? NumberGenerator::RandomNumber ( DOUBLE_ONE_IN - 1 ) < DOUBLE_ONE_IN / ONE_IN - 1
													 : rating >= MIN_RATING && NumberGenerator::RandomNumber ( ONE_IN ) == 0;
		if ( happens ) mission->surprise = SURPRISE_ADMIN + NumberGenerator::RandomNumber ( 3 );

	}

	Computer *comp = GetComputer ( mission->completionA );

	if ( mission->surprise == SURPRISE_ADMIN && ( comp->tracespeed <= 0 || comp->traceaction <= 0 ) ) mission->surprise = SURPRISE_NONE;
	if ( mission->surprise == SURPRISE_MOVED && !CanMove ( mission ) ) mission->surprise = SURPRISE_NONE;
	if ( mission->surprise == SURPRISE_LIED && !Strengthen ( mission ) ) mission->surprise = SURPRISE_NONE;

	if ( mission->surprise == SURPRISE_MOVED ) {
		Move ( mission );
		mission->surprise = SURPRISE_NONE;
	}

	mission->Dirty ();

}

void Surprises::PlayerConnects ()
{

	watching = false;
	loggedin = false;

	Player *player = game->GetWorld ()->GetPlayer ();
	std::string const target = player->GetConnection ()->GetTarget ();
	game->GetWorld ()->plotgenerator.rival.Visited ( target );
	game->GetWorld ()->plotgenerator.doubles.PlayerConnects ( target.c_str () );

	for ( size_t i = 0; i < player->missions.size (); ++i ) {

		Mission *mission = player->missions.get (i);
		UplinkAssert ( mission );
		if ( target != mission->completionA || !Possible ( mission ) ) continue;

		if ( mission->surprise == SURPRISE_UNDECIDED ) Decide ( mission );
		if ( mission->surprise == SURPRISE_ADMIN ) Watch ();

	}

	// Whoever has been hacked three times looks in more often

	if ( !watching && game->GetWorld ()->plotgenerator.alerts.Visit ( target.c_str () ) ) Watch ();

	// Somebody there has seen strange traffic

	Sniffers const &sniffers = game->GetWorld ()->plotgenerator.sniffers;
	for ( size_t i = 0; !watching && i < sniffers.Count (); ++i ) {
		Sniffers::Post const *post = sniffers.Get (i);
		if ( post->ip == target && post->suspicion >= SNIFFER_WARNING && NumberGenerator::RandomNumber ( 2 ) == 0 ) Watch ();
	}

}

void Surprises::Watch ()
{

	watching = true;
	bounceid = game->GetWorld ()->GetPlayer ()->GetConnection ()->bounceid;
	next.SetDate ( &(game->GetWorld ()->date) );
	next.AdvanceSecond ( 30 + NumberGenerator::RandomNumber ( 61 ) );

}

void Surprises::Hurry ()
{

	next.SetDate ( &(game->GetWorld ()->date) );
	next.AdvanceSecond ( -1 );

}

void Surprises::Update ()
{

	if ( !watching ) return;

	Player *player = game->GetWorld ()->GetPlayer ();
	Connection *connection = player->GetConnection ();

	if ( !player->IsConnected () || (unsigned long) connection->bounceid != bounceid ) {
		watching = false;
		return;
	}

	if ( !game->GetWorld ()->date.After ( &next ) ) return;

	if ( !loggedin && NightShift::Runs () ) {

		next.SetDate ( &(game->GetWorld ()->date) );
		next.AdvanceSecond ( 30 );

	}
	else if ( !loggedin ) {

		// It happens only once for each mission

		std::string const target = connection->GetTarget ();
		for ( size_t i = 0; i < player->missions.size (); ++i ) {
			Mission *mission = player->missions.get (i);
			if ( mission->surprise == SURPRISE_ADMIN && target == mission->completionA ) {
				mission->surprise = SURPRISE_NONE;
				mission->Dirty ();
			}
		}

		loggedin = true;
		next.SetDate ( &(game->GetWorld ()->date) );
		next.AdvanceSecond ( 20 );

		SgPlaySound ( "sounds/login.wav", false );
		create_msgbox ( "Warning", "The administrator has logged in to this system." );

	}
	else {

		watching = false;
		connection->BeginTrace ();

	}

}

void Surprises::MissionCompleted ( Mission *mission )
{

	Doubles::MissionCompleted ( mission );
	if ( mission->surprise != SURPRISE_LIED ) return;

	mission->surprise = SURPRISE_NONE;
	int const extra = mission->payment / 200 * 100;
	if ( extra <= 0 ) return;

	game->GetWorld ()->GetPlayer ()->ChangeBalance ( extra, "Uplink Corporation : Compensation" );

	std::ostringstream body;
	body << "Agent," << std::endl
		 << std::endl
		 << "The security of the computer in your last mission was stronger than " << mission->employer << " had told us. Our "
			"clients have to describe the target honestly, so we have made a complaint." << std::endl
		 << std::endl
		 << "You did the work all the same. We have deposited another " << extra << " credits into your account." << std::endl
		 << std::endl
		 << "Uplink Corporation" << std::endl;
	Write ( "internal@uplinkcorp.net", "Compensation for your last mission", body.str () );

}
