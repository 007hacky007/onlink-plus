/*

  Mimic

	Writes the name of another company into a log.  Whoever finds the log
	blames that company for the visit, and the player for nothing.  Only the
	log of the connection counts, it is the one that looks suspicious

  */

#ifndef _included_mimic_h
#define _included_mimic_h

#include <string>

#include "interface/taskmanager/windowtask.h"

class AccessLog;
class LogBank;


class Mimic : public WindowTask
{

protected:

	LogBank *source;								// NULL = no log is chosen
	int sourceindex;
	std::string victim;
	std::string scapegoat;							// Fits the typed text, empty = nobody does
	std::string typed;
	int bounceid;
	bool marking;

protected:

	void CreateParts ();
	void Stop ( char const *text );
	void Choose ();									// Who fits the text

	static void MarkClick ( EclButton *button );

public:

	Mimic ();

	static bool Blamed ( AccessLog const *log, std::string &company );		// Only while that company exists

	void SetTarget ( UplinkObject *uo, char const *uos, int uoi );
	void Tick ( int n );

};


#endif
