/*

  Nagi story

	The second act of the first side story.  It goes on
	where the first act stops, with the three files of Nagi at Uplink.  The player builds
	the library, hears from it, and gives a log to one of two sides

  */

#ifndef _included_nagistory_h
#define _included_nagistory_h

#include "world/date.h"

class DataFormat;
class Message;


class NagiStory
{

protected:

	enum { ASLEEP, SOON, BUILD, KERNEL, SEARCH, CHOICE, UPLINKHASIT, MARIEHASIT, OVER };

	int scene;
	bool offered;								// Uplink has asked for the log
	bool helps;									// Marie has got the log
	Date next;									// Of the next step

protected:

	void Begin ( int newscene, int days );

	void SendCompiler ();
	void SendLostFiles ();
	void SendLog ();
	void GiveToUplink ();
	void GiveToMarie ();

public:

	NagiStory ();

	void Update ( bool filesreceived );			// All three files are at Uplink
	bool CanBuild () const;						// The library works only once
	void Built ();
	void KernelSpeaks ();						// Some days after the library was built
	bool PlayerWrites ( Message *message );		// True if this was a part of the story

	bool HelpsPlayer () const;					// It holds up every trace

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;

	// For the checks of the test build
	void Hurry ();
	int GetScene () const { return scene; }

};


#endif
