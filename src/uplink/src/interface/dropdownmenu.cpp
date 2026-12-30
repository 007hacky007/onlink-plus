
// DropDownMenu.cpp: implementation of the DropDownMenu class.
//
//////////////////////////////////////////////////////////////////////

#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>

#include <stdio.h>
#include <string.h>

#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl.h"
#include "app/opengl_interface.h"

#include "interface/dropdownmenu.h"
#include "interface/scrollbox.h"

#include "mmgr.h"


LList <DropDownMenu *> DropDownMenu::dropdownmenus;


DropDownMenu::DropDownMenu ()
{

	interfacevisible = menuvisible = false;

	strncpy ( name, "NewDropDownMenu", 64 );

	x = y = width = 0;
	height = 18;

	currentindex = 0;
	callback = NULL;

	maxlistsize = 10;
	topindex = 0;

}

DropDownMenu::~DropDownMenu ()
{

	if ( interfacevisible ) RemoveInterface ();

	for ( int i = menuitems.size () - 1; i >= 0; i-- )
		delete menuitems.get ( i );

}

void DropDownMenu::SetName ( char const *newname )
{

	UplinkAssert (strlen(newname) < 64);
	strncpy ( name, newname, 64 );
	UplinkAssert (GetDropDownMenu(name) == NULL);

}

void DropDownMenu::SetDimensions ( int newx, int newy, int newwidth )
{

	x = newx;
	y = newy;
	width = newwidth;

}

void DropDownMenu::SetCurrentIndex ( int newindex )
{

	currentindex = newindex;

}

void DropDownMenu::SetMaxSizeListDisplay ( int newsize )
{

	if ( !interfacevisible )
		maxlistsize = newsize;

}

void DropDownMenu::SetCallback ( void (*newcallback) ( char const *, int ) )
{

	callback = newcallback;

}

int DropDownMenu::GetCurrentIndex ()
{

	return currentindex;

}

char *DropDownMenu::GetCurrentItemTitle ()
{

	if ( !menuitems.valid ( currentindex ) ) return NULL;

	return menuitems.get ( currentindex )->caption;

}

void DropDownMenu::AddMenuItem ( char const *caption, char const *tooltip, void (*newcallback) ( char const *, int ) )
{

	DropDownMenuItem *item = new DropDownMenuItem;
	item->caption = cc_newstr ( caption );
	item->tooltip = cc_newstr ( tooltip );
	item->callback = newcallback;

	if ( menuvisible ) {
		RemoveMenu ();
		menuitems.insert_back ( item );
		CreateMenu ();
	}
	else
		menuitems.insert_back ( item );

	if ( menuitems.size () <= maxlistsize )
		height += 16;

}

void DropDownMenu::RemoveMenuItem ( int index )
{

	if ( !menuitems.valid ( index ) ) return;

	if ( topindex + maxlistsize > menuitems.size () )
		topindex--;

	delete menuitems.get ( index );

	if ( menuvisible ) {
		RemoveMenu ();
		menuitems.remove ( index );
		CreateMenu ();
	}
	else
		menuitems.remove ( index );

	if ( currentindex == index )
		currentindex = -1;

}

void DropDownMenu::RemoveMenuItem ( char const *caption )
{

	for ( int i = menuitems.size () - 1; i >= 0; i-- ) {
		if ( strcmp ( caption, menuitems.get ( i )->caption ) == 0 ) {
			RemoveMenuItem ( i );
			return;
		}
	}

}

void DropDownMenu::ClearMenuItems ()
{

	RemoveMenu ();

	for ( int i = menuitems.size () - 1; i >= 0; i-- )
		delete menuitems.get ( i );

	menuitems.empty ();

	currentindex = -1;
	topindex = 0;

}

void DropDownMenu::SelectionDraw ( EclButton *button, bool highlighted, bool clicked )
{

	// There is no line on the right, the arrow is there

	glBegin ( GL_QUADS );

	if ( highlighted || clicked ) {

		SetColour ( "PanelHighlightA" );	glVertex2i ( button->x, button->y + button->height );
		SetColour ( "PanelHighlightB" );	glVertex2i ( button->x, button->y );
		SetColour ( "PanelHighlightA" );	glVertex2i ( button->x + button->width, button->y );
		SetColour ( "PanelHighlightB" );	glVertex2i ( button->x + button->width, button->y + button->height );
		glEnd ();

		SetColour ( "PanelHighlightBorder" );

		glBegin ( GL_LINES );
			glVertex2i ( button->x + button->width, button->y + button->height - 1 );
			glVertex2i ( button->x, button->y + button->height - 1 );
			glVertex2i ( button->x, button->y + button->height - 1 );
			glVertex2i ( button->x, button->y );
			glVertex2i ( button->x, button->y );
			glVertex2i ( button->x + button->width, button->y );
		glEnd ();

	}
	else {

		SetColour ( "PanelBackgroundA" );	glVertex2i ( button->x, button->y + button->height );
		SetColour ( "PanelBackgroundB" );	glVertex2i ( button->x, button->y );
		SetColour ( "PanelBackgroundA" );	glVertex2i ( button->x + button->width, button->y );
		SetColour ( "PanelBackgroundB" );	glVertex2i ( button->x + button->width, button->y + button->height );
		glEnd ();

		SetColour ( "PanelBorder" );

		glBegin ( GL_LINES );
			glVertex2i ( button->x + button->width, button->y + button->height - 1 );
			glVertex2i ( button->x, button->y + button->height - 1 );
			glVertex2i ( button->x, button->y + button->height - 1 );
			glVertex2i ( button->x, button->y );
			glVertex2i ( button->x, button->y );
			glVertex2i ( button->x + button->width, button->y );
		glEnd ();

	}

	int xpos = button->x + button->width / 2 - GciTextWidth ( button->caption ) / 2;
	int ypos = button->y + button->height / 2 + 2;

	SetColour ( "DefaultText" );
	GciDrawText ( xpos, ypos, button->caption );

}

void DropDownMenu::BackgroundDraw ( EclButton *button, bool highlighted, bool clicked )
{

	glBegin ( GL_QUADS );
		SetColour ( "PanelBackgroundA" );	glVertex2i ( button->x, button->y + button->height );
		SetColour ( "PanelBackgroundB" );	glVertex2i ( button->x, button->y );
		SetColour ( "PanelBackgroundA" );	glVertex2i ( button->x + button->width, button->y );
		SetColour ( "PanelBackgroundB" );	glVertex2i ( button->x + button->width, button->y + button->height );
	glEnd ();

	SetColour ( "PanelBorder" );
	border_draw ( button );

}

void DropDownMenu::DropDownClick ( EclButton *button )
{

	char menuname [128];
	sscanf ( button->name, "%*s %127s", menuname );

	DropDownMenu *ddm = GetDropDownMenu ( menuname );

	if ( ddm->menuvisible )
		ddm->RemoveMenu ();
	else
		ddm->CreateMenu ();

}

void DropDownMenu::MenuOptionClick ( EclButton *button )
{

	char menuname [64];
	int index = 0;
	sscanf ( button->name, "%*s %63s %d", menuname, &index );

	DropDownMenu *ddm = GetDropDownMenu ( menuname );
	ddm->currentindex = index + ddm->topindex;

	char bname [256];
	snprintf ( bname, sizeof ( bname ), "ddmselect %s", menuname );
	EclGetButton ( bname )->SetCaption ( ddm->menuitems.get ( ddm->currentindex )->caption );

	ddm->RemoveMenu ();

	if ( ddm->menuitems.get ( ddm->currentindex )->callback )
		ddm->menuitems.get ( ddm->currentindex )->callback ( ddm->menuitems.get ( ddm->currentindex )->caption, ddm->currentindex );

	else if ( ddm->callback )
		ddm->callback ( ddm->name, ddm->currentindex );

}

void DropDownMenu::ScrollChange ( char const *scrollname, int newindex )
{

	char menuname [64];
	sscanf ( scrollname, "ddm_scrollbox_%63s", menuname );

	DropDownMenu *ddm = GetDropDownMenu ( menuname );
	ddm->topindex = newindex;
	ddm->UpdateMenu ();

}

void DropDownMenu::showMenu ()
{

	CreateInterface ();

}

void DropDownMenu::CreateInterface ()
{

	if ( interfacevisible ) return;

	char selectname [256];
	char downname [256];
	snprintf ( selectname, sizeof ( selectname ), "ddmselect %s", name );
	snprintf ( downname, sizeof ( downname ), "ddmdown %s", name );

	DropDownMenuItem *item = menuitems.get ( currentindex );

	EclRegisterButton ( x, y, width - 15, 15, item ? item->caption : "", "Make a choice from the menu", selectname );
	EclRegisterButtonCallbacks ( selectname, SelectionDraw, DropDownClick, button_click, button_highlight );

	EclRegisterButton ( x + width - 15, y, 15, 15, "v", "Make a choice from the menu", downname );
	button_assignbitmaps ( downname, "down.png", "down_h.png", "down_c.png" );
	EclRegisterButtonCallback ( downname, DropDownClick );

	interfacevisible = true;

}

void DropDownMenu::RemoveInterface ()
{

	if ( !interfacevisible ) return;

	char selectname [256];
	char downname [256];
	snprintf ( selectname, sizeof ( selectname ), "ddmselect %s", name );
	snprintf ( downname, sizeof ( downname ), "ddmdown %s", name );

	EclRemoveButton ( selectname );
	EclRemoveButton ( downname );

	RemoveMenu ();

	interfacevisible = false;

}

void DropDownMenu::UpdateInterface ()
{

	UpdateMenu ();

}

void DropDownMenu::CreateMenu ()
{

	if ( menuvisible ) return;

	char background [256];
	snprintf ( background, sizeof ( background ), "ddmbackground %s", name );

	EclRegisterButton ( x, y + 14, width - 15, height - 15, "", "", background );
	EclRegisterButtonCallbacks ( background, BackgroundDraw, NULL, NULL, NULL );

	int numitems = min ( (int) menuitems.size (), maxlistsize );

	if ( currentindex + maxlistsize > menuitems.size () )
		topindex = menuitems.size () - maxlistsize;
	else
		topindex = currentindex;

	if ( topindex < 0 )
		topindex = 0;

	for ( int i = 0; i < numitems; i++ ) {

		DropDownMenuItem *ddmi = menuitems.get ( topindex + i );
		UplinkAssert (ddmi);

		char itemname [96];
		snprintf ( itemname, sizeof ( itemname ), "ddm_item %s %d", name, i );

		EclRegisterButton ( x + 2, y + 16 + i * 16, width - 19, 15, ddmi->caption, ddmi->tooltip, itemname );
		EclRegisterButtonCallback ( itemname, MenuOptionClick );

	}

	if ( numitems < menuitems.size () ) {

		char scrollname [80];
		snprintf ( scrollname, sizeof ( scrollname ), "ddm_scrollbox_%s", name );

		ScrollBox::CreateScrollBox ( scrollname, x + width - 15, y + 14, 15, height - 15,
									 menuitems.size (), numitems, topindex, ScrollChange );

	}

	menuvisible = true;

}

void DropDownMenu::RemoveMenu ()
{

	if ( !menuvisible ) return;

	char background [256];
	snprintf ( background, sizeof ( background ), "ddmbackground %s", name );
	EclRemoveButton ( background );

	int numitems = min ( maxlistsize, (int) menuitems.size () );

	for ( int i = 0; i < numitems; i++ ) {

		char itemname [96];
		snprintf ( itemname, sizeof ( itemname ), "ddm_item %s %d", name, i );
		EclRemoveButton ( itemname );

	}

	if ( numitems < menuitems.size () ) {

		char scrollname [80];
		snprintf ( scrollname, sizeof ( scrollname ), "ddm_scrollbox_%s", name );
		ScrollBox::RemoveScrollBox ( scrollname );

	}

	menuvisible = false;
	topindex = 0;

}

void DropDownMenu::UpdateMenu ()
{

	if ( !menuvisible ) return;

	char background [256];
	snprintf ( background, sizeof ( background ), "ddmbackground %s", name );
	EclDirtyButton ( background );

	int numitems = min ( (int) menuitems.size (), maxlistsize );

	for ( int i = 0; i < numitems; i++ ) {

		char itemname [96];
		snprintf ( itemname, sizeof ( itemname ), "ddm_item %s %d", name, i );
		EclGetButton ( itemname )->SetCaption ( menuitems.get ( topindex + i )->caption );

	}

}

DropDownMenu *DropDownMenu::CreateDropDownMenu ( char const *name, int x, int y, int width, int currentindex )
{

	DropDownMenu *ddm = new DropDownMenu ();
	ddm->SetName ( name );
	ddm->SetDimensions ( x, y, width );
	ddm->SetCurrentIndex ( currentindex );

	dropdownmenus.insert_back ( ddm );

	return ddm;

}

DropDownMenu *DropDownMenu::GetDropDownMenu ( char const *name )
{

	for ( int i = dropdownmenus.size () - 1; i >= 0; i-- ) {

		DropDownMenu *ddm = dropdownmenus.get ( i );

		if ( strcmp ( ddm->name, name ) == 0 )
			return ddm;

	}

	return NULL;

}

void DropDownMenu::RemoveDropDownMenu ( char const *name )
{

	for ( int i = dropdownmenus.size () - 1; i >= 0; i-- ) {

		DropDownMenu *ddm = dropdownmenus.get ( i );

		if ( strcmp ( ddm->name, name ) == 0 ) {

			ddm->RemoveInterface ();
			delete ddm;
			dropdownmenus.remove ( i );
			return;

		}

	}

}

void DropDownMenu::UpdateDropDownMenu ( char const *name )
{

	GetDropDownMenu ( name )->UpdateMenu ();

}

void DropDownMenu::hideUnclicked ( int x, int y )
{

	for ( int i = dropdownmenus.size () - 1; i >= 0; i-- ) {

		DropDownMenu *ddm = dropdownmenus.get ( i );
		UplinkAssert (ddm);

		if ( x < ddm->x || x > ddm->x + ddm->width ||
			 y < ddm->y || y > ddm->y + ddm->height )
			ddm->RemoveMenu ();

	}

}
