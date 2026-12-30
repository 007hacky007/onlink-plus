
/*

	The five programs for the source of programs

	The Library Compiler makes a library of three files of source: core,
	spec and data. The others work on the files of world/generator/sources.h.

	*/

#ifndef included_compiler_h
#define included_compiler_h

// ============================================================================

#include "interface/taskmanager/uplinktask.h"

#define COMPILER_LIBRARY		1
#define COMPILER_DEPENDENCY		2
#define COMPILER_CPP			3
#define COMPILER_LINKER			4
#define COMPILER_PATCH			5

#define COMPILER_WAITING		0
#define COMPILER_CHECKING		1
#define COMPILER_WORKING		2
#define COMPILER_DONE			3

class Data;
class DataBank;

// ============================================================================


class Compiler : public UplinkTask
{

protected:

	DataBank *source;							// Where the file was clicked
	int index;									// Its place there
	bool remote;								// Not on the player's gateway
	int TYPE;									// Which of the five

	char const *Prepare ( Data const *data, float &ticks );	// NULL if the work can begin
	char const *Finish ( Data const *data );				// Returns the text to show

public:

	Compiler ( int newTYPE );
	~Compiler ();

	void SetTarget ( UplinkObject *uo, char const *uos, int uoi );

	// Its window

	bool IsInterfaceVisible ();								// Looks for one of its buttons
	void CreateInterface ();								// Does nothing if it is there
	void ShowInterface ();									// In front of the others, made if needed
	void MoveTo ( int x, int y, int time_ms );				// Top left corner
	void RemoveInterface ();								// The task goes on without it

	// Its work

	void Tick ( int n );

};


#endif

