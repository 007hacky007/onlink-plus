#include "stdafx.h"

#include <string.h>

#include <string>
#include <vector>

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/game.h"

#include "lib/synchronizer/dataformat.h"

#include "world/world.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/generator/computergenerator.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/sources.h"

#include "mmgr.h"


// Only programs that do something better with a higher version

static ProgramSource const PROGRAMS [] = {

	{ "File_Copier",		3,	SOFTWARETYPE_FILEUTIL,	2,	false },
	{ "Password_Breaker",	4,	SOFTWARETYPE_CRACKERS,	5,	false },
	{ "Decypher",			4,	SOFTWARETYPE_CRACKERS,	3,	false },
	{ "Trace_Jammer",		4,	SOFTWARETYPE_SECURITY,	5,	false },
	{ "VSEC_Cracker",		2,	SOFTWARETYPE_CRACKERS,	4,	false },
	{ "Decrypter",			8,	SOFTWARETYPE_FILEUTIL,	6,	true },
	{ "Decompressor",		5,	SOFTWARETYPE_FILEUTIL,	4,	true },

};


Sources::Sources ()
{

	looked = false;

}

int Sources::NumPrograms ()
{

	return sizeof ( PROGRAMS ) / sizeof ( PROGRAMS [0] );

}

ProgramSource const *Sources::GetProgram ( int index )
{

	UplinkAssert ( index >= 0 && index < NumPrograms () );
	return &PROGRAMS [index];

}

ProgramSource const *Sources::FindFile ( char const *filename, char const *extension )
{

	for ( int i = 0; i < NumPrograms (); ++i )
		if ( std::string ( PROGRAMS [i].title ) + extension == filename ) return &PROGRAMS [i];

	return NULL;

}

static Computer *ServerOf ( Company const *company )
{

	return game->GetWorld ()->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( company->name ) );

}

float Sources::KnownVersion ( char const *title, float version )
{

	for ( int i = 0; i < NumPrograms (); ++i )
		if ( PROGRAMS [i].patch && strcmp ( PROGRAMS [i].title, title ) == 0 && version == (float) PROGRAMS [i].version )
			return version - 1.0f;

	return version;

}

void Sources::Update ()
{

	if ( looked && !game->GetWorld ()->date.After ( &next ) ) return;

	looked = true;
	next.SetDate ( &(game->GetWorld ()->date) );
	next.AdvanceDay ( 3 );

	std::vector <Computer *> servers;
	DArray <Company *> *companies = game->GetWorld ()->companies.ConvertToDArray ();

	for ( size_t i = 0; i < companies->size (); ++i ) {
		if ( companies->valid (i) && companies->get (i)->GetOBJECTID () == OID_COMPANYSALES ) {
			Computer *server = ServerOf ( companies->get (i) );
			if ( server ) servers.push_back ( server );
		}
	}

	delete companies;
	if ( servers.empty () ) return;

	int const first = NumberGenerator::RandomNumber ( (int) servers.size () );

	for ( int i = 0; i < NumPrograms (); ++i ) {

		ProgramSource const &program = PROGRAMS [i];
		std::string const file = std::string ( program.title ) + ( program.patch ? ".patch" : ".cpp" );

		bool exists = false;
		for ( size_t s = 0; s < servers.size () && !exists; ++s ) exists = servers [s]->databank.ContainsData ( file.c_str () );
		if ( exists ) continue;

		Computer *server = servers [( first + i ) % servers.size ()];
		if ( server->databank.generate ) generateRandomData ( server );

		Data *data = new Data ();
		data->SetTitle ( file.c_str () );
		data->SetDetails ( program.patch ? DATATYPE_PATCH : DATATYPE_SOURCE, program.patch ? program.size : program.size * 2 + 4,
						   program.patch ? 4 : 6, 0, 0, (float) program.version, program.softwareTYPE );

		if ( server->databank.FindValidPlacement ( data ) == (size_t) -1 )
			server->databank.setSize ( server->databank.GetSize () + data->size + 2 );
		if ( !server->databank.insert ( data ) ) data->Deleteme ( true );

	}

}
