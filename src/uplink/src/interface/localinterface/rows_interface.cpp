#ifdef WIN32
#include <windows.h>
#endif

#include <stdio.h>
#include <string.h>

#include <algorithm>

#include <GL/gl.h>

#include "eclipse.h"
#include "gucci.h"
#include "image.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"

#include "options/options.h"

#include "interface/interface.h"
#include "interface/scrollbox.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/rows_interface.h"

#include "mmgr.h"

static int const MOSTROWS = 8;
static int const ROW = 34;
static int const PICTURE = 30;


RowsInterface::RowsInterface ( char const *newprefix, char const *newheading, char const *newnothing, char const *newtooltip )
{

	prefix = newprefix;
	heading = newheading;
	nothing = newnothing;
	tooltip = newtooltip;
	offset = 0;
	lastupdate = 0;

}

RowsInterface::~RowsInterface ()
{
}

int RowsInterface::NumRows () const
{

	return std::max ( 1, std::min ( MOSTROWS, ( screenh - ( paneltop + 120 + Above () ) ) / ROW ) );

}

std::string RowsInterface::Name ( char const *part, int number ) const
{

	char name [64];
	if ( number == -1 ) { UplinkSnprintf ( name, sizeof ( name ), "%s_%s", prefix, part ); }
	else				{ UplinkSnprintf ( name, sizeof ( name ), "%s_%s %d", prefix, part, number ); }
	return name;

}

RowsInterface *RowsInterface::Current ()
{

	LocalInterface *panel = game->GetInterface ()->GetLocalInterface ();
	int const screen = panel->InScreen ();
	return screen == SCREEN_BIOMETRICS || screen == SCREEN_PCCONTROL || screen == SCREEN_RELATIONS || screen == SCREEN_PCSECURE || screen == SCREEN_TERMINAL ? (RowsInterface *) panel->GetInterfaceScreen () : NULL;

}

void RowsInterface::TitleClick ( EclButton *button )
{

	game->GetInterface ()->GetLocalInterface ()->RunScreen ( SCREEN_NONE );

}

void RowsInterface::RowClick ( EclButton *button )
{

	RowsInterface *panel = Current ();
	int index = 0;
	sscanf ( button->name, "%*s %d", &index );
	if ( !panel ) return;

	// Something can be gone since the list was shown

	std::vector <Row> const seen = panel->rows;
	panel->SetRows ();
	index += panel->offset;
	if ( index < (int) seen.size () && index < (int) panel->rows.size () && seen [index].title == panel->rows [index].title )
		panel->Click ( index, button->name );

}

void RowsInterface::RowDraw ( EclButton *button, bool highlighted, bool clicked )
{

	RowsInterface *panel = Current ();
	int index = 0;
	sscanf ( button->name, "%*s %d", &index );
	if ( !panel ) return;

	index += panel->offset;
	if ( index >= (int) panel->rows.size () ) return;				// Nothing but the panel

	// Like any other button, but with two lines

	Row const &row = panel->rows [index];
	EclButton background ( button->x, button->y, button->width, button->height, "", "rows_background" );
	button_draw ( &background, highlighted, clicked );

	int const screenheight = app->GetOptions ()->GetOptionValue ( "graphics_screenheight" );
	glScissor ( button->x, screenheight - ( button->y + button->height ), button->width - 3, button->height );
	glEnable ( GL_SCISSOR_TEST );
	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );
	GciDrawText ( button->x + 5, button->y + 13, row.title.c_str (), HELVETICA_10 );
	GciDrawText ( button->x + 5, button->y + 26, row.details.c_str (), HELVETICA_10 );
	glDisable ( GL_SCISSOR_TEST );

}

void RowsInterface::PictureDraw ( EclButton *button, bool highlighted, bool clicked )
{

	if ( button->image_standard ) button->image_standard->Draw ( button->x, button->y );

}

void RowsInterface::ScrollChange ( char const *scrollname, int newindex )
{

	RowsInterface *panel = Current ();
	if ( !panel ) return;
	panel->offset = newindex;
	panel->Show ();

}

// The text stands in the caption too, the button itself draws both lines

void RowsInterface::Show ()
{

	for ( int i = 0; i < NumRows (); ++i ) {

		int const index = i + offset;
		bool const used = index < (int) rows.size ();
		std::string const name = Name ( "row", i );
		EclButton *button = EclGetButton ( name.c_str () );
		if ( !button ) return;
		button->SetCaption ( used ? ( rows [index].title + "\n" + rows [index].details ).c_str () : "" );
		button->SetTooltip ( used ? tooltip : " " );
		EclDirtyButton ( name.c_str () );

		std::string const picture = used ? rows [index].picture : "";
		if ( picture == pictures [i] ) continue;
		Image *image = NULL;
		if ( !picture.empty () ) {
			image = LoadTIF ( picture.c_str () );
			image->Scale ( PICTURE, PICTURE );
		}
		EclGetButton ( Name ( "picture", i ).c_str () )->SetStandardImage ( image );
		EclDirtyButton ( Name ( "picture", i ).c_str () );
		delete images [i];
		images [i] = image;
		pictures [i] = picture;

	}

	EclButton *text = EclGetButton ( Name ( "nothing" ).c_str () );
	char const *const caption = rows.empty () ? nothing : " ";
	if ( text && strcmp ( text->caption, caption ) != 0 ) text->SetCaption ( caption );

}

void RowsInterface::SetRows ()
{

	std::vector <Row> const before = rows;
	rows.clear ();
	Read ();
	if ( rows == before ) return;

	if ( rows.size () != before.size () ) {
		ScrollBox *scroll = ScrollBox::GetScrollBox ( Name ( "scroll" ).c_str () );
		offset = std::max ( 0, std::min ( offset, (int) rows.size () - NumRows () ) );
		if ( scroll ) {
			scroll->SetNumItems ( (int) rows.size () );
			scroll->SetCurrentIndex ( offset );
		}
	}
	Show ();

}

void RowsInterface::Create ()
{

	if ( IsVisible () ) return;

	LocalInterfaceScreen::Create ();

	int const x = screenw - panelwidth;
	int const width = panelwidth - 7;
	int y = paneltop + 3;

	EclRegisterButton ( x, y, width, 15, heading, "Remove this screen", Name ( "title" ).c_str () );
	EclRegisterButtonCallback ( Name ( "title" ).c_str (), TitleClick );
	y += 22 + Above ();

	rows.clear ();
	Read ();
	offset = 0;
	int const numrows = NumRows ();
	images.assign ( numrows, (Image *) NULL );
	pictures.assign ( numrows, "" );

	EclRegisterButton ( x, y, width - 20, 80, " ", "", Name ( "nothing" ).c_str () );
	EclRegisterButtonCallbacks ( Name ( "nothing" ).c_str (), text_draw, NULL, NULL, NULL );

	for ( int i = 0; i < numrows; ++i ) {
		int const left = HasPictures () ? PICTURE + 3 : 0;
		std::string const picture = Name ( "picture", i );
		EclRegisterButton ( x, y + i * ROW, HasPictures () ? PICTURE : 1, PICTURE, "", "", picture.c_str () );
		EclRegisterButtonCallbacks ( picture.c_str (), PictureDraw, NULL, NULL, NULL );
		std::string const name = Name ( "row", i );
		EclRegisterButton ( x + left, y + i * ROW, width - 20 - left, PICTURE, "", " ", name.c_str () );
		EclRegisterButtonCallbacks ( name.c_str (), RowDraw, RowClick, button_click, button_highlight );
	}

	ScrollBox::CreateScrollBox ( Name ( "scroll" ).c_str (), x + width - 15, y, 15, numrows * ROW - 4, (int) rows.size (), numrows, 0, ScrollChange );

	Show ();

}

void RowsInterface::Remove ()
{

	if ( !IsVisible () ) return;

	LocalInterfaceScreen::Remove ();

	EclRemoveButton ( Name ( "title" ).c_str () );
	EclRemoveButton ( Name ( "nothing" ).c_str () );
	for ( int i = 0; i < NumRows (); ++i ) {
		EclRemoveButton ( Name ( "row", i ).c_str () );
		EclRemoveButton ( Name ( "picture", i ).c_str () );
	}
	ScrollBox::RemoveScrollBox ( Name ( "scroll" ).c_str () );

	for ( size_t i = 0; i < images.size (); ++i ) delete images [i];
	images.clear ();
	pictures.clear ();

}

void RowsInterface::Update ()
{

	if ( time ( NULL ) <= lastupdate || !IsVisible () ) return;
	lastupdate = time ( NULL );
	SetRows ();

}

bool RowsInterface::IsVisible () const
{

	return EclGetButton ( Name ( "title" ).c_str () ) != NULL;

}
