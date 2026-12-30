/*

  The version of this mod

  */

#ifndef _included_version_h
#define _included_version_h

namespace Reconnected
{
	namespace Version
	{

		char const *Name ();									// Name and version
		char const *Subtitle ();								// The same below the logo of Uplink
		char const *Kind ();									// What this is, for the menu

		char const *Format ();									// Of options and saved games. It stays when the version changes

	}
}

#endif
