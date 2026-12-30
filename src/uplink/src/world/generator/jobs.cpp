
#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <set>
#include <sstream>

#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/data/data.h"

#include "lib/synchronizer/dataformat.h"

#include "world/world.h"
#include "world/message.h"
#include "world/player.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/company/news.h"
#include "world/company/sale.h"
#include "world/computer/computer.h"
#include "world/computer/computerhardware.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/computer/gatewaydef.h"
#include "world/computer/lancomputer.h"
#include "world/computer/lanmonitor.h"
#include "world/computer/recordbank.h"
#include "world/vlocation.h"
#include "world/generator/freight.h"
#include "world/generator/jobs.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/sniffers.h"
#include "world/generator/worldgenerator.h"
#include "world/scheduler/installhardwareevent.h"

#include "interface/localinterface/lan_interface.h"

#include "mmgr.h"

int Jobs::forcedkind = -1;
int Jobs::forcedoffer = -1;

// Kinds of shipping jobs

#define SHIPPING_REDIRECT		0
#define SHIPPING_PAPERS			1
#define SHIPPING_HOLD			2
#define NUM_SHIPPINGS			3

static char const *const STATUS_HOLD = "Customs inspection";


// ============================================================================
// Common parts

static CompanyUplink *Uplink ()
{

	CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	UplinkAssert ( cu );
	return cu;

}

static bool Matches ( Mission const *mission, int TYPE, char const *completionA, char const *completionB )
{

	return mission && mission->TYPE == TYPE &&
		   ( !completionA || strcmp ( mission->completionA, completionA ) == 0 ) &&
		   ( !completionB || strcmp ( mission->completionB, completionB ) == 0 );

}

static bool Offered ( int TYPE, char const *completionA, char const *completionB )
{

	LList <Mission *> &offered = Uplink ()->missions;
	for ( size_t i = 0; i < offered.size (); ++i )
		if ( offered.valid (i) && Matches ( offered.get (i), TYPE, completionA, completionB ) ) return true;

	return false;

}

bool Jobs::IsOffered ( int TYPE, char const *completionB )
{

	return Offered ( TYPE, NULL, completionB );

}

bool Jobs::InUse ( int TYPE, char const *completionA, char const *completionB )
{

	if ( Offered ( TYPE, completionA, completionB ) ) return true;

	LList <Mission *> &accepted = game->GetWorld ()->GetPlayer ()->missions;
	for ( size_t i = 0; i < accepted.size (); ++i )
		if ( accepted.valid (i) && Matches ( accepted.get (i), TYPE, completionA, completionB ) ) return true;

	return false;

}

void Jobs::Later ( int days, std::string const &headline, std::string const &details )
{

	Story story;
	story.date.SetDate ( &(game->GetWorld ()->date) );
	story.date.AdvanceDay ( days );
	story.headline = headline;
	story.details = details;
	{
		CrissCross::System::MutexHolder lock ( &m );
		stories.push_back ( story );
	}
	game->GetWorld ()->plotgenerator.Dirty ();

}

void Jobs::Update ()
{

	// Nobody can listen to a network that is not there any more

	Player *player = game->GetWorld ()->GetPlayer ();
	for ( size_t i = 0; i < player->missions.size (); ++i ) {
		Mission *mission = player->missions.get (i);
		if ( !mission || mission->TYPE != MISSION_HARVEST ) continue;
		VLocation *vl = game->GetWorld ()->GetVLocation ( mission->completionA );
		if ( ( vl && vl->GetComputer () && vl->GetComputer ()->isrunning ) || HasEnough ( mission ) ) continue;
		MissionGenerator::MissionFailed ( mission, player, "The computer with this traffic is gone." );
		player->RemoveMission ( (int) i-- );
	}

	for ( size_t i = 0; i < stories.size (); ) {

		if ( !game->GetWorld ()->date.After ( &stories [i].date ) ) { ++i; continue; }

		News *news = new News ();
		news->SetHeadline ( stories [i].headline.c_str () );
		news->SetDetails ( stories [i].details.c_str () );
		Uplink ()->CreateNews ( news );
		{
			CrissCross::System::MutexHolder lock ( &m );
			stories.erase ( stories.begin () + i );
		}
		game->GetWorld ()->plotgenerator.Dirty ();

	}

}

// One text for all: date~headline~details|

void Jobs::Load ( DataFormat *data )
{

	stories.clear ();
	char const *text = data->getData ( "jobstories" );
	std::string rest = text ? text : "";

	while ( !rest.empty () ) {

		size_t end = rest.find ( '|' );
		std::string part = rest.substr ( 0, end );
		rest = end == std::string::npos ? "" : rest.substr ( end + 1 );

		size_t headline = part.find ( '~' );
		size_t details = headline == std::string::npos ? headline : part.find ( '~', headline + 1 );
		if ( details == std::string::npos ) continue;

		Story story;
		story.date.SetDate ( part.substr ( 0, headline ).c_str () );
		story.headline = part.substr ( headline + 1, details - headline - 1 );
		story.details = part.substr ( details + 1 );
		stories.push_back ( story );

	}

}

void Jobs::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );

	std::string text;
	for ( size_t i = 0; i < stories.size (); ++i )
		text += std::string ( stories [i].date.GetSaveString () ) + "~" + stories [i].headline + "~" + stories [i].details + "|";

	data->insert ( "jobstories", text.c_str (), DataFormat::TYPE_STRING );

}

bool Jobs::IsComplete ( Mission *mission, Person *person, Message *message )
{

	UplinkAssert ( mission );

	switch ( mission->TYPE ) {

		case MISSION_SHIPPING :		return IsComplete_Shipping ( mission, person, message );
		case MISSION_HARVEST :		return IsComplete_Harvest ( mission, person, message );

		default :					UplinkAbort ( "Unknown kind of job" );

	}

	return false;

}


// ============================================================================
// Shipping
//
// completionA: address, B: number of the consignment, C and D: field and its new
// value, E: the number of units that is left for a piece of hardware, and its name.
// Who redirects a consignment changes the city as well, it stands behind the field

Mission *Jobs::Shipping ( Company *employer, int mindifficulty )
{

	UplinkAssert ( employer );

	Computer *target = game->GetWorld ()->GetComputer ( COMPUTERNAME_FREIGHTDATABASE );
	if ( !target ) return NULL;

	// One that waits, and that nobody else wants

	std::vector <FreightRecord *> waiting;
	RecordBank &bank = target->recordbank;
	for ( int i = bank.FindNextRecord ( OID_FREIGHTRECORD ); i != -1; i = bank.FindNextRecord ( OID_FREIGHTRECORD, i ) ) {
		FreightRecord *record = (FreightRecord *) bank.GetRecord ( i );
		if ( !Freight::Departed ( record->getName () ) && !InUse ( MISSION_SHIPPING, NULL, record->getName () ) &&
			 strcmp ( record->getFieldValue ( "Status" ), STATUS_HOLD ) != 0 ) waiting.push_back ( record );
	}
	if ( waiting.empty () ) return NULL;
	FreightRecord *record = waiting [NumberGenerator::RandomNumber ( (int) waiting.size () )];

	std::string field, value;
	char const *description = NULL, *reason = NULL;
	std::ostringstream task;

	switch ( forcedkind >= 0 ? forcedkind : NumberGenerator::RandomNumber ( NUM_SHIPPINGS ) ) {

		case SHIPPING_REDIRECT : {

			Company *receiver = WorldGenerator::GetRandomCompany ();
			char const *city = Freight::RandomCity ();
			if ( strcmp ( receiver->name, record->getFieldValue ( "Receiver" ) ) == 0 ||
				 strcmp ( city, record->getFieldValue ( "Destination" ) ) == 0 ) return NULL;
			field = std::string ( "Receiver;" ) + city;
			value = receiver->name;
			description = "Redirect a consignment";
			reason = "The goods are worth many times as much.";
			task << "This consignment is on its way to the wrong address. Give it another receiver and another destination." << std::endl
				 << std::endl
				 << "NEW ENTRIES :" << std::endl
				 << "   RECEIVER   : " << receiver->name << std::endl
				 << "   DESTINATION: " << city << std::endl;
			break;

		}

		case SHIPPING_PAPERS : {

			char const *goods = Freight::RandomGoods ();
			if ( strcmp ( goods, record->getFieldValue ( "Contents" ) ) == 0 ) return NULL;
			field = "Contents";
			value = goods;
			description = "Change the papers of a consignment";
			reason = "Do not ask what is in the boxes.";
			task << "What is in these boxes is nobody's business. Let the papers say something else." << std::endl
				 << std::endl
				 << "NEW ENTRIES :" << std::endl
				 << "   CONTENTS: " << goods << std::endl;
			break;

		}

		default :

			field = "Status";
			value = STATUS_HOLD;
			description = "Hold a rival's consignment at the border";
			reason = "Every day of delay costs them a customer.";
			task << "A rival of ours waits for these goods. Let them wait a little longer." << std::endl
				 << std::endl
				 << "NEW ENTRIES :" << std::endl
				 << "   STATUS: " << STATUS_HOLD << std::endl;
			break;

	}

	if ( value.size () >= SIZE_MISSION_COMPLETION || field.size () >= SIZE_MISSION_COMPLETION ) return NULL;

	MissionTerms const terms = MissionGenerator::MakeTerms ( employer, mindifficulty, PAYMENT_MISSION_SHIPPING );

	std::ostringstream fulldetails;
	fulldetails << "Thank you for working for " << employer->name << "." << std::endl
				<< std::endl
				<< "Break into the " << target->name << ":" << std::endl
				<< "TARGET COMPUTER DATA :" << std::endl
				<< "   LOCATION   : " << target->name << std::endl
				<< "   IP         : " << target->ip << std::endl
				<< "   CONSIGNMENT: " << record->getName () << std::endl
				<< std::endl
				<< task.str ()
				<< std::endl
				<< "Do it before the departure. Nobody can change the papers after that." << std::endl
				<< std::endl
				<< "Send a notice of completion to" << std::endl
				<< terms.contact << std::endl;

	Mission *mission = new Mission ();
	mission->SetTYPE			( MISSION_SHIPPING );
	mission->SetCompletion		( target->ip, record->getName (), field.c_str (), value.c_str (), NULL );
	mission->SetDescription		( description );
	mission->SetFullDetails		( fulldetails.str ().c_str () );
	mission->SetWhySoMuchMoney	( reason );
	mission->SetHowSecure		( "The records are behind a password and a Token Lock. You will need a Token Cloner." );
	mission->SetWhoIsTheTarget	( "A consignment. It waits for its departure." );
	mission->GiveLink			( target->ip );
	MissionGenerator::Publish ( mission, employer, terms );

	return mission;

}

static Sale *HardwareSale ( char const *title )
{

	LList <Sale *> &sales = Uplink ()->hw_sales;
	for ( size_t i = 0; i < sales.size (); ++i )
		if ( sales.get (i) && strcmp ( sales.get (i)->title, title ) == 0 ) return sales.get (i);

	return NULL;

}

Sale *Jobs::FindHardware ( int payment )
{

	// The same questions as in the shop, and it must be an improvement

	Gateway *gateway = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_PURCHASES );
	GatewayDef *gd = gateway->curgatewaydef;
	UplinkAssert ( gd );

	int slowest = -1, smallest = -1;
	for ( size_t i = 0; i < gateway->hardware.size (); ++i ) {
		Hardware *item = gateway->hardware.get (i);
		int const value = item->GetMeanValue ();
		if ( item->TYPE == GATEWAYUPGRADETYPE_CPU && ( slowest < 0 || value < slowest ) ) slowest = value;
		if ( item->TYPE == GATEWAYUPGRADETYPE_RAM && ( smallest < 0 || value < smallest ) ) smallest = value;
	}

	std::vector <Sale *> fitting;
	LList <Sale *> &sales = Uplink ()->hw_sales;

	for ( size_t i = 0; i < sales.size (); ++i ) {

		Sale *sale = sales.get (i);
		SaleVersion *version = sale ? sale->GetVersion ( 1 ) : NULL;
		if ( !version || version->cost < payment || version->cost > payment * 1.5f ) continue;

		bool fits = false;
		switch ( sale->swhwTYPE ) {
			case GATEWAYUPGRADETYPE_CPU :		fits = version->data > slowest;											break;
			case GATEWAYUPGRADETYPE_RAM :		fits = version->data > smallest;											break;
			case GATEWAYUPGRADETYPE_MEMORY :	fits = (int) gateway->memorysize + version->data <= gd->maxmemory * 8;		break;
			case GATEWAYUPGRADETYPE_MODEM :		fits = version->data > (int) gateway->modemspeed && version->data <= gd->bandwidth;
																														break;
		}
		if ( fits ) fitting.push_back ( sale );

	}

	return fitting.empty () ? NULL : fitting [NumberGenerator::RandomNumber ( (int) fitting.size () )];

}

void Jobs::SendHardware ( Sale *sale )
{

	Date duedate;
	duedate.SetDate ( &(game->GetWorld ()->date) );
	duedate.AdvanceMinute ( TIME_TOINSTALLHARDWARE );

	Date warningdate;
	warningdate.SetDate ( &duedate );
	warningdate.AdvanceMinute ( -TIME_TOINSTALLHARDWARE_WARNING );

	InstallHardwareEvent *event = new InstallHardwareEvent ();
	event->SetRunDate ( &duedate );
	event->SetHWSale ( sale );
	game->GetWorld ()->scheduler.ScheduleWarning ( event, &warningdate );
	game->GetWorld ()->scheduler.ScheduleEvent ( event );

}

void Jobs::Accepted ( Mission *mission )
{

	UplinkAssert ( mission );

	if ( mission->TYPE == MISSION_HARVEST ) {

		// The traffic needs its days

		Date duedate;
		duedate.SetDate ( &(game->GetWorld ()->date) );
		duedate.AdvanceDay ( DAYS_HARVEST );
		mission->SetDueDate ( &duedate );
		return;

	}

	if ( mission->TYPE != MISSION_SHIPPING ) return;

	FreightRecord *record = Freight::Find ( mission->completionB );
	if ( !record ) return;

	// It departs in 3 to 6 days, however the client pays

	Date departure;
	departure.SetDate ( &(game->GetWorld ()->date) );
	departure.AdvanceHour ( 72 + NumberGenerator::RandomNumber ( 73 ) );
	record->setDeparture ( &departure );
	mission->SetDueDate ( &departure );

	std::ostringstream details;
	details << mission->GetFullDetails () << std::endl
			<< "DEPARTURE: " << departure.GetShortString () << std::endl;

	// A box for the player

	bool const offered = forcedoffer >= 0 ? forcedoffer != 0 : NumberGenerator::RandomNumber ( PROB_HARDWAREOFFER ) == 0;
	Sale *sale = offered && mission->paymentmethod == MISSIONPAYMENT_AFTERCOMPLETION ? FindHardware ( mission->payment ) : NULL;

	if ( sale ) {

		char completion [SIZE_MISSION_COMPLETION];
		UplinkSnprintf ( completion, sizeof ( completion ), "%d;%s", record->getUnits () - 1, sale->title );
		UplinkStrncpy ( mission->completionE, completion, sizeof ( mission->completionE ) );
		mission->Dirty ();

		details << std::endl
				<< "ANOTHER WAY TO PAY YOU :" << std::endl
				<< "One of the boxes holds this: " << sale->title << std::endl
				<< "Change the units from " << record->getUnits () << " to " << record->getUnits () - 1
				<< " as well, and the driver loses it near your gateway. You get no credits then." << std::endl
				<< "Leave the units alone, and we pay as agreed." << std::endl;

	}

	details << std::endl << "END";
	mission->SetFullDetails ( details.str ().c_str () );

}

static bool SameText ( char const *a, char const *b )
{

	char *one = LowerCaseString ( a );
	char *two = LowerCaseString ( b );
	std::string first = one, second = two;
	delete [] one;
	delete [] two;

	first.erase ( first.find_last_not_of ( " \r\n" ) + 1 );
	second.erase ( second.find_last_not_of ( " \r\n" ) + 1 );
	return first == second;

}

bool Jobs::IsComplete_Shipping ( Mission *mission, Person *person, Message *message )
{

	FreightRecord *record = Freight::Find ( mission->completionB );
	if ( !record ) {
		MissionGenerator::MissionNotCompleted ( mission, person, message, "There is no such consignment any more." );
		return false;
	}

	std::string const wanted = mission->completionC;
	size_t const city = wanted.find ( ';' );

	if ( !SameText ( record->getFieldValue ( wanted.substr ( 0, city ).c_str () ), mission->completionD ) ||
		 ( city != std::string::npos && !SameText ( record->getFieldValue ( "Destination" ), wanted.substr ( city + 1 ).c_str () ) ) ) {
		MissionGenerator::MissionNotCompleted ( mission, person, message, "The papers of the consignment do not say what we agreed on." );
		return false;
	}

	// Has the player taken the box?

	char const *separator = strchr ( mission->completionE, ';' );
	if ( separator && record->getUnits () == atoi ( mission->completionE ) ) {
		Sale *sale = HardwareSale ( separator + 1 );
		if ( sale ) {
			SendHardware ( sale );
			mission->SetPayment ( 0 );
			Message *mail = new Message ();
			mail->SetTo ( "PLAYER" );
			mail->SetFrom ( mission->contact );
			mail->SetSubject ( "A box is missing" );
			mail->SetBody ( ( std::string ( "One box less, as agreed: " ) + sale->title +
							  "\n\nSomebody will bring it to your gateway within a day and install it.\n" ).c_str () );
			mail->Send ();
		}
	}

	MissionGenerator::MissionCompleted ( mission, person, message );

	// One in three is in the news

	if ( NumberGenerator::RandomNumber ( 3 ) == 0 ) {

		std::string const goods = record->getFieldValue ( "Contents" );
		std::string const sender = record->getFieldValue ( "Sender" );
		std::string const receiver = record->getFieldValue ( "Receiver" );

		if ( wanted == "Status" )
			Later ( 1, "Customs hold goods of " + sender,
					"A consignment for " + receiver + " has been stopped at the border. Customs say that they had an order to inspect it, "
					"but nobody can find out who gave it.\n\nThe goods are expected to be released next week." );
		else if ( wanted == "Contents" )
			Later ( 1, "Boxes full of surprises",
					"According to its papers a consignment of " + sender + " contained this: " + goods +
					"\n\nThe workers who opened one of the boxes saw something else, and were sent home for the day." );
		else
			Later ( 1, "Lost consignment of " + sender,
					"The customers of " + sender + " are waiting in vain. A complete consignment has been delivered to somebody else, "
					"and the papers were in perfect order.\n\n" + receiver + " did not want to comment." );

	}

	return true;

}


// ============================================================================
// Harvest
//
// completionA: address, B: GigaQuads, C: number of the system in a local network
// or -1, D: name of that system

Computer *Jobs::HarvestTarget ( Company *employer )
{

	Sniffers const &sniffers = game->GetWorld ()->plotgenerator.sniffers;

	for ( int i = 0; i < 20; ++i ) {

		// A company of size 45 to 59 has a detector of level 1

		Computer *target = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, employer->name, 60, 45 );
		if ( !target ) return NULL;
		if ( !Sniffers::Possible ( target, -1 ) || sniffers.Find ( target->ip, -1 ) || InUse ( MISSION_HARVEST, target->ip, NULL ) ||
			 PlotGenerator::IsPlotCompany ( target->companyname ) ) continue;
		return target;

	}

	return NULL;

}

int Jobs::HarvestSystem ( LanComputer *comp, int level )
{

	if ( comp->generate ) comp->GenerateLan ();

	// Everything that tools of this version can get to from the router.  A lock opens by force
	// or by the system that controls it, an address is taken from a system that is known

	std::set <int> reached;
	for ( size_t i = 0; i < comp->systems.size (); ++i )
		if ( comp->systems.valid (i) && comp->systems.get (i)->TYPE == LANSYSTEM_ROUTER ) reached.insert ( (int) i );

	for ( bool more = true; more; ) {

		more = false;

		for ( size_t i = 0; i < comp->links.size (); ++i ) {

			LanComputerLink *link = comp->links.valid (i) ? comp->links.get (i) : NULL;
			if ( !link || link->security > level ) continue;
			bool const from = reached.count ( link->from ) != 0, to = reached.count ( link->to ) != 0;
			if ( from == to ) continue;

			int const next = from ? link->to : link->from;
			if ( !comp->systems.valid ( next ) ) continue;
			LanComputerSystem *system = comp->systems.get ( next );
			if ( system->TYPE == LANSYSTEM_MAINSERVER ) continue;

			if ( system->TYPE == LANSYSTEM_LOCK && system->data1 == 1 && system->security > level ) {
				bool controlled = false;
				for ( std::set <int>::iterator j = reached.begin (); j != reached.end (); ++j ) {
					LanComputerSystem *other = comp->systems.get ( *j );
					if ( other->TYPE == LANSYSTEM_AUTHENTICATION && ( other->data1 == next || other->data2 == next || other->data3 == next ) ) controlled = true;
					if ( other->TYPE == LANSYSTEM_ISOLATIONBRIDGE && other->data2 == next ) controlled = true;
				}
				if ( !controlled ) continue;
			}

			if ( system->validSubnets.size () > 0 ) {
				bool address = false;
				for ( size_t j = 0; j < system->validSubnets.size (); ++j ) {
					int const other = system->validSubnets.valid (j) ? system->validSubnets.get (j) : -1;
					if ( reached.count ( other ) && comp->systems.get ( other )->security <= level ) address = true;
				}
				if ( !address ) continue;
			}

			reached.insert ( next );
			more = true;

		}

	}

	std::vector <int> found;
	for ( std::set <int>::iterator i = reached.begin (); i != reached.end (); ++i ) {
		LanComputerSystem *system = comp->systems.get ( *i );
		if ( system->security == level && ( system->TYPE == LANSYSTEM_TERMINAL || system->TYPE == LANSYSTEM_AUTHENTICATION || system->TYPE == LANSYSTEM_HUB ) )
			found.push_back ( *i );
	}
	return found.empty () ? -1 : found [NumberGenerator::RandomNumber ( (int) found.size () )];

}

Computer *Jobs::HarvestNetwork ( Company *employer, int level, int &system )
{

	Sniffers const &sniffers = game->GetWorld ()->plotgenerator.sniffers;

	for ( int i = 0; i < 40; ++i ) {

		// Up to size 64, or 65 to 71

		Computer *target = level < 3 ? WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_LAN, employer->name, 65, -1 ) :
									   WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_LAN, employer->name, 72, 65 );
		if ( !target ) return NULL;
		if ( target->GetOBJECTID () != OID_LANCOMPUTER || InUse ( MISSION_HARVEST, target->ip, NULL ) ||
			 PlotGenerator::IsPlotCompany ( target->companyname ) ) continue;

		bool listening = false;
		for ( size_t j = 0; j < sniffers.Count (); ++j ) listening = listening || sniffers.Get (j)->ip == target->ip;
		if ( listening ) continue;

		system = HarvestSystem ( (LanComputer *) target, level );
		if ( system != -1 && Sniffers::Possible ( target, system ) ) return target;

	}

	return NULL;

}

Mission *Jobs::Harvest ( Company *employer, Computer *target, int system, int mindifficulty )
{

	UplinkAssert ( employer );
	UplinkAssert ( target );
	if ( !Sniffers::Possible ( target, system ) ) return NULL;

	int const amount = NumberGenerator::RandomNumber ( 3 ) == 0 ? 3 : 4;
	int const extra = (int) ( SNIFFER_EXTRAPAY * 100 + 0.5f );
	std::string const name = system < 0 ? "" : LanInterface::SystemName ( (LanComputer *) target, system );
	MissionTerms const terms = MissionGenerator::MakeTerms ( employer, mindifficulty, system < 0 ? PAYMENT_MISSION_HARVEST : PAYMENT_MISSION_HARVEST_LAN );

	std::ostringstream fulldetails;
	fulldetails << "Thank you for working for " << employer->name << "." << std::endl
				<< std::endl
				<< "Leave a Packet Sniffer on this system, and come back for the traffic:" << std::endl
				<< "TARGET COMPUTER DATA :" << std::endl
				<< "   LOCATION: " << target->name << std::endl
				<< "   IP      : " << target->ip << std::endl
				<< ( name.empty () ? "" : "   SYSTEM  : " + name + "\n" )
				<< "   TRAFFIC : " << amount << " GigaQuads" << std::endl
				<< std::endl
				<< "It captures 1 GigaQuad every day. For more than we have ordered you get another " << extra << " percent each, up to "
				<< SNIFFER_MAXEXTRA << " GigaQuads. But every day makes their Intrusion Detector more suspicious, and when it finds the "
				   "sniffer, the traffic is lost." << std::endl
				<< std::endl
				<< ( name.empty () ? "" : "An ARP Poisoner gets you between this system and the rest of the network, for the first visit and for the second.\n\n" )
				<< "Send the captured file to" << std::endl
				<< terms.contact << std::endl
				<< std::endl
				<< "END";

	char ordered [16], place [16], secure [256];
	UplinkSnprintf ( ordered, sizeof ( ordered ), "%d", amount );
	UplinkSnprintf ( place, sizeof ( place ), "%d", system );
	UplinkSnprintf ( secure, sizeof ( secure ), "They have an Intrusion Detector of level %d. You will need a Packet Sniffer, better one that suits it.",
					 Sniffers::Detector ( target ) );

	if ( system >= 0 )
		UplinkSnprintf ( secure, sizeof ( secure ), "The system has security level %d, and there is an Intrusion Detector of level %d. You will need an ARP Poisoner and "
						 "a Packet Sniffer that suit them.%s", ( (LanComputer *) target )->systems.get ( system )->security, Sniffers::Detector ( target ),
						 LanMonitor::HasArpGuard ( (LanComputer *) target ) ? " They have an ARP Guard as well." : "" );

	std::string const who = std::string ( "The " ) + target->name + ". They are a rival of ours.";

	Mission *mission = new Mission ();
	mission->SetTYPE			( MISSION_HARVEST );
	mission->SetCompletion		( target->ip, ordered, place, name.empty () ? NULL : name.c_str (), NULL );
	mission->SetDescription		( system < 0 ? "Collect internal traffic of a rival" : "Collect traffic inside a local network" );
	mission->SetFullDetails		( fulldetails.str ().c_str () );
	mission->SetWhySoMuchMoney	( "It takes some days, and you have to come back." );
	mission->SetHowSecure		( secure );
	mission->SetWhoIsTheTarget	( who.c_str () );
	mission->GiveLink			( target->ip );
	MissionGenerator::Publish ( mission, employer, terms );

	return mission;

}

bool Jobs::Fits ( Mission const *mission, Data const *file )
{

	return file->contents && Sniffers::Source ( file->contents ) == std::string ( mission->completionA ) + ";" + mission->completionC &&
		   Sniffers::Captured ( file->contents ) >= Sniffers::Stamp ( &(mission->createdate) );

}

bool Jobs::IsComplete_Harvest ( Mission *mission, Person *person, Message *message )
{

	Data *file = message->get ();
	if ( !file ) {
		MissionGenerator::MissionNotCompleted ( mission, person, message, "You don't appear to have attached the file." );
		return false;
	}
	if ( !Fits ( mission, file ) ) {
		MissionGenerator::MissionNotCompleted ( mission, person, message, "This is not the traffic that we have ordered." );
		return false;
	}
	if ( file->encrypted > 0 || file->corrupt > 0 ) {
		MissionGenerator::MissionNotCompleted ( mission, person, message, "We are unable to read this file." );
		return false;
	}

	int const more = (int) file->size - atoi ( mission->completionB );
	if ( more < 0 ) {
		char reason [128];
		UplinkSnprintf ( reason, sizeof ( reason ), "We have ordered %s GigaQuads in one file. There are %d missing.", mission->completionB, -more );
		MissionGenerator::MissionNotCompleted ( mission, person, message, reason );
		return false;
	}

	mission->SetPayment ( (int) ( mission->payment * ( 1 + SNIFFER_EXTRAPAY * std::min ( more, SNIFFER_MAXEXTRA ) ) + 0.5f ) );
	MissionGenerator::MissionCompleted ( mission, person, message );
	return true;

}

bool Jobs::HasEnough ( Mission const *mission )
{

	DataBank const &memory = game->GetWorld ()->GetPlayer ()->GetGateway ( GATEWAYSTATUS_SOFTWARE )->databank;
	for ( size_t i = 0; i < memory.GetDataSize (); ++i ) {
		Data *file = memory.GetDataFile (i);
		if ( file && Fits ( mission, file ) && (int) file->size >= atoi ( mission->completionB ) ) return true;
	}
	return false;

}

void Jobs::SnifferFound ( std::string const &ip, int system )
{

	Player *player = game->GetWorld ()->GetPlayer ();

	for ( size_t i = 0; i < player->missions.size (); ++i ) {

		Mission *mission = player->missions.get (i);
		if ( !Matches ( mission, MISSION_HARVEST, ip.c_str (), NULL ) || atoi ( mission->completionC ) != system ) continue;

		// Who has enough of it at home already can still send it

		if ( HasEnough ( mission ) ) continue;

		MissionGenerator::MissionFailed ( mission, player, "They have found your Packet Sniffer and everything it had captured." );
		player->RemoveMission ( (int) i-- );

	}

}
