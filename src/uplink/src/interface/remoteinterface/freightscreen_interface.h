
/*

  Freight screen interface

	Shows a consignment of the International Freight Database.
	Who has logged in can change it

  */

#ifndef _included_freightscreeninterface_h
#define _included_freightscreeninterface_h

#include <string>

#include "world/computer/computerscreen/genericscreen.h"

#include "interface/remoteinterface/remoteinterfacescreen.h"


class FreightScreenInterface : public RemoteInterfaceScreen
{

protected:

	std::string number;							// Of the consignment that is shown, can be empty
	std::string wanted;							// Still searching, in small letters
	int recordindex;							// Where the search is
	int lastupdate;

protected:

	void ShowRecord ();
	void Commit ();

	static void ValueDraw ( EclButton *button, bool highlighted, bool clicked );
	static void CommitClick ( EclButton *button );
	static void CloseClick ( EclButton *button );

public:

	FreightScreenInterface ();

	void SetSearchNumber ( char const *newnumber );

	bool EscapeKeyPressed ();

	void Create ( ComputerScreen *newcs );
	void Remove ();
	void Update ();
	bool IsVisible ();

	int  ScreenID () const;

	GenericScreen *GetComputerScreen () const;

};


#endif
