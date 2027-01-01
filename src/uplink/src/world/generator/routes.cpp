
#include <math.h>
#include <string.h>

#include <algorithm>
#include <vector>

#include "vanbakel.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/connection.h"
#include "world/date.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/computer/computerscreen/disconnectedscreen.h"
#include "world/computer/computerscreen/messagescreen.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/plotgenerator.h"
#include "world/generator/retina.h"
#include "world/generator/routes.h"
#include "world/generator/satellites.h"
#include "world/generator/breakin.h"
#include "world/generator/worldgenerator.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/taskmanager/uplinktask.h"

#include "mmgr.h"

static int const PAGE_REFUSED = 23;							// Of the gateway, behind those that it always has
static int const PAGE_CUT = 24;

static bool slow = false;									// Slower than the target accepts, since then
static Date slowsince;


int Routes::LinkDelay ( char const *from, char const *to )
{

	VLocation *a = game->GetWorld ()->GetVLocation ( from );
	VLocation *b = game->GetWorld ()->GetVLocation ( to );
	UplinkAssert ( a && b );
	float const x = (float) ( a->x - b->x ), y = (float) ( a->y - b->y );
	return (int) ( ROUTE_HOPMS + ROUTE_POINTMS * sqrtf ( x * x + y * y ) + 0.5f );

}

int Routes::Delay ( Connection const *connection )
{

	int delay = 0;
	for ( size_t i = 1; i < connection->vlocations.size (); ++i )
		delay += LinkDelay ( connection->vlocations.get ( i - 1 ), connection->vlocations.get (i) );
	return delay;

}

int Routes::Masked ()
{

	int hidden = 0;
	LList <TaskWrapper *> *tasks = SvbGetTaskList ();
	for ( size_t i = 0; i < tasks->size (); ++i )
		if ( tasks->valid (i) && strcmp ( tasks->get (i)->name, "Latency_Masker" ) == 0 ) {
			UplinkTask *masker = (UplinkTask *) SvbGetTask ( tasks->get (i)->pid );
			if ( masker ) hidden = std::max ( hidden, (int) masker->version * 100 );
		}
	return hidden;

}

int Routes::Shown ( Connection const *connection )
{

	return std::max ( 0, Delay ( connection ) - Masked () );

}

int Routes::Limit ( Computer const *comp )
{

	return comp ? comp->routelimit : 0;

}

Computer *Routes::Limited ( Mission const *mission )
{

	VLocation *place = mission->completionA ? game->GetWorld ()->GetVLocation ( mission->completionA ) : NULL;
	if ( place && Limit ( place->GetComputer () ) ) return place->GetComputer ();

	for ( size_t i = 0; i < mission->links.size (); ++i ) {
		place = mission->links.valid (i) ? game->GetWorld ()->GetVLocation ( mission->links.get (i) ) : NULL;
		if ( place && Limit ( place->GetComputer () ) ) return place->GetComputer ();
	}
	return NULL;

}

static Computer *Target ( Connection const *connection )
{

	VLocation *place = connection->GetTarget () ? game->GetWorld ()->GetVLocation ( connection->GetTarget () ) : NULL;
	return place ? place->GetComputer () : NULL;

}

bool Routes::Accepts ( Connection const *connection, int &delay, int &limit )
{

	Computer const *comp = Target ( connection );
	delay = Shown ( connection );
	limit = comp && comp->isrunning ? Limit ( comp ) : 0;			// What is down does not refuse anybody
	return limit == 0 || delay <= limit;

}

// The gateways of older games do not have these pages

static Computer *Gateway ()
{

	return game->GetWorld ()->GetVLocation ( IP_LOCALHOST )->GetComputer ();

}

static void ShowPage ( char const *subtitle, std::string const &text, char const *title = "Failed to establish connection" )
{

	Computer *gateway = Gateway ();
	gateway->RemoveComputerScreen ( PAGE_REFUSED );
	MessageScreen *page = new MessageScreen ();
	page->SetMainTitle ( title );
	page->SetSubTitle ( subtitle );
	page->SetTextMessage ( text.c_str () );
	page->SetButtonMessage ( "OK" );
	page->SetNextPage ( 0 );
	gateway->AddComputerScreen ( page, PAGE_REFUSED );

	game->GetInterface ()->GetRemoteInterface ()->RunScreen ( PAGE_REFUSED );

}

static void ShowRefused ( int delay, int limit )
{

	char text [256];
	UplinkSnprintf ( text, sizeof ( text ), "ROUTE TOO SLOW: %d ms. This system accepts %d ms.\n\n"
					 "Every place that your connection goes through takes time, and so does the way between them.\n"
					 "Choose fewer places, or places that are closer to each other.", delay, limit );

	ShowPage ( "Connection Refused - Route Limiter", text );

}

static void ShowCut ()
{

	Computer *gateway = Gateway ();
	if ( !gateway->GetComputerScreen ( PAGE_CUT ) ) {
		DisconnectedScreen *page = new DisconnectedScreen ();
		page->SetMainTitle ( "" );
		page->SetSubTitle ( "" );
		page->SetTextMessage ( "Connection terminated by remote host\n\n\nServer Message: Your route has become too slow." );
		page->SetNextPage ( 0 );
		gateway->AddComputerScreen ( page, PAGE_CUT );
	}

	game->GetInterface ()->GetRemoteInterface ()->RunScreen ( PAGE_CUT );

}

void Routes::ShowLost ( std::string const &reason )
{

	ShowPage ( "Connection closed", reason + "\n\nWhat you have received so far is kept.", "Loss of signal" );

}

void Routes::ShowOwn ()
{

	game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();
	ShowPage ( "This is you", "This address belongs to your own gateway.\n\nIt is what other computers write into their logs when nothing stands between you and them." );

}

bool Routes::Open ()
{

	Connection *connection = game->GetWorld ()->GetPlayer ()->GetConnection ();
	RemoteInterface *remote = game->GetInterface ()->GetRemoteInterface ();
	slow = false;

	// The line was cut because somebody was in the gateway

	Date until;
	if ( connection->GetTarget () && strcmp ( connection->GetTarget (), IP_LOCALHOST ) != 0 && game->GetWorld ()->plotgenerator.breakin.Blocked ( until ) ) {
		remote->RunNewLocation ();
		ShowPage ( "Line cut", std::string ( "You have cut the line of your gateway. It is open again at\n\n" ) + until.GetLongString () + "\n\nYour mail, your files and your programs work as usual." );
		return false;
	}

	std::string const refused = TheSatellites ().Refuses ( connection );
	if ( !refused.empty () ) {
		remote->RunNewLocation ();
		ShowPage ( "Connection Refused", refused );
		return false;
	}

	int delay, limit;
	if ( Accepts ( connection, delay, limit ) ) {
		if ( Target ( connection ) ) Retina::Lock ( Target ( connection ) );
		connection->Connect ();
		remote->RunNewLocation ();
		return true;
	}

	// Before anything is logged.  The route stays, so that it can be changed

	Target ( connection )->SetRouteKnown ();
	remote->RunNewLocation ();
	ShowRefused ( delay, limit );
	return false;

}

bool Routes::OpenTo ( char const *ip )
{

	Player *player = game->GetWorld ()->GetPlayer ();
	player->GetConnection ()->Disconnect ();
	player->LoadConnection ();
	player->GetConnection ()->RemoveVLocation ( ip );

	// Nothing can stand behind a satellite, so the route goes on without it

	for ( int i = player->GetConnection ()->GetSize (); i-- > 1; ) {
		std::string const hop = player->GetConnection ()->vlocations.get ( i );
		if ( TheSatellites ().SlotOf ( hop.c_str () ) != -1 && TheSatellites ().SlotOf ( ip ) == -1 ) player->GetConnection ()->RemoveVLocation ( hop.c_str () );
	}
	player->GetConnection ()->AddVLocation ( ip );
	return Open ();

}

void Routes::Update ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	Connection *connection = player->GetConnection ();
	int delay, limit;

	if ( !player->IsConnected () || Accepts ( connection, delay, limit ) ) {
		slow = false;
		return;
	}

	if ( !slow ) {
		slow = true;
		slowsince.SetDate ( &(game->GetWorld ()->date) );
	}

	Date end;
	end.SetDate ( &slowsince );
	end.AdvanceSecond ( ROUTE_GRACESECONDS );
	if ( game->GetWorld ()->date.Before ( &end ) ) return;

	slow = false;
	connection->Disconnect ();
	game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();
	ShowCut ();

}


// ============================================================================
// Where the limits are


static void Shuffle ( std::vector <Computer *> &computers )
{

	for ( size_t i = computers.size (); i > 1; --i )
		std::swap ( computers [i - 1], computers [NumberGenerator::RandomNumber ( (int) i )] );

}

void Routes::PlaceLimits ()
{

	std::vector <Computer *> banks, mainframes;

	DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i ) {
		if ( !all->valid (i) ) continue;
		Computer *comp = all->get (i);
		Company *owner = game->GetWorld ()->GetCompany ( comp->companyname );
		if ( !owner || !comp->istargetable || PlotGenerator::IsPlotCompany ( comp->companyname ) ) continue;

		// From size 72 on the access control would stop the Latency Masker

		if ( comp->TYPE == COMPUTER_TYPE_PUBLICBANKSERVER ) banks.push_back ( comp );
		else if ( comp->TYPE == COMPUTER_TYPE_CENTRALMAINFRAME && owner->size >= 60 && owner->size <= 71 ) mainframes.push_back ( comp );
	}
	delete all;

	Shuffle ( banks );
	Shuffle ( mainframes );
	for ( size_t i = 0; i < banks.size () && i < 2; ++i ) banks [i]->SetRouteLimit ( ROUTELIMIT_BANK );
	for ( size_t i = 0; i < ( mainframes.size () + 1 ) / 3; ++i ) mainframes [i]->SetRouteLimit ( ROUTELIMIT_MAINFRAME );

}

Computer *Routes::GetRandomComputer ( int TYPE, char const *notcompany, int maxsize, int minsize )
{

	Computer *comp = WorldGenerator::GetRandomComputer ( TYPE, notcompany, maxsize, minsize );
	for ( int i = 0; i < 100 && Limit ( comp ); ++i ) comp = WorldGenerator::GetRandomComputer ( TYPE, notcompany, maxsize, minsize );
	return comp;

}
