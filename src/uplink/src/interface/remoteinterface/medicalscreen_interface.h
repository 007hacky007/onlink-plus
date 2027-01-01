
/*

  Medical record

	Searches for a patient and shows what the Global Medical Database knows

  */

#ifndef _included_medicalscreeninterface_h
#define _included_medicalscreeninterface_h

#include <string>

#include "interface/remoteinterface/remoteinterfacescreen.h"

class ComputerScreen;
class GenericScreen;
class MedicalRecord;


class MedicalScreenInterface : public RemoteInterfaceScreen
{

protected:

	std::string wanted;							// In small letters, empty when the search is over
	int recordindex;							// The record on the screen, or -1
	int lastupdate;

protected:

	static void ValueDraw ( EclButton *button, bool highlighted, bool clicked );
	static void CommitClick ( EclButton *button );
	static void RetinaClick ( EclButton *button );
	static void CloseClick ( EclButton *button );

	MedicalRecord *GetShown () const;
	void ShowRecord ();
	void Commit ();

public:

	MedicalScreenInterface ();

	void SetSearchName ( char const *newname );

	void Create ( ComputerScreen *newcs );
	void Remove ();
	void Update ();
	bool IsVisible ();							// Not const, so the game never asks it

	bool EscapeKeyPressed ();

	int ScreenID () const;
	int *ShownRecord () { return &recordindex; }

	GenericScreen *GetComputerScreen () const;

};


#endif
