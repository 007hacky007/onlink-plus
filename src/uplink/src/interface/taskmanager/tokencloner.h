
/*

  Token Cloner

	Listens to the codes of a token lock until it can work out the next one.
	That takes time, not a fast processor

  */

#ifndef _included_tokencloner_h
#define _included_tokencloner_h

#include <string>

#include "interface/taskmanager/windowtask.h"

class TokenScreenInterface;


class TokenCloner : public WindowTask
{

protected:

	std::string ip;									// The lock it listens to, empty when there is none
	long long step;									// The code that is shown at the moment
	std::vector <std::string> codes;				// Heard since it was started
	int lastupdate;

protected:

	void CreateParts ();

	TokenScreenInterface *Lock () const;			// NULL when the player looks at something else
	void ShowCodes ();
	void Finish ();

	static void UseClick ( EclButton *button );

public:

	TokenCloner ();

	void SetTarget ( UplinkObject *uo, char const *uos, int uoi );
	void Tick ( int n );

	void UseNow ();									// With one code less it fits half of the time

};


#endif
