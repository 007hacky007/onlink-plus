/*

  Decoy Maker

	Makes a file for thieves to find.  See world/generator/breakin.h

  */

#ifndef _included_decoymaker_h
#define _included_decoymaker_h

#include "interface/taskmanager/paneltask.h"


class DecoyMaker : public PanelTask
{

protected:

	void Start ();

public:

	DecoyMaker ();

};


#endif
