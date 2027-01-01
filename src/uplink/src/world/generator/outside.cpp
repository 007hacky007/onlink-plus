
#include <string.h>

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"

#include "game/game.h"
#include "game/data/data.h"

#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"

#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/gateway.h"
#include "world/computer/logbank.h"
#include "world/generator/outside.h"
#include "world/generator/satellites.h"

#include "mmgr.h"


// There is nobody while the world is made

static Player *Me ()
{

	return (Player *) game->GetWorld ()->people.find ( "PLAYER" );

}

std::vector <std::string> Outside::Hops ()
{

	std::vector <std::string> hops;
	Player *player = Me ();
	if ( !player || player->gateways.size () == 0 || TheSatellites ().Direct () ) return hops;
	Gateway const *used = player->GetGateway ( GATEWAYSTATUS_SOFTWARE );
	if ( used != player->gateways.get (0) ) hops.push_back ( used->ip );
	if ( used->routerip [0] ) hops.push_back ( used->routerip );
	return hops;

}

char const *Outside::Address ()
{

	Player *player = Me ();
	if ( !player || player->gateways.size () == 0 ) return IP_LOCALHOST;
	Gateway const *used = player->GetGateway ( GATEWAYSTATUS_SOFTWARE );
	return used->routerip [0] ? used->routerip : used->OutsideIP ();

}

std::string Outside::ServerSees ()
{

	Player *player = Me ();
	if ( !player || !player->IsConnected () ) return Address ();
	if ( TheSatellites ().Direct () ) return "radio";
	char const *ghost = player->GetConnection ()->GetGhost ();
	return ghost ? ghost : Address ();

}

Gateway *Outside::Owner ( char const *ip )
{

	Player *player = ip && *ip ? Me () : NULL;
	for ( int i = 0; player && i < (int) player->gateways.size (); ++i ) {
		Gateway *gateway = player->gateways.get (i);
		if ( strcmp ( gateway->ip, ip ) == 0 || strcmp ( gateway->outsideip, ip ) == 0 || strcmp ( gateway->routerip, ip ) == 0 ) return gateway;
	}
	return NULL;

}

bool Outside::Mine ( char const *ip )
{

	return Owner ( ip ) != NULL;

}

VLocation *Outside::Place ( char const *ip )
{

	Gateway const *gateway = Owner ( ip );
	return gateway ? game->GetWorld ()->locations.find ( gateway->ip ) : NULL;

}

std::string Outside::Shown ( char const *ip )
{

	Gateway const *gateway = Owner ( ip );
	return gateway ? gateway->OutsideIP () : ip;

}

std::string Outside::Seen ( char const *ip )
{

	Gateway const *gateway = Owner ( ip );
	return gateway && gateway->routerip [0] ? gateway->routerip : Shown ( ip );

}

void Outside::Changes ()
{

	Player *player = Me ();
	if ( !player || !player->IsConnected () ) return;
	player->GetConnection ()->Disconnect ();
	game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();
	game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 0 );

}

void Outside::Ensure ()
{

	Player *player = Me ();
	if ( !player || player->gateways.size () == 0 ) return;
	for ( int i = 0; i < (int) player->gateways.size (); ++i ) player->gateways.get (i)->CheckRouter ();

	// A link without a place would end the game as soon as the list is drawn

	for ( size_t i = player->links.size (); i-- > 0; ) {
		std::string const link = player->links.get (i);
		if ( !game->GetWorld ()->GetVLocation ( link.c_str () ) ) player->RemoveLink ( link.c_str () );
	}

	Gateway *home = player->gateways.get (0);
	if ( home->outsideip [0] ) return;
	home->NewAddress ();

	// The logs of older games call it by its inner name

	DArray <Computer *> *computers = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < computers->size (); ++i ) {
		if ( !computers->valid (i) ) continue;
		DArray <AccessLog *> &logs = computers->get (i)->logbank.logs;
		for ( size_t j = 0; j < logs.size (); ++j )
			for ( AccessLog *log = logs.valid (j) ? logs.get (j) : NULL; log; log = log->originallog )
				{
					if ( strcmp ( log->fromip, IP_LOCALHOST ) == 0 ) log->SetFromIP ( home->outsideip );
					if ( log->data1 && strcmp ( log->data1, IP_LOCALHOST ) == 0 ) log->SetData1 ( home->outsideip );
				}
	}
	delete computers;

}
