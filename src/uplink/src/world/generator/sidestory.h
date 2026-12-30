
/*

  Side story: Second Opinion

	A new drug, a doctor who does not believe what is written about it, and two
	employers of whom only one can win.  Told by news, mails and missions.

	It never depends on the main plot, only waits while that is at its worst.
	Worlds from before do not have its companies, so nothing happens there

  */

#ifndef _included_sidestory_h
#define _included_sidestory_h

#include "world/date.h"
#include "world/person.h"

class DataFormat;
class Message;
class Mission;


#define STORYCOMPANY_DRUGS			"Vitacore"
#define STORYCOMPANY_CLINIC			"Open Clinic"
#define STORYCOMPANY_AUTHORITY		"Drug Licensing Authority"


class SideStory
{

public:

	enum { ASLEEP, OPENING, OFFERED, RAWDATA, RAWDATADONE, PATIENT, PATIENTDONE, CHOICE,
		   MIDDLE, MIDDLEDONE, LAST, LASTDONE, EPILOGUE, OVER };
	enum { NOBODY, DOCTOR, COMPANY };

protected:

	int scene;
	int side;									// Whom the player has chosen
	Date next;									// When the scene goes on by itself
	char doctor [SIZE_PERSON_NAME];
	char patient [SIZE_PERSON_NAME];

protected:

	void Begin ( int newscene, int days );		// The scene, and how long it lasts
	void Lose ();								// A mission was given back or is overdue

	void RunOpening ();
	void RunPatient ();
	void RunChoice ();
	void RunLast ();
	void RunEnd ();
	void RunEpilogue ();

	void GiveRawData ();
	void GiveMiddle ();

public:

	SideStory ();

	static void Initialise ();					// Creates its companies
	static bool IsStoryCompany ( char const *name );

	void Update ( bool quiet );					// quiet = the main plot leaves room for it
	bool PlayerWrites ( Message *message );		// True when it answered one of the offers
	void MissionCompleted ( Mission const *mission );

	Mission *GetMission () const;				// The one that the player has now, or NULL
	int GetScene () const { return scene; }
	int GetSide () const { return side; }
	void Hurry ();								// The next scene comes now

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;

};


#endif
