
#include "app/serialise.h"

#include "world/computer/computerscreen/vsecscreen.h"

#include "mmgr.h"


VsecScreen::VsecScreen ()
{

	difficulty = 1;
	type = 1;

}

VsecScreen::~VsecScreen ()
{
}

void VsecScreen::SetDifficulty ( int newdifficulty, int newtype )
{

	difficulty = newdifficulty;
	type = newtype;

}

int VsecScreen::GetOBJECTID () const
{

	return OID_VSECSCREEN;

}
