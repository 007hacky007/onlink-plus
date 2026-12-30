
#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>

#include <sstream>
#include <string>

#include "vanbakel.h"
#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"

#include "world/world.h"
#include "world/connection.h"
#include "world/player.h"
#include "world/generator/routes.h"

#include "interface/taskmanager/ping.h"

#include "mmgr.h"

static int const WIDTH = 230;
static int const ROW = 13;
static int const NUM_ROWS = 6;
static size_t const LINKS_PER_ROW = 8;


Ping::Ping () : WindowTask ( "ping", "Ping", WIDTH )
{
}

void Ping::CreateParts ()
{

	AddPart ( "total", 0, 0, 13, WIDTH, ROW + 2, "", "The time of the whole route" );
	EclRegisterButtonCallbacks ( PartName ( "total" ).c_str (), PanelDraw, NULL, NULL, NULL );
	AddPart ( "links", 0, 0, 15 + ROW, WIDTH, NUM_ROWS * ROW + 5, "", "The time of every link, beginning at your gateway" );
	EclRegisterButtonCallbacks ( PartName ( "links" ).c_str (), LinksDraw, NULL, NULL, NULL );

}

void Ping::LinksDraw ( EclButton *button, bool highlighted, bool clicked )
{

	PanelBackground ( button );

	std::istringstream rows ( button->caption );
	std::string row;
	for ( int y = button->y + ROW; std::getline ( rows, row ); y += ROW )
		GciDrawText ( button->x + 5, y, (char *) row.c_str (), HELVETICA_10 );

}

void Ping::Tick ( int n )
{

	if ( !IsInterfaceVisible () ) return;

	Connection *connection = game->GetWorld ()->GetPlayer ()->GetConnection ();
	size_t const size = connection->vlocations.size ();

	std::ostringstream links;
	for ( size_t i = 1; i < size; ++i ) {
		if ( i > LINKS_PER_ROW * NUM_ROWS ) { links << " ..."; break; }
		if ( i > 1 ) links << ( ( i - 1 ) % LINKS_PER_ROW ? "  " : "\n" );
		links << Routes::LinkDelay ( connection->vlocations.get ( i - 1 ), connection->vlocations.get (i) );
	}

	char total [64];
	if ( size < 2 )	UplinkStrncpy ( total, "Choose a route on the world map", sizeof ( total ) );
	else			UplinkSnprintf ( total, sizeof ( total ), "%d ms over %d links", Routes::Delay ( connection ), (int) size - 1 );

	SetText ( "total", 0, total );
	SetText ( "links", 0, links.str ().c_str () );

}
