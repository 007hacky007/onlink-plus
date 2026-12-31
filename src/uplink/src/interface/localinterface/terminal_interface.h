#ifndef _included_terminalinterface_h
#define _included_terminalinterface_h

/*

	Terminal Server: all gateways of the player with their memory, tasks and
	visitors, and the files of one of them.  A file moves with a click on it
	and one on another gateway

  */

#include "interface/localinterface/rows_interface.h"

class Gateway;

// ============================================================================


class TerminalInterface : public RowsInterface
{

protected:

	int shown;										// How many gateways have a place on the panel
	int source;										// Whose files are listed
	int chosen;										// The file that moves with the next click, -1 = none
	std::vector <int> files;						// One for each row, its place in the memory

protected:

	static void GatewayClick ( EclButton *button );

	int Above () const;
	void Read ();
	void Click ( int index, char const *buttonname );
	void ClickGateway ( int number );

	static std::string Tasks ( Gateway const *gateway );
	void SetText ( std::string const &name, std::string const &text );
	void ShowGateways ();

public:

	TerminalInterface ();

	void Create ();
	void Remove ();
	void Update ();
	int ScreenID () const;

};

#endif
