
/*

  Tokens

	The codes of token locks, and how many of each lock the player has heard.
	The code of a lock follows from its address and the time

  */

#ifndef _included_tokens_h
#define _included_tokens_h

#include <string>
#include <vector>

#include <crisscross/mutex.h>

#include "world/date.h"

class DataFormat;


class Tokens
{

protected:

	struct Entry
	{
		std::string ip;
		int count;
		Date last;								// When the last one was heard
	};

	std::vector <Entry> entries;
	mutable CrissCross::System::Mutex m;			// The list is saved by another thread

public:

	static int CodesNeeded ( float version );
	static long long Step ( Date const *date );					// Goes up with every new code
	static std::string CodeAt ( char const *ip, long long step );	// Six digits

	int Heard ( char const *ip ) const;							// 0 when it was too long ago
	void Hear ( char const *ip );								// The code that is shown now, counted once
	void Forget ( char const *ip );

	void Load ( DataFormat *data );
	void Save ( DataFormat *data ) const;

};


#endif
