#include "app/serialise.h"

#include "world/computer/computerscreen/sanctumscreen.h"

#include "mmgr.h"


SanctumScreen::SanctumScreen ()
{

	difficulty = 1;

}

SanctumScreen::~SanctumScreen ()
{
}

void SanctumScreen::SetDifficulty ( int newdifficulty )
{

	difficulty = newdifficulty;

}

int SanctumScreen::GetOBJECTID () const
{

	return OID_SANCTUMSCREEN;

}
