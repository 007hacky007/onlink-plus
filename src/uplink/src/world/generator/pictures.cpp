#include "stdafx.h"

#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <vector>

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"

#include "game/data/satellitedata.h"

#include "world/vlocation.h"
#include "world/computer/databank.h"
#include "world/generator/orbits.h"
#include "world/generator/pictures.h"
#include "world/generator/worldgenerator.h"

#include "mmgr.h"

static char const *const HEAD = "PICTURE;";

struct View
{
	float x, y;												// Of the middle
	int detail, subject, seed;
	float subjectx, subjecty;
	bool paper;												// Somebody has left a sheet of it outside
};


static bool Parse ( char const *contents, View &view )
{

	int x, y, sx, sy;
	if ( !contents || strncmp ( contents, HEAD, strlen ( HEAD ) ) != 0 ||
		 sscanf ( contents + strlen ( HEAD ), "%d;%d;%d;%d;%d;%d;%d", &x, &y, &view.detail, &view.subject, &sx, &sy, &view.seed ) != 7 ) return false;
	view.x = x / 10.0f;
	view.y = y / 10.0f;
	view.subjectx = sx / 10.0f;
	view.subjecty = sy / 10.0f;
	view.paper = strstr ( contents, ";#L" ) != NULL;
	view.detail = std::max ( 1, std::min ( 2, view.detail ) );
	return true;

}

std::string Pictures::Contents ( float x, float y, int detail, int subject, float subjectx, float subjecty )
{

	char text [128];
	UplinkSnprintf ( text, sizeof ( text ), "%s%d;%d;%d;%d;%d;%d;%d", HEAD, (int) ( x * 10 + 0.5f ), (int) ( y * 10 + 0.5f ), detail, subject,
					 (int) ( subjectx * 10 + 0.5f ), (int) ( subjecty * 10 + 0.5f ), ( (int) ( x * 10 ) * 31 + (int) ( y * 10 ) * 17 ) % 30000 );		// Twice the same place looks the same
	return text;

}

bool Pictures::IsPicture ( Data const *file )
{

	View view;
	return file && !file->encrypted && !file->compressed && !file->corrupt && Parse ( file->contents, view );

}

// Over the edge of the map it goes on at the other one

static float Across ( float from, float to )
{

	float const way = to - from;
	return way > VIRTUAL_WIDTH / 2 ? way - VIRTUAL_WIDTH : way < -VIRTUAL_WIDTH / 2 ? way + VIRTUAL_WIDTH : way;

}

bool Pictures::Shows ( Data const *file, float x, float y )
{

	View view;
	return file && Parse ( file->contents, view ) && fabsf ( Across ( view.x, x ) ) <= PICTURE_WIDTH / 2.0f - 1 && fabsf ( y - view.y ) <= PICTURE_HEIGHT / 2.0f - 0.5f;

}

int Pictures::Subject ( Data const *file )
{

	View view;
	return file && Parse ( file->contents, view ) ? view.subject : NOTHING;

}

bool Pictures::ShowsSubject ( Data const *file, int subject, float x, float y, float within )
{

	View view;
	return file && Parse ( file->contents, view ) && view.subject == subject && Shows ( file, view.subjectx, view.subjecty ) &&
		   Orbits::Distance ( Orbits::Spot ( view.subjectx, view.subjecty ), Orbits::Spot ( x, y ) ) <= within;

}

std::string Pictures::MarkOf ( Data const *file )
{

	char const *at = file && file->contents ? strstr ( file->contents, ";#" ) : NULL;
	return at ? at + 2 : "";

}

// Behind everything else, so the same place still looks the same

long Pictures::TakenAt ( Data const *file )
{

	char const *at = file && file->contents ? strstr ( file->contents, ";@" ) : NULL;
	return at ? atol ( at + 2 ) : 0;

}

// ============================================================================
// Drawing


static float Hash ( int a, int b, int c )
{

	unsigned int n = (unsigned int) a * 374761393u + (unsigned int) b * 668265263u + (unsigned int) c * 2147483647u;
	n = ( n ^ ( n >> 13 ) ) * 1274126177u;
	return ( ( n ^ ( n >> 16 ) ) & 0xFFFF ) / 65535.0f;

}

static float Smooth ( float x, float y, int seed )
{

	int const left = (int) floorf ( x ), top = (int) floorf ( y );
	float u = x - left, v = y - top;
	u = u * u * ( 3 - 2 * u );
	v = v * v * ( 3 - 2 * v );
	return ( Hash ( left, top, seed ) * ( 1 - u ) + Hash ( left + 1, top, seed ) * u ) * ( 1 - v ) + ( Hash ( left, top + 1, seed ) * ( 1 - u ) + Hash ( left + 1, top + 1, seed ) * u ) * v;

}

static float Rough ( float x, float y, int seed )			// 0 to 1
{

	return Smooth ( x, y, seed ) * 0.5f + Smooth ( x * 2.1f, y * 2.1f, seed + 1 ) * 0.28f + Smooth ( x * 4.3f, y * 4.3f, seed + 2 ) * 0.15f + Smooth ( x * 9.1f, y * 9.1f, seed + 3 ) * 0.07f;

}

static float Land ( float x, float y )						// Of the mask of the map, without its corners
{

	int const left = (int) floorf ( x - 0.5f ), top = (int) floorf ( y - 0.5f );
	float const u = x - 0.5f - left, v = y - 0.5f - top;
	float land [2] [2];
	for ( int i = 0; i < 2; ++i )
		for ( int j = 0; j < 2; ++j )
			land [i] [j] = WorldGenerator::IsLand ( ( left + i + VIRTUAL_WIDTH ) % VIRTUAL_WIDTH, std::max ( 0, std::min ( VIRTUAL_HEIGHT - 1, top + j ) ) ) ? 1.0f : 0.0f;
	return ( land [0] [0] * ( 1 - u ) + land [1] [0] * u ) * ( 1 - v ) + ( land [0] [1] * ( 1 - u ) + land [1] [1] * u ) * v;

}

static bool Box ( float x, float y, float left, float top, float right, float bottom )
{

	return x >= left && x <= right && y >= top && y <= bottom;

}

// Light of the thing at this point, -1 = it is not there.  It is two units wide or so

static float Thing ( int subject, float x, float y )
{

	float const away = sqrtf ( x * x + y * y );
	if ( subject == Pictures::PLATFORM ) {
		if ( fabsf ( x - y ) < 0.08f && Box ( x, y, 0.5f, 0.5f, 1.5f, 1.5f ) ) return 0.75f;					// The arm with the flame
		if ( sqrtf ( ( x - 1.6f ) * ( x - 1.6f ) + ( y - 1.6f ) * ( y - 1.6f ) ) < 0.24f ) return 1.0f;
		if ( sqrtf ( ( x + 0.45f ) * ( x + 0.45f ) + ( y + 0.45f ) * ( y + 0.45f ) ) < 0.24f ) return 0.95f;	// Where the helicopter lands
		if ( Box ( x, y, -0.12f, -0.12f, 0.12f, 0.12f ) ) return 1.0f;
		if ( Box ( x, y, -0.75f, -0.75f, 0.75f, 0.75f ) ) return fabsf ( x ) < 0.06f || fabsf ( y ) < 0.06f ? 0.45f : 0.7f;
		if ( fabsf ( fabsf ( x ) - 0.85f ) < 0.14f && fabsf ( fabsf ( y ) - 0.85f ) < 0.14f ) return 0.55f;
	}
	else if ( subject == Pictures::SHIP ) {
		float const along = x * 0.94f + y * 0.34f, side = fabsf ( y * 0.94f - x * 0.34f );
		if ( along > -1.3f && along < 1.3f && side < ( along > 0.7f ? 0.28f * ( 1.3f - along ) / 0.6f : 0.28f ) ) {
			if ( along < -0.85f ) return 0.98f;																	// The bridge
			float const box = ( along + 2 ) * 4;
			return box - floorf ( box ) < 0.18f ? 0.35f : 0.55f + 0.3f * Hash ( (int) box, side < 0.1f, 5 );	// Containers
		}
		if ( along <= -1.3f && along > -4.0f && side < 0.14f + ( -1.3f - along ) * 0.16f && side > ( -1.3f - along ) * 0.1f ) return 0.38f;		// Its wake
	}
	else if ( subject == Pictures::POLAR ) {
		if ( away < 0.34f ) return away < 0.08f ? 0.3f : 0.95f;													// A dome, huts, and a flag way
		for ( int i = 0; i < 4; ++i ) if ( Box ( x, y, -1.4f + i * 0.75f, 0.6f, -0.95f + i * 0.75f, 0.85f ) ) return 0.12f;
		if ( Box ( x, y, -1.5f, -1.1f, 1.3f, -0.98f ) ) return 0.3f;
		if ( Box ( x, y, -0.05f, -1.0f, 0.05f, 0.6f ) ) return 0.35f;
	}
	else if ( subject == Pictures::BUNKER ) {
		if ( Box ( x, y, -0.9f, -0.55f, 0.9f, 0.55f ) ) {
			if ( Box ( x, y, -0.2f, 0.3f, 0.2f, 0.55f ) ) return 0.02f;											// Its gate
			return fabsf ( x ) > 0.82f || fabsf ( y ) > 0.47f ? 0.9f : 0.5f;
		}
		if ( Box ( x, y, -0.08f, 0.55f, 0.08f, 4.0f ) ) return 0.75f;											// A road that comes from nowhere
		if ( fabsf ( std::max ( fabsf ( x ) / 1.7f, fabsf ( y ) / 1.3f ) - 1 ) < 0.04f ) return 0.65f;			// The fence
	}
	return -1;

}

static void Make ( View const &view, std::vector <unsigned char> &pixels, int columns, int rows )
{

	pixels.resize ( columns * rows );
	bool const clouds = view.seed % 3 == 0;
	for ( int row = 0; row < rows; ++row )
		for ( int column = 0; column < columns; ++column ) {

			float const x = view.x + ( ( column + 0.5f ) / columns - 0.5f ) * PICTURE_WIDTH, y = view.y + ( ( row + 0.5f ) / rows - 0.5f ) * PICTURE_HEIGHT;
			float const rough = Rough ( x * 1.3f, y * 1.3f, 11 ), height = Land ( x, y ) + ( rough - 0.5f ) * 0.9f - 0.5f;
			float light;
			if ( height > 0 ) {
				light = 0.24f + 0.30f * Rough ( x * 2.0f, y * 2.0f, 31 ) + ( height < 0.05f ? 0.25f : 0.0f );

				// Cities: here and there, and with streets

				int const cellx = (int) floorf ( x / 2 ), celly = (int) floorf ( y / 2 );
				if ( Hash ( cellx, celly, 77 ) < 0.20f ) {
					float const dx = x / 2 - cellx - 0.5f, dy = y / 2 - celly - 0.5f, near_ = 1 - 2.2f * sqrtf ( dx * dx + dy * dy );
					bool const street = fabsf ( dx * 9 - floorf ( dx * 9 + 0.5f ) ) < 0.16f || fabsf ( dy * 9 - floorf ( dy * 9 + 0.5f ) ) < 0.16f;
					if ( near_ > 0 && ( street || Hash ( (int) ( x * 11 ), (int) ( y * 11 ), 5 ) < near_ * 0.5f ) ) light = std::max ( light, 0.5f + 0.5f * near_ );
				}
			}
			else light = 0.07f + 0.09f * Rough ( x * 5.0f + y * 2.0f, y * 9.0f, 51 ) + ( height > -0.05f ? 0.12f : 0.0f );

			if ( view.subject ) {
				float const thing = Thing ( view.subject, Across ( view.subjectx, x ), y - view.subjecty );
				if ( thing >= 0 ) light = thing;
				if ( view.paper ) {
					float const px = Across ( view.subjectx, x ), py = y - view.subjecty;
					if ( Box ( px, py, 0.10f, -0.70f, 0.68f, -0.14f ) ) light = Box ( px, py, 0.24f, -0.56f, 0.56f, -0.24f ) ? 1.0f : 0.1f;
				}
			}
			if ( clouds ) {
				float const cloud = Rough ( x * 0.35f, y * 0.5f, view.seed ) - 0.62f;
				if ( cloud > 0 ) light += std::min ( 0.45f, cloud * 3.5f );
			}

			light += ( Hash ( column, row, view.seed ) - 0.5f ) * 0.10f;										// Grain, and the lines
			if ( row * 60 / rows % 2 ) light *= 0.90f;
			pixels [row * columns + column] = (unsigned char) ( 255 * std::max ( 0.0f, std::min ( 1.0f, light ) ) );

		}

}

unsigned char const *Pictures::Pixels ( char const *contents, int &columns, int &rows )
{

	// The last ones are kept, two can be open at once

	static std::string last [3];
	static std::vector <unsigned char> pixels [3];
	static int next = 0;

	View view;
	if ( !Parse ( contents, view ) ) return NULL;
	columns = COLUMNS * view.detail;
	rows = LINES * view.detail;
	for ( int i = 0; i < 3; ++i ) if ( last [i] == contents ) return &(pixels [i] [0]);
	int const place = next;
	next = ( next + 1 ) % 3;
	last [place] = contents;
	Make ( view, pixels [place], columns, rows );
	return &(pixels [place] [0]);

}

void Pictures::DrawStrip ( char const *contents, int x, int y, int w, int h, int first, int count )
{

	int columns, rows;
	unsigned char const *pixels = Pixels ( contents, columns, rows );
	if ( !pixels || count <= 0 ) return;
	int const detail = rows / LINES, from = first * detail, until = std::min ( rows, ( first + count ) * detail );
	float const wide = (float) w / columns, high = (float) h / ( count * detail );

	glBegin ( GL_QUADS );
	for ( int row = from; row < until; ++row )
		for ( int column = 0; column < columns; ++column ) {
			float const light = pixels [row * columns + column] / 255.0f, left = x + column * wide, top = y + ( row - from ) * high;
			glColor3f ( light * 0.80f, light, light * 0.88f );
			glVertex2f ( left, top );
			glVertex2f ( left + wide, top );
			glVertex2f ( left + wide, top + high );
			glVertex2f ( left, top + high );
		}
	glEnd ();
	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );

}

void Pictures::Draw ( char const *contents, int x, int y, int w, int h, int lines )
{

	lines = std::max ( 0, std::min ( (int) LINES, lines ) );
	glColor3f ( 0.0f, 0.0f, 0.0f );
	glBegin ( GL_QUADS );
		glVertex2i ( x, y );
		glVertex2i ( x + w, y );
		glVertex2i ( x + w, y + h );
		glVertex2i ( x, y + h );
	glEnd ();
	DrawStrip ( contents, x, y, w, h * lines / LINES, 0, lines );

}
