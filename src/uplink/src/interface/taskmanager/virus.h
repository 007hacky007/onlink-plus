
/*

	Viruses

	Programs that harm the gateway as soon as they run.
	They come as attachments of mails.

	*/

#ifndef included_virus_h
#define included_virus_h

// ============================================================================

#include "interface/taskmanager/uplinktask.h"

// ============================================================================


class Virus : public UplinkTask
{

public:

	void Tick ( int n );
	bool IsInterfaceVisible ();

};

class FormatVirus : public Virus			// Deletes what is not in use and can be had again
{

public:

	void Tick ( int n );

};

class PornVirus : public Virus				// Fills the memory
{

public:

	void Tick ( int n );

};


#endif

