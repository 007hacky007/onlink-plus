#ifndef _included_relationsinterface_h
#define _included_relationsinterface_h

/*

	Relations: the companies that have an opinion of the player, the best first

  */

#include "interface/localinterface/rows_interface.h"

// ============================================================================


class RelationsInterface : public RowsInterface
{

protected:

	void Read ();
	void Click ( int index, char const *buttonname );

public:

	RelationsInterface ();

	int ScreenID () const;

};

#endif
