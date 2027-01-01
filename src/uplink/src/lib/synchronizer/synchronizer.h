/*

  Synchronizer

	Writes changed objects to their files from a second thread.
	An object registers itself with UplinkObject::Dirty.

  */

#ifndef _included_synchronizer_h
#define _included_synchronizer_h

#include <pthread.h>

#include <crisscross/mutex.h>

#include "tosser.h"
#include "lib/synchronizer/plugin/plugin.h"

class UplinkObject;


struct SynchronizedFile
{

	LList <UplinkObject *> objects;		// Waiting to be saved. NULL marks the start of a transaction
	Plugin *plugin;
	char *filename;						// Without extension
	char *newname;						// Set when the file has to be renamed
	char *copyname;						// Set when a copy is wanted, with extension
	bool ready;							// Not being written now
	bool closing;
	bool sync;							// Save now, do not wait for more
	bool loading;						// Nothing is written before clearLoad
	int transactions;					// Finished, but not saved yet
	bool transact;						// One is being recorded

};


class Synchronizer
{

protected:

	DArray <SynchronizedFile *> files;
	CrissCross::System::Mutex mutex;
	pthread_t thread;
	bool running;

protected:

	bool isReadyToSynchronize ( SynchronizedFile *file );
	void synchronize ( SynchronizedFile *file );

public:

	Synchronizer ();
	~Synchronizer ();

	size_t open ( char const *filename, bool create, plugin_t type );		// Returns the file's index or -1
	void close ( size_t index, bool wait );
	void renameFile ( size_t index, char const *newname );
	void copyFile ( size_t index, char const *copyname );					// Soon, between two saves
	size_t patch ( size_t index, TextReader *file, size_t version );
	char const *getExtension ( plugin_t type );
	bool hasCompany ( size_t index, char const *name );
	void replaceText ( size_t index, char const *from, char const *to );	// See Plugin

	void addObject ( size_t index, UplinkObject *object );
	bool removeObject ( size_t index, UplinkObject *object );				// False if it was not waiting

	void startTransact ( size_t index );
	void endTransact ( size_t index );
	void forceSync ( size_t index );
	void startLoad ( size_t index );
	bool isReady ( size_t index );

	DataFormat *loadObject ( size_t index, char const *table, int id );
	DataFormat *loadObject ( size_t index, char const *table, char const *super_ref );
	DataFormat *loadObject ( size_t index, char const *table );
	void clearLoad ( size_t index );

	void run ();

};


#endif
