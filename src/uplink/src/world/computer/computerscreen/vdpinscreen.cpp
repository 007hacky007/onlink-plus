
#include "app/serialise.h"

#include "world/computer/computerscreen/vdpinscreen.h"

#include "mmgr.h"


VdpinScreen::VdpinScreen ()
{

	difficulty = 1;

}

VdpinScreen::~VdpinScreen ()
{
}

void VdpinScreen::SetDifficulty ( int newdifficulty )
{

	difficulty = newdifficulty;

}

int VdpinScreen::GetOBJECTID () const
{

	return OID_VDPINSCREEN;

}
