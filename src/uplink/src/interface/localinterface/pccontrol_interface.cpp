#ifdef WIN32
#include <windows.h>
#endif

#include <stdio.h>

#include "eclipse.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"

#include "world/world.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/generator/backdoors.h"
#include "world/generator/framing.h"
#include "world/generator/routes.h"
#include "world/generator/sniffers.h"

#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/pccontrol_interface.h"

#include "mmgr.h"


PcControlInterface::PcControlInterface ()
	: RowsInterface ( "pccontrol", "PC CONTROL",
					  "You control no other computer.\n\n"
					  "What a Backdoor, a Packet\nSniffer or a DNS Poisoner\nopens for you is listed here.",
					  "Connect to this computer through your saved connection" )
{
}

static Computer const *Running ( std::string const &ip )
{

	VLocation *vl = game->GetWorld ()->GetVLocation ( ip.c_str () );
	Computer *comp = vl ? vl->GetComputer () : NULL;
	return comp && comp->isrunning ? comp : NULL;

}

void PcControlInterface::Add ( Computer const *comp, std::string const &details )
{

	Row row;
	row.title = comp->name;
	row.details = details;
	rows.push_back ( row );
	addresses.push_back ( comp->ip );

}

void PcControlInterface::Read ()
{

	addresses.clear ();
	Backdoors const &backdoors = game->GetWorld ()->plotgenerator.backdoors;
	Sniffers const &sniffers = game->GetWorld ()->plotgenerator.sniffers;
	Date &now = game->GetWorld ()->date;

	for ( size_t i = 0; i < backdoors.Count (); ++i ) {
		std::string ip;
		Date since;
		if ( !backdoors.Get ( i, ip, since ) || !Running ( ip ) ) continue;
		int const days = now.DaysSince ( since );
		char details [64];
		UplinkSnprintf ( details, sizeof ( details ), "Backdoor, %d %s", days, days == 1 ? "day" : "days" );
		Add ( Running ( ip ), details );
	}

	Framing const &framing = game->GetWorld ()->plotgenerator.framing;
	Computer const *database = framing.Watching () ? game->GetWorld ()->GetComputer ( "Global Criminal Database" ) : NULL;
	if ( database ) {
		int const days = now.DaysSince ( framing.Since () );
		char details [64];
		UplinkSnprintf ( details, sizeof ( details ), "Record Monitor, %d %s", days, days == 1 ? "day" : "days" );
		Add ( database, details );
	}

	for ( size_t i = 0; i < sniffers.Count (); ++i ) {
		Sniffers::Post const *post = sniffers.Get (i);
		if ( !post || !Running ( post->ip ) ) continue;
		int const days = now.DaysSince ( post->since );
		char details [96];
		UplinkSnprintf ( details, sizeof ( details ), "Sniffer, %d %s, %d GQ, suspicion %d%%", days, days == 1 ? "day" : "days", post->days, (int) post->suspicion );
		Add ( Running ( post->ip ), details );
	}

	FalsePages const &pages = game->GetWorld ()->plotgenerator.falsepages;
	for ( size_t i = 0; i < pages.Count (); ++i ) {
		FalsePages::Page const *page = pages.Get (i);
		if ( !Running ( page->server ) ) continue;
		char details [96];
		UplinkSnprintf ( details, sizeof ( details ), "False page, %d %s, suspicion %d%%", page->logins, page->logins == 1 ? "login" : "logins", (int) page->suspicion );
		Add ( Running ( page->server ), details );
	}

}

void PcControlInterface::Click ( int index, char const *buttonname )
{

	Routes::OpenTo ( addresses [index].c_str () );

}

int PcControlInterface::ScreenID () const
{

	return SCREEN_PCCONTROL;

}
