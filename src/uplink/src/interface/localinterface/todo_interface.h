#ifndef _included_todointerface_h
#define _included_todointerface_h

/*

	List of the missions the player still has to do

  */

#include "tosser.h"

#include "interface/localinterface/localinterfacescreen.h"

class Mission;

// ============================================================================


class TodoInterface : public LocalInterfaceScreen
{

protected:

	static LList <Mission *> sortedmissions;
	static int previousupdate;
	static int baseoffset;					// First row that is visible

public:

	static int sortindex;					// How the list is sorted
	static int lastindex;					// Mission it shows, -1 = none

protected:

	static int NumRows ();					// That fit on the screen

	static void TitleClick     ( EclButton *button );
	static void SortOrderClick ( EclButton *button );
	static void SortingClick   ( char const *menuname, int newindex );
	static void ScrollChange   ( char const *scrollname, int newindex );

	static void MissionDraw  ( EclButton *button, bool highlighted, bool clicked );
	static void MissionClick ( EclButton *button );
	static void FullDetailsCloseClick ( EclButton *button );

	static void Sort ();

public:

	~TodoInterface ();

	void Create ();
	void Remove ();
	void Update ();
	bool IsVisible () const;

	int ScreenID () const;

};

#endif
