#include "stdafx.h"

#include <string>

#ifdef WIN32
#include <windows.h>
#define sleep(seconds) Sleep ( (seconds) * 1000 )
#else
#include <unistd.h>
#endif

#include <crisscross/string_utils.h>

#include "app/app.h"
#include "app/globals.h"
#include "app/serialise.h"

#include "filesys.h"
#include "lib/synchronizer/synchronizer.h"
#include "lib/synchronizer/dataformat.h"


void *run_wrapper ( void *synchronizer )
{
	((Synchronizer *) synchronizer)->run ();
	return NULL;
}

SynchronizedFile *prepareSyncFile ( char const *filename, Plugin *plugin )
{

	SynchronizedFile *file = new SynchronizedFile ();
	file->plugin = plugin;
	file->filename = cc_newstr ( filename );
	file->ready = true;
	file->transact = false;
	file->transactions = 0;
	file->newname = NULL;
	file->copyname = NULL;
	file->closing = false;
	file->sync = false;
	file->loading = false;
	return file;

}

void deleteSyncFile ( SynchronizedFile *file )
{

	delete file->plugin;
	delete [] file->newname;
	delete [] file->copyname;
	delete [] file->filename;

}

Synchronizer::Synchronizer ()
{

	running = true;
	pthread_create ( &thread, NULL, run_wrapper, this );
	files.setSize ( 2 );

}

Synchronizer::~Synchronizer ()
{

	running = false;
	pthread_join ( thread, NULL );

}

size_t Synchronizer::open ( char const *filename, bool create, plugin_t type )
{

	UplinkAssert ( filename );

	for ( size_t i = 0; i < files.size (); ++i )
		if ( files.valid ( i ) && strcmp ( files.get ( i )->filename, filename ) == 0 )
			return i;

	Plugin *plugin = Plugin::newPlugin ( type );
	if ( !plugin ) return -1;

	if ( !plugin->open ( filename, create ) ) {
		delete plugin;
		App::Output ( "plugin for type %d failed to load file %s", type, filename );
		return -1;
	}

	SynchronizedFile *file = prepareSyncFile ( filename, plugin );
	return files.insert ( file );

}

void Synchronizer::close ( size_t index, bool wait )
{

	files.get ( index )->closing = true;

	if ( wait )
		while ( files.valid ( index ) )
			sleep ( 1 );

}

void Synchronizer::copyFile ( size_t index, char const *copyname )
{

	SynchronizedFile *file = files.get ( index );
	if ( !file->copyname ) file->copyname = cc_newstr ( copyname );

}
void Synchronizer::renameFile ( size_t index, char const *newname )
{

	if ( files.get ( index )->newname ) delete [] files.get ( index )->newname;
	files.get ( index )->newname = cc_newstr ( newname );

}

size_t Synchronizer::patch ( size_t index, TextReader *file, size_t version )
{

	UplinkAssert ( file );
	UplinkAssert ( files.valid(index) );

	return files.get ( index )->plugin->patch ( file, version );

}

char const *Synchronizer::getExtension ( plugin_t type )
{
	return Plugin::getExtension ( type );
}

bool Synchronizer::hasCompany ( size_t index, char const *name )
{
	return files.get ( index )->plugin->hasCompany ( name );
}

void Synchronizer::replaceText ( size_t index, char const *from, char const *to )
{
	files.get ( index )->plugin->replaceText ( from, to );
}

void Synchronizer::addObject ( size_t index, UplinkObject *object )
{

	if ( !object ) return;

	if ( app->savegameid == index && object->GetOBJECTID () == OID_OPTION ) {
		UplinkWarning ( "Attempting to insert an option in the save game." );
		return;
	}

	if ( files.valid ( index ) ) {
		CrissCross::System::MutexHolder lock ( &mutex );
		files.get ( index )->objects.insert_back ( object );
		return;
	}

	g_stderr->WriteLine ( "Attempting to insert in a non-existent database." );
	g_stderr->WriteLine ( "Index used : %lu", index );
	g_stderr->WriteLine ( "Index available :" );
	for ( size_t i = 0; i < files.size (); ++i )
		if ( files.valid ( i ) )
			g_stderr->WriteLine ( "%lu : %s", i, files.get ( i )->filename );

	char message [128];
	snprintf ( message, sizeof ( message ), "Couldn't save changes for object %s.", ObjectIDToString ( object->GetOBJECTID () ) );
	UplinkWarning ( message );

}

bool Synchronizer::removeObject ( size_t index, UplinkObject *object )
{

	if ( !object ) return false;

	if ( app->savegameid == index && object->GetOBJECTID () == OID_OPTION ) {
		UplinkWarning ( "Attempting to insert an option in the save game." );
		return false;
	}

	if ( files.valid ( index ) ) {
		CrissCross::System::MutexHolder lock ( &mutex );
		SynchronizedFile *file = files.get ( index );
		size_t place = file->objects.find ( object );
		if ( place == (size_t) -1 ) return false;
		file->objects.remove ( place );
		return true;
	}

	g_stderr->WriteLine ( "Attempting to insert in a non-existent database." );
	g_stderr->WriteLine ( "Index used : %lu", index );
	g_stderr->WriteLine ( "Index available :" );
	for ( size_t i = 0; i < files.size (); ++i )
		if ( files.valid ( i ) )
			g_stderr->WriteLine ( "%lu : %s", i, files.get ( i )->filename );

	char message [128];
	snprintf ( message, sizeof ( message ), "Couldn't save changes for object %s.", ObjectIDToString ( object->GetOBJECTID () ) );
	UplinkWarning ( message );
	return false;

}

void Synchronizer::startTransact ( size_t index )
{

	SynchronizedFile *file = files.get ( index );

	if ( !file->transact ) {
		file->objects.insert_back ( NULL );
		file->transact = true;
	}

}

void Synchronizer::endTransact ( size_t index )
{

	SynchronizedFile *file = files.get ( index );
	file->transact = false;
	++file->transactions;

}

void Synchronizer::forceSync ( size_t index )
{
	files.get ( index )->sync = true;
}

void Synchronizer::startLoad ( size_t index )
{

	files.get ( index )->loading = true;

}

bool Synchronizer::isReady ( size_t index )
{

	if ( !files.valid ( index ) || !files.get ( index ) ) return true;

	SynchronizedFile *file = files.get ( index );
	return ( file->ready && file->objects.size () == 0 ) || !running;

}

DataFormat *Synchronizer::loadObject ( size_t index, char const *table, int id )
{
	if ( !id ) return NULL;
	return files.get ( index )->plugin->loadObject ( table, id );
}

DataFormat *Synchronizer::loadObject ( size_t index, char const *table, char const *super_ref )
{
	if ( !super_ref ) return NULL;
	return files.get ( index )->plugin->loadObject ( table, super_ref );
}

DataFormat *Synchronizer::loadObject ( size_t index, char const *table )
{
	if ( !table ) return NULL;
	return files.get ( index )->plugin->loadNextObject ( table );
}

void Synchronizer::clearLoad ( size_t index )
{
	files.get ( index )->plugin->clearLoad ();
	files.get ( index )->loading = false;
}

bool Synchronizer::isReadyToSynchronize ( SynchronizedFile *file )
{

	if ( file->loading && running && !file->closing ) return false;

	if ( !running || file->closing || file->sync )
		return file->objects.size () > 0;

	return file->objects.size () > 20;

}

void Synchronizer::synchronize ( SynchronizedFile *file )
{

	file->plugin->prepare ();

	while ( file->objects.size () > 0 ) {

		UplinkObject *object;

		{
			CrissCross::System::MutexHolder lock ( &mutex );

			object = file->objects.get ( 0 );

			if ( !object ) {
				if ( file->transactions == 0 && !file->closing ) break;
				file->objects.remove ( 0 );
				--file->transactions;
				if ( file->transactions < 0 ) file->transactions = 0;
				continue;
			}

			file->objects.remove ( 0 );
		}

		bool children = false;
		bool removed = false;

		if ( object->saveid == 0 && object->deleteme && !object->collection ) {
			children = object->deletechildren;
			object->Clean ();
		}
		else {
			DataFormat *data = object->Save ( children, removed );
			if ( data ) {
				if ( !removed || data->getID () != 0 || !data->hasid ) {

					// Lists that belong to a removed object are removed after it, and look for its number

					int const id = file->plugin->insertObject ( data, removed );
					if ( !removed ) object->saveid = id;

				}
				delete data;
			}
		}

		if ( children && --object->references == 0 )
			delete object;

	}

	file->plugin->finalize ();

}

void Synchronizer::run ()
{

	bool idle = true;

	while ( running || files.used () > 0 ) {

		if ( running && ( idle || files.size () == 0 ) ) sleep ( 1 );
		idle = true;

		size_t count = files.size ();

		for ( size_t i = 0; i < count; ++i ) {
			if ( files.valid ( i ) ) {

				SynchronizedFile *file = files.get ( i );

				if ( isReadyToSynchronize ( file ) ) {

					file->sync = false;

					if ( file->objects.get ( 0 ) || file->transactions ) {

						if ( !file->objects.get ( 0 ) ) {
							file->objects.remove ( 0 );
							--file->transactions;
						}

						file->ready = false;
						synchronize ( file );
						file->ready = true;

					}

					idle = false;

				}

				if ( file->newname ) {

					std::string from = file->filename;
					std::string to = file->newname;
					char const *extension = Plugin::getExtension ( file->plugin->type );
					from += extension;
					to += extension;

					file->plugin->close ();
					delete [] file->filename;
					if ( TFileSysMoveFile ( from.c_str (), to.c_str () ) )
						perror ( "The following error occurred" );
					file->plugin->open ( file->newname, false );
					file->filename = file->newname;
					file->newname = NULL;

				}

				if ( file->copyname && !file->newname ) {

					if ( !file->plugin->copy ( file->copyname ) ) App::Output ( "Could not copy to %s\n", file->copyname );
					delete [] file->copyname;
					file->copyname = NULL;

				}

				if ( ( file->closing && file->objects.size () == 0 ) || !running ) {
					deleteSyncFile ( files.get ( i ) );
					files.remove ( i );
				}

			}
		}

	}

	pthread_exit ( NULL );

}
