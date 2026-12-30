/*

  Release Software Event

	Uplink starts to sell a new version of a disabler or bypasser,
	some time after a company improved its security.

  */

#ifndef _included_releasesoftwareevent_h
#define _included_releasesoftwareevent_h

// ============================================================================

#include "world/scheduler/uplinkevent.h"

// ============================================================================


class ReleaseSoftwareEvent : public UplinkEvent
{

protected:

	int TYPE;									// Of the security system
	float version;
	bool bypasser;								// Or a disabler

public:

	ReleaseSoftwareEvent ();
	~ReleaseSoftwareEvent ();

	void SetDetails ( int newtype, float newversion, bool newbypasser );

	void Run ();

	// Common functions

	void Load ( DataFormat *data );
	DataFormat *Save ( bool &children, bool &removed );

	int   GetOBJECTID () const;

};


#endif
