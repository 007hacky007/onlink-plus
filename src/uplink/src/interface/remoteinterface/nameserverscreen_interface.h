
/*

  Name server

	Looks up computers by a part of their name or address, shows one of the
	records that fit, and lets an administrator change it

  */

#ifndef _included_nameserverinterface_h
#define _included_nameserverinterface_h

#include <string>
#include <vector>

#include "interface/remoteinterface/remoteinterfacescreen.h"

class ComputerScreen;
class GenericScreen;
class DNSRecord;


class NameServerScreenInterface : public RemoteInterfaceScreen
{

protected:

	std::string wanted;							// In small letters
	std::vector <int> matches;					// Indexes into the record bank
	size_t shown;								// Which of the matches is on the screen

protected:

	static NameServerScreenInterface *Current ();

	static void ValueDraw ( EclButton *button, bool highlighted, bool clicked );
	static void CountDraw ( EclButton *button, bool highlighted, bool clicked );

	static void BrowseClick ( EclButton *button );
	static void LinkClick ( EclButton *button );
	static void SaveClick ( EclButton *button );
	static void BackClick ( EclButton *button );

	DNSRecord *GetShown () const;				// NULL when nothing fits
	void Look ();								// Fills matches
	void ShowRecord ();
	void Save ();
	void AddLink ();

	bool MayChange () const;

public:

	NameServerScreenInterface ();
	~NameServerScreenInterface ();

	void SetSearchName ( char const *newname );

	void Create ( ComputerScreen *newcs );
	void Remove ();
	bool IsVisible ();							// Not const, so the game never asks it

	bool EscapeKeyPressed ();

	int ScreenID () const;

	GenericScreen *GetComputerScreen () const;

};


#endif
