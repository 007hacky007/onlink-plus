/*

  News Edit Screen Interface

	The page of the International News Database where the editor on duty
	withdraws stories, changes the names in them, and submits new ones

  */

#ifndef _included_newseditscreeninterface_h
#define _included_newseditscreeninterface_h

#include <string>

#include "world/computer/computerscreen/genericscreen.h"

#include "interface/remoteinterface/remoteinterfacescreen.h"

class Computer;
class Data;
class News;


class NewsEditScreenInterface : public RemoteInterfaceScreen
{

protected:

	int offset;									// Of the list
	std::string headline, stamp;				// Of the chosen story, empty = none
	int shownnews, shownfiles;					// Of the last look

protected:

	static NewsEditScreenInterface *Shown ();

	News *Chosen () const;						// NULL when it has left the news meanwhile
	Data *File ( int number ) const;			// Story in the memory of the gateway

	void Choose ( News const *story );
	bool Allowed ( bool upload );				// Tells the player if a lock is still running
	News *Editable ();							// The chosen one, or NULL and tells the player why not
	void Done ( char const *action );			// Writes the log
	void ShowFiles ();

	static void StoryDraw ( EclButton *button, bool highlighted, bool clicked );
	static void ValueDraw ( EclButton *button, bool highlighted, bool clicked );
	static void StoryClick ( EclButton *button );
	static void WithdrawClick ( EclButton *button );
	static void ChangeClick ( EclButton *button );
	static void SubmitClick ( EclButton *button );
	static void CloseClick ( EclButton *button );
	static void ScrollChange ( char const *scrollname, int newvalue );

public:

	NewsEditScreenInterface ();

	bool EscapeKeyPressed ();

	void Create ( ComputerScreen *newcs );
	void Remove ();
	void Update ();
	bool IsVisible ();

	int  ScreenID () const;

	GenericScreen *GetComputerScreen () const;

};


#endif

