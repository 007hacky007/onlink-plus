
/*

  Reads the mail that is kept on a mail server.

  */

#ifndef _included_mailscreeninterface_h
#define _included_mailscreeninterface_h

#include "interface/remoteinterface/remoteinterfacescreen.h"

class GenericScreen;
class Message;
class Person;


class MailScreenInterface : public RemoteInterfaceScreen
{

protected:

	Person *owner;								// Whose mail this is
	size_t nummessages;							// On screen
	size_t baseoffset;
	size_t currentmessage;

protected:

	static void MailDraw ( EclButton *button, bool highlighted, bool clicked );

	static void BackClick ( EclButton *button );
	static void MailClick ( EclButton *button );
	static void DeleteMailClick ( EclButton *button );

	static void ScrollChange ( char const *scrollname, int newindex );

	static void UpdateMailDisplay ( Message *message );

public:

	MailScreenInterface ();
	~MailScreenInterface ();

	void Create ();
	void Create ( ComputerScreen *newcs );
	void Remove ();
	void Update ();
	bool IsVisible () const;

	int ScreenID () const;

	GenericScreen *GetComputerScreen ();

};


#endif
