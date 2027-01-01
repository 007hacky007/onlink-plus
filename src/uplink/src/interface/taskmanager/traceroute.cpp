#ifdef WIN32
#include <windows.h>
#endif

#include <algorithm>
#include <string>
#include <vector>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <GL/gl.h>

#include "vanbakel.h"
#include "eclipse.h"
#include "gucci.h"
#include "soundgarden.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"
#include "game/data/data.h"

#include "options/options.h"

#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/generator/doubles.h"
#include "world/generator/routes.h"
#include "world/generator/satellites.h"

#include "interface/taskmanager/traceroute.h"

#include "mmgr.h"


static int const WIDTH = 360;
static int const ROW = 15;
static int const NUM_LINES = 7;
static int const BUTTON = 60;
static int const STATIONS = 4;									// Between the gateway and the target
static int const HOP_MS = 1000;


static Doubles &TheDoubles ()
{

	return game->GetWorld ()->plotgenerator.doubles;

}

static Computer *At ( std::string const &ip )
{

	VLocation *vl = ip.empty () ? NULL : game->GetWorld ()->GetVLocation ( ip.c_str () );
	return vl ? vl->GetComputer () : NULL;

}

Traceroute::Traceroute () : WindowTask ( "traceroute", "Traceroute", WIDTH )
{

	begun = 0;

}

void Traceroute::CreateParts ()
{

	int y = 13;
	AddPart ( "target", 0, 0, y, WIDTH - 3 * BUTTON, ROW, "", "Where the way leads" );
	EclRegisterButtonCallbacks ( PartName ( "target" ).c_str (), PanelDraw, NULL, NULL, NULL );
	AddPart ( "previous", 0, WIDTH - 3 * BUTTON, y, BUTTON, ROW, "Previous", "The addresses of your jobs come first, then your links" );
	EclRegisterButtonCallback ( PartName ( "previous" ).c_str (), PreviousClick );
	AddPart ( "next", 0, WIDTH - 2 * BUTTON, y, BUTTON, ROW, "Next", "The addresses of your jobs come first, then your links" );
	EclRegisterButtonCallback ( PartName ( "next" ).c_str (), NextClick );
	AddPart ( "start", 0, WIDTH - BUTTON, y, BUTTON, ROW, "Start", "Follow the way without connecting" );
	EclRegisterButtonCallback ( PartName ( "start" ).c_str (), StartClick );
	for ( int i = 0; i < NUM_LINES; ++i ) {
		AddPart ( "line", i, 0, y + ( i + 1 ) * ROW, WIDTH, ROW, "", "What does not fit is red" );
		EclRegisterButtonCallbacks ( PartName ( "line", i ).c_str (), LineDraw, NULL, NULL, NULL );
	}

	std::vector <std::string> const all = Addresses ();
	if ( target.empty () && !all.empty () ) target = all [0];
	SetText ( "target", 0, target.c_str () );

}

// A star at the end of a line makes it red

void Traceroute::LineDraw ( EclButton *button, bool highlighted, bool clicked )
{

	PanelBackground ( button );
	std::string text = button->caption;
	bool const red = !text.empty () && text [text.size () - 1] == '*';
	if ( red ) {
		text.erase ( text.size () - 1 );
		glColor4f ( 1.0f, 0.3f, 0.3f, 1.0f );
	}
	GciDrawText ( button->x + 5, button->y + button->height / 2 + 3, (char *) text.c_str (), HELVETICA_10 );
	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );

}

std::vector <std::string> Traceroute::Addresses ()
{

	Player *player = game->GetWorld ()->GetPlayer ();
	std::vector <std::string> all;
	for ( size_t i = 0; i < player->missions.size (); ++i )
		for ( size_t j = 0; j < player->missions.get (i)->links.size (); ++j ) all.push_back ( player->missions.get (i)->links.get (j) );
	for ( size_t i = 0; i < player->links.size (); ++i ) all.push_back ( player->links.get (i) );

	std::vector <std::string> known;
	for ( size_t i = 0; i < all.size (); ++i )
		if ( At ( all [i] ) && std::find ( known.begin (), known.end (), all [i] ) == known.end () ) known.push_back ( all [i] );
	return known;

}

// Over servers that lie near the straight line

std::vector <std::string> Traceroute::WayTo ( std::string const &ip )
{

	Player *player = game->GetWorld ()->GetPlayer ();
	VLocation const *from = game->GetWorld ()->GetVLocation ( player->localhost ), *to = game->GetWorld ()->GetVLocation ( ip.c_str () );
	std::vector <std::string> way ( 1, player->localhost );

	DArray <VLocation *> *all = game->GetWorld ()->locations.ConvertToDArray ();
	for ( int station = 1; station <= STATIONS; ++station ) {
		int const x = from->x + ( to->x - from->x ) * station / ( STATIONS + 1 ), y = from->y + ( to->y - from->y ) * station / ( STATIONS + 1 );
		VLocation const *nearest = NULL;
		int best = 0;
		for ( size_t i = 0; i < all->size (); ++i ) {
			VLocation const *vl = all->valid (i) ? all->get (i) : NULL;
			if ( !vl || !vl->listed || vl == to || !strchr ( vl->ip, '.' ) || TheSatellites ().PlaceOf ( vl->ip ) != -1 || std::find ( way.begin (), way.end (), vl->ip ) != way.end () ) continue;
			int const distance = ( vl->x - x ) * ( vl->x - x ) + ( vl->y - y ) * ( vl->y - y );
			if ( nearest && distance >= best ) continue;
			nearest = vl;
			best = distance;
		}
		if ( nearest ) way.push_back ( nearest->ip );
	}
	delete all;
	way.push_back ( ip );
	return way;

}

std::vector <Traceroute::Line> Traceroute::Lines ( std::string const &ip )
{

	std::vector <Line> lines;
	Computer const *comp = At ( ip );
	if ( !comp ) return lines;
	VLocation const *vl = game->GetWorld ()->GetVLocation ( ip.c_str () );
	bool const wrong = TheDoubles ().Is ( ip.c_str () );
	bool const somebody = ( comp->TYPE & ( COMPUTER_TYPE_PERSONALCOMPUTER | COMPUTER_TYPE_LOCALMACHINE ) ) != 0;
	Line line;
	char text [256];

	Option const *map = app->GetOptions ()->GetOption ( "graphics_worldmap" );					// Every map has its own places
	bool const first = !map || map->value == 0;
	PhysicalGatewayLocation const *cities = first ? PHYSICALGATEWAYLOCATIONS : PHYSICALGATEWAYLOCATIONS_DEFCON;
	int nearest = 0, best = -1;
	for ( int i = 0; i < ( first ? NUM_PHYSICALGATEWAYLOCATIONS : NUM_PHYSICALGATEWAYLOCATIONS_DEFCON ); ++i ) {
		int const x = cities [i].x - vl->x, y = cities [i].y - vl->y, distance = x * x + y * y;
		if ( best != -1 && distance >= best ) continue;
		nearest = i;
		best = distance;
	}
	line.red = false;
	line.text = std::string ( "Place: the nearest city is " ) + cities [nearest].city;
	lines.push_back ( line );

	int const delay = Routes::LinkDelay ( game->GetWorld ()->GetPlayer ()->localhost, ip.c_str () );
	if ( wrong ) { UplinkSnprintf ( text, sizeof ( text ), "Delay: %d ms, too short for the distance", delay / 2 ); }
	else		 { UplinkSnprintf ( text, sizeof ( text ), "Delay: %d ms", delay ); }
	line.red = wrong;
	line.text = text;
	lines.push_back ( line );

	line.red = wrong && strncmp ( comp->name, comp->companyname, strlen ( comp->companyname ) ) != 0;
	line.text = std::string ( "Owner: " ) + ( somebody ? "a private person" : comp->companyname );
	lines.push_back ( line );
	line.red = wrong;
	line.text = std::string ( "InterNIC: " ) + ( wrong ? "no entry" : somebody ? "a private person" : comp->companyname );
	lines.push_back ( line );

	Date since;
	line.red = false;
	if ( TheDoubles ().Since ( ip.c_str (), since ) ) line.text = std::string ( "Running since " ) + since.GetLongString ();
	else {
		unsigned int sum = 0;										// Always the same for the same server
		for ( size_t i = 0; i < ip.size (); ++i ) sum = sum * 31 + (unsigned char) ip [i];
		UplinkSnprintf ( text, sizeof ( text ), "Running since %d", 2000 + (int) ( sum % 9 ) );
		line.text = text;
	}
	lines.push_back ( line );

	Computer const *real = At ( TheDoubles ().RealOne ( ip.c_str () ) );
	if ( real ) {
		line.red = true;
		line.text = std::string ( "Looks like " ) + real->name;
		lines.push_back ( line );
		line.red = false;
		line.text = std::string ( "The address of that one is " ) + real->ip;
		lines.push_back ( line );
	}
	return lines;

}

int Traceroute::Hops () const
{

	return begun == 0 ? 0 : std::min ( (int) way.size (), ( (int) EclGetAccurateTime () - begun ) / HOP_MS + 1 );

}

std::vector <std::string> Traceroute::Shown ()
{

	Traceroute const *task = (Traceroute const *) SvbGetTask ( "Traceroute" );
	if ( !task || task->begun == 0 ) return std::vector <std::string> ();
	return std::vector <std::string> ( task->way.begin (), task->way.begin () + task->Hops () );

}

void Traceroute::Choose ( int step )
{

	std::vector <std::string> const all = Addresses ();
	if ( all.empty () ) return;
	size_t const at = std::find ( all.begin (), all.end (), target ) - all.begin ();
	target = all [at == all.size () ? 0 : ( at + all.size () + step ) % all.size ()];
	begun = 0;
	way.clear ();
	SetText ( "target", 0, target.c_str () );

}

void Traceroute::Start ()
{

	if ( !At ( target ) ) {
		target = "";
		Choose ( 0 );
		return;
	}
	way = WayTo ( target );
	begun = (int) EclGetAccurateTime ();
	SgPlaySound ( "sounds/runsoftware.wav", true );

}

void Traceroute::NextClick ( EclButton *button )
{

	( (Traceroute *) FromButton ( button ) )->Choose ( 1 );

}

void Traceroute::PreviousClick ( EclButton *button )
{

	( (Traceroute *) FromButton ( button ) )->Choose ( -1 );

}

void Traceroute::StartClick ( EclButton *button )
{

	( (Traceroute *) FromButton ( button ) )->Start ();

}

void Traceroute::Tick ( int n )
{

	if ( !IsInterfaceVisible () ) return;

	if ( begun != 0 && !At ( target ) ) begun = 0;				// The server is gone
	int const hops = Hops ();
	std::vector <Line> lines;
	if ( hops > 0 && hops == (int) way.size () ) lines = Lines ( target );
	else for ( int i = 1; i < hops; ++i ) {
		char text [96];
		UplinkSnprintf ( text, sizeof ( text ), "%d: %s", i, way [i].c_str () );
		Line line;
		line.text = text;
		line.red = false;
		lines.push_back ( line );
	}
	for ( int i = 0; i < NUM_LINES; ++i ) SetText ( "line", i, i < (int) lines.size () ? ( lines [i].text + ( lines [i].red ? "*" : "" ) ).c_str () : "" );

}
