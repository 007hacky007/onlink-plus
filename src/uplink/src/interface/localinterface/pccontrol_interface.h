#ifndef _included_pccontrolinterface_h
#define _included_pccontrolinterface_h

/*

	PC Control: the computers on which the player has left something,
	backdoors and packet sniffers

  */

#include "interface/localinterface/rows_interface.h"

class Computer;

// ============================================================================


class PcControlInterface : public RowsInterface
{

protected:

	std::vector <std::string> addresses;			// One for each row

protected:

	void Add ( Computer const *comp, std::string const &details );
	void Read ();
	void Click ( int index, char const *buttonname );

public:

	PcControlInterface ();

	int ScreenID () const;

};

#endif
