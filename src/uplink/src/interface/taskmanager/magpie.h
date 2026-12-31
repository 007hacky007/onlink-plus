/*

  Magpie

	Copies all files of a server, one after the other, as fast as the best
	File Copier.  It stops when the memory of the gateway is full

  */

#ifndef _included_magpie_h
#define _included_magpie_h

#include "interface/taskmanager/windowtask.h"

class Data;
class DataBank;


class Magpie : public WindowTask
{

protected:

	DataBank *source;								// NULL = it does nothing
	size_t index;									// Of the file that comes next
	int bounceid;
	int copied;

protected:

	void CreateParts ();
	void Stop ( char const *text );
	bool Next ();									// Goes to the next file worth copying, false = that was all

public:

	Magpie ();

	void SetTarget ( UplinkObject *uo, char const *uos, int uoi );	// Any file on the server
	void Tick ( int n );

};


#endif
