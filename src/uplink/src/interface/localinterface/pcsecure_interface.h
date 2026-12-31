#ifndef _included_pcsecureinterface_h
#define _included_pcsecureinterface_h

/*

	PC Secure: who is connected to the player's own gateway, the parts that
	protect it, and the files in the vault

  */

#include "interface/localinterface/rows_interface.h"

class DataBank;

// ============================================================================


class PcSecureInterface : public RowsInterface
{

protected:

	std::vector <size_t> files;						// One for each row, its place in the memory

protected:

	static DataBank &Memory ();
	static void CutClick       ( EclButton *button );
	static void FirewallClick  ( EclButton *button );
	static void TraceBackClick ( EclButton *button );

	int Above () const;
	void Read ();
	void Click ( int index, char const *buttonname );

	void AddPart ( char const *part, int y, char const *tooltip, void (*click) ( EclButton *button ) );
	void SetText ( char const *part, std::string const &text );
	void ShowParts ();

public:

	PcSecureInterface ();

	void Create ();
	void Remove ();
	void Update ();
	int ScreenID () const;

};

#endif
