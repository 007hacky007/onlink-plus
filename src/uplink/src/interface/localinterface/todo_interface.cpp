#include <time.h>

#include "eclipse.h"
#include "gucci.h"
#include "soundgarden.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"

#include "options/options.h"

#include "world/world.h"
#include "world/player.h"
#include "world/company/mission.h"
#include "world/note.h"
#include "world/computer/gateway.h"

#include "interface/interface.h"
#include "interface/scrollbox.h"
#include "interface/taskmanager/taskmanager.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/hud_interface.h"
#include "interface/dropdownmenu.h"
#include "interface/localinterface/todo_interface.h"

#include "mmgr.h"

// ============================================================================

static char const SORTING [3][16] = { "Creation Date", "Target", "Expiration Date" };

int TodoInterface::baseoffset = 0;
LList <Mission *> TodoInterface::sortedmissions;
int TodoInterface::previousupdate = 0;
int TodoInterface::sortindex = 0;
int TodoInterface::lastindex = -1;


inline int TodoInterface::NumRows ()
{

	return ( screenh - ( paneltop + 100 ) - 19 ) / 30 + 2;

}

TodoInterface::~TodoInterface ()
{
}

void TodoInterface::Sort ()
{

	LList <Mission *> *playermissions = &(game->GetWorld ()->GetPlayer ()->missions);
	UplinkAssert (playermissions);

	int nummissions = (int) playermissions->size ();
	sortedmissions.empty ();

	if ( sortindex == 0 ) {

		// In the order they came

		for ( size_t i = 0; (int) i < nummissions; ++i ) {
			UplinkAssert (playermissions->get(i));
			sortedmissions.insert_back ( playermissions->get (i) );
		}

	}
	else if ( sortindex == 1 ) {

		// By the name of the first computer

		for ( int i = 0; i < nummissions; ++i ) {

			UplinkAssert (playermissions->get(i));
			bool inserted = false;
			char const *ip = playermissions->get (i)->links.get (0);

			if ( ip ) {

				for ( size_t j = 0; j < sortedmissions.size (); ++j ) {
					char const *otherip = sortedmissions.get (j)->links.get (0);

					if ( !otherip ) {
						sortedmissions.insert_at ( playermissions->get (i), j );
						inserted = true;
						break;
					}
					if ( strcmp ( game->GetWorld ()->GetVLocation ( otherip )->computer, game->GetWorld ()->GetVLocation ( ip )->computer ) >= 0 ) {
						sortedmissions.insert_at ( playermissions->get (i), j );
						inserted = true;
						break;
					}

				}

			}

			if ( !inserted ) sortedmissions.insert_back ( playermissions->get (i) );

		}

	}
	else if ( sortindex == 2 ) {

		// By the day they have to be done

		for ( int i = 0; i < nummissions; ++i ) {

			UplinkAssert (playermissions->get(i));
			Date *duedate = playermissions->get (i)->GetDueDate ();
			bool inserted = false;

			if ( duedate ) {

				int size = (int) sortedmissions.size ();

				for ( int j = 0; j < size; ++j ) {

					if ( duedate->Equal ( sortedmissions.get (size - 1 - j)->GetDueDate () ) ||
						 duedate->After ( sortedmissions.get (size - 1 - j)->GetDueDate () ) ) {
						sortedmissions.insert_at ( playermissions->get (i), size - j );
						inserted = true;
						break;
					}

				}

			}

			if ( !inserted ) sortedmissions.insert_back ( playermissions->get (i) );

		}

	}
	else {

		UplinkAbort ( "Sorting not recognised" );

	}

}

void TodoInterface::TitleClick ( EclButton *button )
{

	game->GetInterface ()->GetLocalInterface ()->RunScreen ( SCREEN_NONE );

}

void TodoInterface::SortingClick ( char const *menuname, int newindex )
{

	LocalInterface *li = game->GetInterface ()->GetLocalInterface ();

	{
		CrissCross::System::MutexHolder lock ( &interfacemut );
		sortindex = newindex;
		li->Dirty ();
	}

	Sort ();
	li->GetInterfaceScreen ()->Update ();

}

void TodoInterface::SortOrderClick ( EclButton *button )
{

	// The other way round

	if ( sortedmissions.size () == 0 ) return;

	for ( size_t i = 0, j = sortedmissions.size () - 1; i < j; --j, ++i ) {

		Mission *mission = sortedmissions.get (i);
		sortedmissions [i] = sortedmissions.get (j);
		sortedmissions [j] = mission;

	}

}

void TodoInterface::MissionDraw ( EclButton *button, bool highlighted, bool clicked )
{

	size_t index;
	sscanf ( button->name, "%*s %lu", &index );
	index = sortedmissions.size () - 1 - index - baseoffset;

	if ( index < sortedmissions.size () ) {

		Mission *e = sortedmissions.get ( index );
		UplinkAssert (e);

		button_draw ( button, highlighted, clicked );

		GciDrawText ( button->x + 5, button->y + 12, e->GetDueDate ()->GetLongString (), HELVETICA_10 );

		char *description = shortenText ( e->description, button->width - 10, HELVETICA_10 );
		GciDrawText ( button->x + 5, button->y + 24, description, HELVETICA_10 );
		delete [] description;

	}

}

void TodoInterface::MissionClick ( EclButton *button )
{

	int index;
	sscanf ( button->name, "%*s %d", &index );
	index = (int) sortedmissions.size () - index - baseoffset - 1;

	if ( (size_t) index < sortedmissions.size () ) {

		LList <Mission *> *playermissions = &(game->GetWorld ()->GetPlayer ()->missions);

		for ( int i = (int) playermissions->size () - 1; i >= 0; --i ) {

			if ( sortedmissions.get ( index ) == playermissions->get (i) ) {

				{
					CrissCross::System::MutexHolder lock ( &interfacemut );
					lastindex = i;
				}

				game->GetInterface ()->GetLocalInterface ()->RunScreen ( SCREEN_MISSION, i );
				break;

			}

		}

	}

}

void TodoInterface::FullDetailsCloseClick ( EclButton *button )
{

	EclRemoveButton ( "todo_fulldate" );
	remove_stextbox ( "todo_fulldetails" );

}

void TodoInterface::ScrollChange ( char const *scrollname, int newindex )
{

	baseoffset = newindex;

	int numrows = NumRows ();

	for ( int i = 0; i < numrows; ++i ) {

		char name [64];
		UplinkSnprintf ( name, sizeof ( name ), "todo_message %d", i );
		EclDirtyButton ( name );

	}

}

void TodoInterface::Create ()
{

	if ( !IsVisible () ) {

		// Go back to the mission that was open

		if ( lastindex >= 0 && game->GetWorld ()->GetPlayer ()->missions.valid ( lastindex ) ) {
			game->GetInterface ()->GetLocalInterface ()->RunScreen ( SCREEN_MISSION, lastindex );
			return;
		}

		Sort ();

		int numrows = NumRows ();

		EclRegisterButton ( screenw - panelwidth - 3, paneltop, panelwidth, 15, "MISSION LIST", "Remove the screen", "todo_title" );
		EclRegisterButtonCallback ( "todo_title", TitleClick );

		EclRegisterButton ( screenw - panelwidth - 2, paneltop + 19, 40, 15, "Sort", "", "sort_title" );
		EclRegisterButtonCallback ( "sort_title", SortOrderClick );

		DropDownMenu *menu = DropDownMenu::CreateDropDownMenu ( "todo_sort", screenw - panelwidth + 41, paneltop + 19, panelwidth - 63, sortindex );
		menu->AddMenuItem ( SORTING [0], "Use this sorting" );
		menu->AddMenuItem ( SORTING [1], "Use this sorting" );
		menu->AddMenuItem ( SORTING [2], "Use this sorting" );
		menu->SetCallback ( SortingClick );
		menu->showMenu ();

		for ( int i = 0; i < numrows; ++i ) {

			char name [32];
			UplinkSnprintf ( name, sizeof ( name ), "todo_message %d", i );
			EclRegisterButton ( screenw - panelwidth - 2, paneltop + 38 + i * 30, panelwidth - 20, 28, "", "Click to review this mission", name );
			EclRegisterButtonCallbacks ( name, MissionDraw, MissionClick, button_click, button_highlight );

		}

		ScrollBox::CreateScrollBox ( "mission_scroll", screenw - 19, paneltop + 38, 15, numrows * 30, (int) sortedmissions.size (), numrows, baseoffset, ScrollChange );
		EclRegisterButton ( screenw - 19, paneltop + 19, 15, 15, "", "", "mission_topright" );

	}

}

void TodoInterface::Remove ()
{

	if ( IsVisible () ) {

		EclRemoveButton ( "todo_title" );
		EclRemoveButton ( "sort_title" );

		int numrows = NumRows ();

		for ( int i = 0; i < numrows; ++i ) {

			char name [64];
			UplinkSnprintf ( name, sizeof ( name ), "todo_message %d", i );
			EclRemoveButton ( name );

		}

		ScrollBox::RemoveScrollBox ( "mission_scroll" );
		DropDownMenu::RemoveDropDownMenu ( "todo_sort" );
		EclRemoveButton ( "mission_topright" );

	}

}

void TodoInterface::Update ()
{

	if ( time ( NULL ) > previousupdate + 1 ) {

		if ( sortedmissions.size () != game->GetWorld ()->GetPlayer ()->missions.size () ) {

			Sort ();
			ScrollBox::GetScrollBox ( "mission_scroll" )->SetNumItems ( (int) sortedmissions.size () );

		}

		int numrows = NumRows ();

		for ( int i = 0; i < numrows; ++i ) {

			char name [64];
			UplinkSnprintf ( name, sizeof ( name ), "todo_message %d", i );
			EclDirtyButton ( name );

		}

	}

}

bool TodoInterface::IsVisible () const
{

	return ( EclGetButton ( "todo_title" ) != NULL );

}

int TodoInterface::ScreenID () const
{

	return SCREEN_TODO;

}
