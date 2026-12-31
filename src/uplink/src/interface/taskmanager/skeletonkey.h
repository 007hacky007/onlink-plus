/*

  Skeleton Key

	Opens the lock on the screen at once, whatever kind it is.  It breaks
	after some uses, which all copies share

  */

#ifndef _included_skeletonkey_h
#define _included_skeletonkey_h

#include "interface/taskmanager/paneltask.h"

class ComputerScreen;


class SkeletonKey : public PanelTask
{

protected:

	void Start ();

	static bool IsLock ( ComputerScreen *screen );

public:

	SkeletonKey ();

	void Tick ( int n );

};


#endif
