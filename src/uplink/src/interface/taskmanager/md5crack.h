
/*

	Cracker for the hashes of the PC Force

	Finds the text behind one of the four hashes that guard a computer.
	Each kind of cracker can do one of them.

	*/

#ifndef included_md5crack_h
#define included_md5crack_h

// ============================================================================

#include "interface/taskmanager/uplinktask.h"

#define MD5CRACK_HASH_NONE		0
#define MD5CRACK_HASH_READ		1			// md2
#define MD5CRACK_HASH_WRITE		2			// md4
#define MD5CRACK_HASH_ADMIN		3			// md5
#define MD5CRACK_HASH_ROOT		4			// SHA-512

#define MD5CRACK_WAITING		0
#define MD5CRACK_WORKING		1
#define MD5CRACK_DONE			2

// ============================================================================


class Md5Crack : public UplinkTask
{

protected:

	int TYPE;									// The hash it can do
	int chosen;									// The hash the player clicked

	static bool ShouldDraw ( int pid );
	static void ImageButtonDraw ( EclButton *button, bool highlighted, bool clicked );

public:

	Md5Crack ( int newTYPE );
	~Md5Crack ();

	void SetTYPE ( int newTYPE );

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

