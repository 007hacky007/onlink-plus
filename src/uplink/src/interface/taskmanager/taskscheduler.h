
/*

  Task Scheduler

	Gives nearly all of the processor to the program that was started last.
	When that one ends, version 2 goes on with another one, and version 1
	shares equally.  Whatever the player sets by hand stays.

	Its window shows the processor as a field of cells, every program has
	as many of them as it has of the time.  A wave runs over the field when
	a program begins or ends

  */

#ifndef _included_taskscheduler_h
#define _included_taskscheduler_h

#include <string>
#include <vector>

#include "interface/taskmanager/windowtask.h"


class TaskScheduler : public WindowTask
{

protected:

	enum { STEADY, BEGUN, ENDED };

	struct Program
	{
		int pid;
		std::string name;
		float share;								// As it is shown, it follows the real one
		int colour;
		bool gone;
	};

	std::vector <Program> programs;					// In the order of the field
	int nextcolour;
	bool looked;									// Those that ran before do not count as new

	int chosen;										// PID of the program that gets nearly everything, -1 = none
	double given;									// What it got.  Something else = the player has changed it
	bool byhand;

	int wave;
	int wavetime;
	float wavefrom;									// Column of the field
	std::string event;
	int lastlook;

protected:

	void CreateParts ();

	void Look ();
	void Choose ( int pid );
	void Share ();									// Equally
	void Restore ();								// The sum is 1 again, in the same proportions
	int NextOne () const;
	void Wave ( int kind, size_t which, char const *what );
	std::string Text () const;

	static bool NeedsTime ( char const *name );		// Some programs only have to be there
	static void FieldDraw ( EclButton *button, bool highlighted, bool clicked );

public:

	TaskScheduler ();

	static void Update ();							// In every frame, for the one that runs
	static bool Replace ( float version );			// False = this or a newer one runs already

};


#endif
