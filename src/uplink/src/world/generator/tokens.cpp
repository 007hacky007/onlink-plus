
#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"

#include "game/game.h"
#include "game/data/data.h"

#include "lib/synchronizer/dataformat.h"

#include "world/world.h"
#include "world/generator/tokens.h"

#include "mmgr.h"


int Tokens::CodesNeeded ( float version )
{

	return version >= 3.0f ? 3 : version >= 2.0f ? 4 : 5;

}

long long Tokens::Step ( Date const *date )
{

	UplinkAssert ( date );

	// Every month counts as 31 days, so some steps are left out

	long long const days = ( date->GetYear () * 12LL + date->GetMonth () ) * 31 + date->GetDay ();
	return ( ( days * 24 + date->GetHour () ) * 3600 + date->GetMinute () * 60 + date->GetSecond () ) / TOKENLOCK_SECONDS;

}

std::string Tokens::CodeAt ( char const *ip, long long step )
{

	UplinkAssert ( ip );

	unsigned int code = 2166136261u;
	for ( char const *c = ip; *c; ++c ) code = ( code ^ (unsigned char) *c ) * 16777619u;
	for ( int i = 0; i < 6; ++i ) {
		code = ( code ^ (unsigned int) ( step & 255 ) ) * 16777619u;
		step >>= 8;
	}
	code ^= code >> 15;
	code *= 2246822519u;
	code ^= code >> 13;

	char text [16];
	UplinkSnprintf ( text, sizeof ( text ), "%06u", code % 1000000 );
	return text;

}

int Tokens::Heard ( char const *ip ) const
{

	for ( size_t i = 0; i < entries.size (); ++i ) {
		if ( entries [i].ip != ip ) continue;
		Date end;
		end.SetDate ( &entries [i].last );
		end.AdvanceHour ( TOKENLOCK_KEEPHOURS );
		return end.Before ( &(game->GetWorld ()->date) ) ? 0 : entries [i].count;
	}

	return 0;

}

void Tokens::Hear ( char const *ip )
{

	Date const *now = &(game->GetWorld ()->date);
	int const heard = Heard ( ip );

	for ( size_t i = 0; i < entries.size (); ++i )
		if ( heard > 0 && entries [i].ip == ip && Step ( &entries [i].last ) == Step ( now ) ) return;

	Forget ( ip );

	Entry entry;
	entry.ip = ip;
	entry.count = heard + 1;
	entry.last.SetDate ( now );
	{
		CrissCross::System::MutexHolder lock ( &m );
		entries.push_back ( entry );
	}
	game->GetWorld ()->plotgenerator.Dirty ();

}

void Tokens::Forget ( char const *ip )
{

	CrissCross::System::MutexHolder lock ( &m );
	for ( size_t i = 0; i < entries.size (); )
		if ( entries [i].ip == ip ) entries.erase ( entries.begin () + i );
		else ++i;

	game->GetWorld ()->plotgenerator.Dirty ();

}

// One text for all: address;count;date|

void Tokens::Load ( DataFormat *data )
{

	entries.clear ();
	char const *text = data->getData ( "tokens" );
	std::string rest = text ? text : "";

	while ( !rest.empty () ) {

		size_t end = rest.find ( '|' );
		std::string part = rest.substr ( 0, end );
		rest = end == std::string::npos ? "" : rest.substr ( end + 1 );

		size_t count = part.find ( ';' );
		size_t date = count == std::string::npos ? count : part.find ( ';', count + 1 );
		if ( date == std::string::npos ) continue;

		Entry entry;
		entry.ip = part.substr ( 0, count );
		entry.count = atoi ( part.substr ( count + 1, date - count - 1 ).c_str () );
		entry.last.SetDate ( part.substr ( date + 1 ).c_str () );
		if ( entry.count > 0 ) entries.push_back ( entry );

	}

}

void Tokens::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );

	std::string text;
	for ( size_t i = 0; i < entries.size (); ++i ) {
		char count [16];
		UplinkSnprintf ( count, sizeof ( count ), "%d", entries [i].count );
		text += entries [i].ip + ";" + count + ";" + entries [i].last.GetSaveString () + "|";
	}

	data->insert ( "tokens", text.c_str (), DataFormat::TYPE_STRING );

}
