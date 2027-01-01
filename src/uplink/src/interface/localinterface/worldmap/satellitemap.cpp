#include "stdafx.h"

#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>

#include <math.h>
#include <stdio.h>

#include <string>

#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"

#include "world/world.h"
#include "world/connection.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/generator/satellites.h"

#include "interface/localinterface/worldmap/satellitemap.h"
#include "interface/localinterface/worldmap/worldmap_interface.h"

#include "mmgr.h"

static int const CORNERS = 64;
static int const DOT_SIZE = 9;								// Of a dot that can be clicked


static long Now ()
{

	return Orbits::Seconds ( &(game->GetWorld ()->date) );

}

static std::string Button ( int slot )
{

	char name [32];
	UplinkSnprintf ( name, sizeof ( name ), "satellitemap %d", slot );
	return name;

}

bool SatelliteMap::Shows ( int slot )
{

	Satellites const &satellites = TheSatellites ();
	return satellites.Comp ( slot ) && Satellites::TunerVersion () > 0 && ( Satellites::Listed ( slot ) || satellites.Get ( slot ).found );

}

void SatelliteMap::Update ()
{

	bool const large = EclGetButton ( "worldmap_largemap" ) != NULL;
	for ( int slot = 0; slot < NUM_SATELLITES; ++slot ) {

		std::string const name = Button ( slot );
		EclButton *button = EclGetButton ( name.c_str () );
		int x = 0, y = 0;
		bool shown = large && Shows ( slot );
		if ( shown ) {
			Orbits::Spot const spot = TheSatellites ().Position ( slot, Now () );
			float sx, sy;
			WorldMapInterface::ToLargeMap ( spot.x, spot.y, sx, sy );
			x = (int) sx - DOT_SIZE / 2;
			y = (int) sy - DOT_SIZE / 2;
			MapRectangle map = WorldMapInterface::GetLargeMapRect ();
			MapRectangle const dot ( x, y, DOT_SIZE, DOT_SIZE );
			shown = map.contains ( dot );
		}

		if ( !shown ) {
			if ( button ) EclRemoveButton ( name.c_str () );
		}
		else if ( !button ) {
			EclRegisterButton ( x, y, DOT_SIZE, DOT_SIZE, "", "Use this satellite", name.c_str () );
			EclRegisterButtonCallbacks ( name.c_str (), Draw, Click, button_click, button_highlight );
		}
		else if ( button->x != x || button->y != y ) {
			button->x = x;
			button->y = y;
			EclDirtyButton ( name.c_str () );
		}

	}

}

void SatelliteMap::Click ( EclButton *button )
{

	int slot;
	sscanf ( button->name, "%*s %d", &slot );
	Connection *connection = game->GetWorld ()->GetPlayer ()->GetConnection ();
	if ( connection->Connected () )	EclRegisterCaptionChange ( "worldmap_texthelp", "You cannot modify an existing connection. Disconnect first." );
	else							connection->AddOrRemoveVLocation ( TheSatellites ().Get ( slot ).ip.c_str () );

}

void SatelliteMap::Draw ( EclButton *button, bool highlighted, bool clicked )
{

	int slot;
	sscanf ( button->name, "%*s %d", &slot );
	Satellites const &satellites = TheSatellites ();
	if ( !satellites.Comp ( slot ) ) return;
	bool const chosen = game->GetWorld ()->GetPlayer ()->GetConnection ()->LocationIncluded ( satellites.Get ( slot ).ip.c_str () );

	float const x = button->x + DOT_SIZE / 2.0f, y = button->y + DOT_SIZE / 2.0f, half = highlighted || clicked || chosen ? 4.5f : 3.5f;
	if ( chosen )							glColor3f ( 1.0f, 1.0f, 0.5f );
	else if ( highlighted || clicked )		glColor3f ( 1.0f, 1.0f, 1.0f );
	else									glColor3f ( 0.4f, 0.9f, 1.0f );
	glBegin ( GL_QUADS );
		glVertex2f ( x - half, y );
		glVertex2f ( x, y + half );
		glVertex2f ( x + half, y );
		glVertex2f ( x, y - half );
	glEnd ();
	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );

}

static void Circle ( Orbits::Spot const &spot, float radius )
{

	// What goes over one edge of the map comes in at the other

	for ( int side = -1; side <= 1; ++side ) {
		float const middle = spot.x + side * VIRTUAL_WIDTH;
		if ( middle + radius < 0 || middle - radius > VIRTUAL_WIDTH ) continue;
		glBegin ( GL_LINE_LOOP );
		for ( int i = 0; i < CORNERS; ++i ) {
			float const angle = 6.2831853f * i / CORNERS;
			float x, y;
			WorldMapInterface::ToLargeMap ( middle + radius * cosf ( angle ), spot.y + radius * sinf ( angle ), x, y );
			glVertex2f ( x, y );
		}
		glEnd ();
	}

}

void SatelliteMap::DrawLarge ()
{

	if ( !Satellites::TunerVersion () ) return;
	Satellites const &satellites = TheSatellites ();

	// Where somebody can listen

	for ( int i = 0; i < NUM_STATIONS + ( satellites.DishLevel () ? 1 : 0 ); ++i ) {
		Orbits::Spot const spot = satellites.ReceiverSpot ( i );
		float x, y;
		WorldMapInterface::ToLargeMap ( spot.x, spot.y, x, y );
		glColor4f ( 0.5f, 1.0f, 0.6f, 1.0f );
		glBegin ( GL_LINES );
			glVertex2f ( x - 5, y );	glVertex2f ( x + 6, y );
			glVertex2f ( x, y - 5 );	glVertex2f ( x, y + 6 );
		glEnd ();
		GciDrawText ( (int) x + 8, (int) y - 4, i == NUM_STATIONS ? "Your dish" : satellites.ReceiverName ( i ).c_str (), HELVETICA_10 );
	}

	long const now = Now ();
	for ( int slot = 0; slot < NUM_SATELLITES; ++slot ) {
		if ( !Shows ( slot ) ) continue;
		Orbits::Spot const spot = satellites.Position ( slot, now );
		bool const locked = slot == satellites.Locked ();
		if ( locked )	glColor4f ( 1.0f, 1.0f, 0.5f, 1.0f );
		else			glColor4f ( 0.25f, 0.6f, 0.8f, 1.0f );
		Circle ( spot, SATELLITE_RADIUS );
		if ( locked && satellites.Hold () < SATELLITE_RADIUS ) {
			glLineStipple ( 1, 0x3333 );
			glEnable ( GL_LINE_STIPPLE );
			Circle ( spot, satellites.Hold () );
			glDisable ( GL_LINE_STIPPLE );
		}
		float x, y;
		WorldMapInterface::ToLargeMap ( spot.x, spot.y, x, y );
		glColor4f ( 0.6f, 0.9f, 1.0f, 1.0f );
		GciDrawText ( (int) x + 9, (int) y + 3, satellites.Name ( slot ).c_str (), HELVETICA_10 );
	}
	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );

}

void SatelliteMap::DrawSmall ( EclButton const *map )
{

	if ( !Satellites::TunerVersion () ) return;
	Satellites const &satellites = TheSatellites ();
	long const now = Now ();
	glBegin ( GL_QUADS );
	for ( int slot = 0; slot < NUM_SATELLITES; ++slot ) {
		if ( !Shows ( slot ) ) continue;
		Orbits::Spot const spot = satellites.Position ( slot, now );
		int const x = map->x + (int) ( spot.x / VIRTUAL_WIDTH * map->width ), y = map->y + (int) ( spot.y / VIRTUAL_HEIGHT * map->height );
		if ( slot == satellites.Locked () )	glColor4f ( 1.0f, 1.0f, 0.5f, 1.0f );
		else								glColor4f ( 0.4f, 0.9f, 1.0f, 1.0f );
		glVertex2i ( x - 1, y - 1 );
		glVertex2i ( x + 2, y - 1 );
		glVertex2i ( x + 2, y + 2 );
		glVertex2i ( x - 1, y + 2 );
	}
	glEnd ();
	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );

}
