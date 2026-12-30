
/*

  Contracts

	An employer who was content writes to the player and offers several jobs
	against the same rival, one after the other, with a bonus at the end.

	The mission of a part says in completionE where it belongs, and the mail of
	the offer waits in the inbox, so a saved game needs nothing more

  */

#ifndef _included_contracts_h
#define _included_contracts_h

class Company;
class Message;
class Mission;


class ContractGenerator
{

public:

	static bool MakeOffer ( Company *employer );					// By mail. False when none is possible now

	static bool PlayerWrites ( Message *message );					// True when it accepted an offer
	static void MissionCompleted ( Mission const *mission );		// By the player. Goes on with a contract, or thinks about one

	static bool IsPart ( Mission const *mission, int &part, int &parts, int &bonus, char *rival, unsigned int size );

};


#endif
