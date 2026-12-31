#ifdef WIN32
#include <windows.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "game/diary.h"
#include "world/message.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/company/companyuplink.h"
#include "world/company/news.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/generator/contracts.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/offers.h"
#include "world/generator/relations.h"
#include "world/generator/rival.h"
#include "world/generator/worldgenerator.h"

#include "mmgr.h"


// Those of stories and jokes, which no ordinary job is about

static char const *const SPECIAL [] = { "Uplink", "Uplink Laboratories", "Government", "Protovision", "OCP", "Steve Jackson Games", "Introversion Software" };
static int const NUM_SPECIAL = sizeof ( SPECIAL ) / sizeof ( SPECIAL [0] );


static Company *Find ( std::string const &name )
{

	return game->GetWorld ()->GetCompany ( name.c_str () );

}

static std::vector <Company *> AllOrdinary ()
{

	std::vector <Company *> companies;
	DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i )
		if ( all->valid (i) && Relations::Ordinary ( all->get (i) ) ) companies.push_back ( all->get (i) );
	delete all;
	return companies;

}


Relations::Relations ()
{

	plan.kind = STRIKE_BLACKLIST;

}

bool Relations::Ordinary ( Company const *company )
{

	if ( !company || ( company->TYPE != COMPANYTYPE_COMMERCIAL && company->TYPE != COMPANYTYPE_INDUSTRIAL && company->TYPE != COMPANYTYPE_ACADEMIC ) ) return false;
	for ( int i = 0; i < NUM_SPECIAL; ++i ) if ( strcmp ( company->name, SPECIAL [i] ) == 0 ) return false;
	if ( game->GetWorld ()->plotgenerator.IsPlotCompany ( company->name ) ) return false;
	return game->GetWorld ()->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( company->name ) ) != NULL;

}

// ============================================================================
// Partners and rivals


static void Shuffle ( std::vector <int> &order )
{

	for ( size_t i = order.size (); i > 1; --i ) std::swap ( order [i - 1], order [NumberGenerator::RandomNumber ( (int) i )] );

}

void Relations::Draw ()
{

	std::vector <Company *> companies, all = AllOrdinary ();
	for ( size_t i = 0; i < all.size (); ++i ) if ( all [i]->partners.empty () ) companies.push_back ( all [i] );
	int const count = (int) companies.size ();
	if ( count < 7 ) return;

	// Everybody stands in two rings, and those beside them are the partners in one and the rivals in the other

	std::vector <int> friends, foes, before ( count ), after ( count );
	for ( int i = 0; i < count; ++i ) friends.push_back (i);
	foes = friends;
	Shuffle ( friends );
	for ( int i = 0; i < count; ++i ) {
		before [friends [i]] = friends [( i + count - 1 ) % count];
		after [friends [i]] = friends [( i + 1 ) % count];
	}

	bool twice = true;
	while ( twice ) {
		Shuffle ( foes );
		twice = false;
		for ( int i = 0; i < count && !twice; ++i ) {
			int const next = foes [( i + 1 ) % count];
			twice = before [foes [i]] == next || after [foes [i]] == next;
		}
	}

	std::vector <std::string> rivals ( count );
	for ( int i = 0; i < count; ++i )
		rivals [foes [i]] = std::string ( companies [foes [( i + count - 1 ) % count]]->name ) + ";" + companies [foes [( i + 1 ) % count]]->name;
	for ( int i = 0; i < count; ++i )
		companies [i]->SetNeighbours ( std::string ( companies [before [i]]->name ) + ";" + companies [after [i]]->name, rivals [i] );

}

std::vector <std::string> Relations::Existing ( std::string const &names )
{

	std::vector <std::string> existing;
	std::string rest = names;
	while ( !rest.empty () ) {
		size_t const end = rest.find ( ';' );
		std::string const name = rest.substr ( 0, end );
		rest = end == std::string::npos ? "" : rest.substr ( end + 1 );
		if ( Find ( name ) ) existing.push_back ( name );
	}
	return existing;

}

static std::string Pair ( std::string const &company, std::string const &rival );

std::vector <std::string> Relations::Partners ( Company const *company )
{

	if ( !company ) return std::vector <std::string> ();
	std::vector <std::string> partners = Existing ( company->partners );
	std::map <std::string, Date> const &feuds = game->GetWorld ()->plotgenerator.relations.feuds;
	for ( size_t i = partners.size (); i-- > 0; ) if ( feuds.count ( Pair ( company->name, partners [i] ) ) ) partners.erase ( partners.begin () + i );
	return partners;

}

std::vector <std::string> Relations::Rivals ( Company const *company )
{

	if ( !company ) return std::vector <std::string> ();
	std::vector <std::string> rivals = Existing ( company->rivals );
	std::map <std::string, Date> const &feuds = game->GetWorld ()->plotgenerator.relations.feuds;
	for ( std::map <std::string, Date>::const_iterator i = feuds.begin (); i != feuds.end (); ++i ) {
		size_t const split = i->first.find ( ';' );
		std::string const one = i->first.substr ( 0, split ), other = i->first.substr ( split + 1 );
		std::string const theirs = one == company->name ? other : other == company->name ? one : "";
		if ( !theirs.empty () && Find ( theirs ) && std::find ( rivals.begin (), rivals.end (), theirs ) == rivals.end () ) rivals.push_back ( theirs );
	}
	return rivals;

}

static std::string Pair ( std::string const &company, std::string const &rival )
{

	return company < rival ? company + ";" + rival : rival + ";" + company;

}

void Relations::Feud ( std::string const &a, std::string const &b, int days )
{

	if ( a == b || !Ordinary ( Find ( a ) ) || !Ordinary ( Find ( b ) ) ) return;
	Relations &relations = game->GetWorld ()->plotgenerator.relations;
	{
		CrissCross::System::MutexHolder lock ( &relations.m );
		Date &end = relations.feuds [Pair ( a, b )];
		end.SetDate ( &(game->GetWorld ()->date) );
		end.AdvanceDay ( days );
	}
	game->GetWorld ()->plotgenerator.Dirty ();
	Learn ( a, b );

}

void Relations::Blame ( Computer *comp, std::string const &company )
{

	UplinkAssert ( comp );
	std::string const victim = comp->companyname;
	std::string const headline = company + " accused of hacking";
	CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	UplinkAssert ( uplink );
	Feud ( victim, company, FEUD_DAYS );

	// More logs of the same visit are no news

	Date yesterday;
	yesterday.SetDate ( &(game->GetWorld ()->date) );
	yesterday.AdvanceDay ( -1 );
	for ( size_t i = 0; i < uplink->news.size (); ++i ) {
		News const *old = uplink->news.valid (i) ? uplink->news.get (i) : NULL;
		if ( old && old->date.After ( &yesterday ) && headline == old->headline && strcmp ( old->data1, comp->ip ) == 0 ) return;
	}

	News *news = new News ();
	news->SetHeadline ( headline.c_str () );
	news->SetDetails ( ( victim + " has found the name of " + company + " in the logs of one of its computers.\n\nThe intruder came at night, knew the way and forgot to clean up. \"We have always known that they have no ideas of their own,\" says the management of " +
						 victim + ". \"Now we can prove it.\"\n\n" + company + " denies everything. Its lawyers call the log a forgery, and a bad one. An independent expert has looked at it for an hour and sent an invoice.\n\n"
						 "Both companies have ended their talks. Nobody can remember what the talks were about." ).c_str () );
	news->SetData ( NEWS_TYPE_HACKED, comp->ip );
	uplink->CreateNews ( news );

}

bool Relations::Knows ( std::string const &company, std::string const &rival )
{

	return game->GetWorld ()->plotgenerator.relations.known.count ( Pair ( company, rival ) ) != 0;

}

void Relations::Learn ( std::string const &company, std::string const &rival )
{

	std::vector <std::string> const rivals = Rivals ( Find ( company ) );
	if ( std::find ( rivals.begin (), rivals.end (), rival ) == rivals.end () || Knows ( company, rival ) ) return;

	Relations &relations = game->GetWorld ()->plotgenerator.relations;
	{
		CrissCross::System::MutexHolder lock ( &relations.m );
		relations.known.insert ( Pair ( company, rival ) );
	}
	game->GetWorld ()->plotgenerator.Dirty ();

}

// ============================================================================
// Opinions


int Relations::Level ( Company const *company )
{

	int opinion = company ? company->opinion : 0;
	if ( company && game->GetWorld ()->plotgenerator.relations.Blacklisted ( company ) ) opinion += BLACKLIST_OPINION;
	if ( opinion <= RELATION_HOSTILE )		return HOSTILE;
	if ( opinion <= RELATION_DISTRUSTS )	return DISTRUSTS;
	if ( opinion >= RELATION_TRUSTS )		return TRUSTS;
	if ( opinion >= RELATION_FRIENDLY )		return FRIENDLY;
	return NEUTRAL;

}

int Relations::Character ( Company const *company )
{

	if ( !Ordinary ( company ) ) return 0;
	return company->alignment >= ALIGNMENT_HONOURABLE ? 1 : company->alignment <= ALIGNMENT_RUTHLESS ? -1 : 0;

}

char const *Relations::Word ( int level )
{

	static char const *const words [] = { "Hostile", "Distrusts you", "Neutral", "Friendly", "Trusts you" };
	UplinkAssert ( level >= HOSTILE && level <= TRUSTS );
	return words [level];

}

void Relations::Change ( Company *company, int amount )
{

	if ( !Ordinary ( company ) || amount == 0 ) return;
	company->SetOpinion ( std::max ( -100, std::min ( company->opinion + amount, 100 ) ) );
	Diary::Opinion ( company, amount );

}

void Relations::ChangeAll ( std::vector <std::string> const &names, int amount )
{

	for ( size_t i = 0; i < names.size (); ++i ) Change ( Find ( names [i] ), amount );

}

bool Relations::Counts ( Mission const *mission )
{

	return mission->TYPE != MISSION_PAYFINE && mission->TYPE != MISSION_SPECIAL && mission->TYPE != MISSION_NONE;

}

void Relations::Done ( Mission const *mission )
{

	UplinkAssert ( mission );
	Company *employer = Find ( mission->employer );
	if ( !Counts ( mission ) || !Ordinary ( employer ) ) return;

	int part, parts, bonus;
	char rival [SIZE_COMPANY_NAME];
	if ( ContractGenerator::IsPart ( mission, part, parts, bonus, rival, sizeof ( rival ) ) ) {
		Change ( employer, RELATION_PART );
		return;
	}
	Change ( employer, RELATION_JOB );
	if ( Level ( employer ) == TRUSTS && NumberGenerator::RandomNumber ( 100 ) < PROTOTYPE_TELL_CHANCE ) game->GetWorld ()->plotgenerator.prototypes.Tell ( employer );
	ChangeAll ( Partners ( employer ), RELATION_JOB_PARTNER );

}

void Relations::ContractDone ( Company *employer )
{

	if ( !Ordinary ( employer ) ) return;
	Change ( employer, RELATION_CONTRACT );
	ChangeAll ( Partners ( employer ), RELATION_CONTRACT_PARTNER );

}

void Relations::Failed ( Mission const *mission )
{

	UplinkAssert ( mission );
	Company *employer = Find ( mission->employer );
	if ( !Counts ( mission ) || !Ordinary ( employer ) ) return;
	Change ( employer, RELATION_FAILED );
	game->GetWorld ()->plotgenerator.relations.Remember ( employer, "failed" );

}

void Relations::Discovered ( Computer const *comp )
{

	UplinkAssert ( comp );
	Company *company = Find ( comp->companyname );
	if ( !Ordinary ( company ) ) return;

	// A trace and the logs of the same visit are one discovery

	Relations &relations = game->GetWorld ()->plotgenerator.relations;
	Date yesterday;
	yesterday.SetDate ( &(game->GetWorld ()->date) );
	yesterday.AdvanceDay ( -1 );
	std::map <std::string, Date>::const_iterator const last = relations.found.find ( company->name );
	if ( last != relations.found.end () && last->second.After ( &yesterday ) ) return;

	{
		CrissCross::System::MutexHolder lock ( &relations.m );
		relations.found [company->name].SetDate ( &(game->GetWorld ()->date) );
	}
	game->GetWorld ()->plotgenerator.Dirty ();

	Change ( company, RELATION_CAUGHT );
	relations.Remember ( company, "in" );
	std::vector <std::string> const partners = Partners ( company );
	ChangeAll ( partners, RELATION_CAUGHT_PARTNER );
	for ( size_t i = 0; i < partners.size (); ++i ) relations.Remember ( Find ( partners [i] ), std::string ( "partner" ) + company->name );
	ChangeAll ( Rivals ( company ), RELATION_CAUGHT_RIVAL );

}

// ============================================================================
// Striking back


void Relations::Remember ( Company const *company, std::string const &reason )
{

	if ( !company ) return;
	{
		CrissCross::System::MutexHolder lock ( &m );
		reasons [company->name] = reason;
	}
	game->GetWorld ()->plotgenerator.Dirty ();

}

bool Relations::Blacklisted ( Company const *company ) const
{

	UplinkAssert ( company );
	for ( std::map <std::string, Blacklist>::const_iterator i = blacklists.begin (); i != blacklists.end (); ++i )
		if ( std::find ( i->second.names.begin (), i->second.names.end (), company->name ) != i->second.names.end () ) return true;
	return false;

}

std::string Relations::ListName ()
{

	return ( std::string ( "blacklist_" ) + game->GetWorld ()->GetPlayer ()->handle ).substr ( 0, SIZE_DATA_TITLE - 1 );

}

static Computer *ServerOf ( std::string const &company )
{

	return game->GetWorld ()->GetComputer ( NameGenerator::GenerateInternalServicesServerName ( company.c_str () ) );

}

static void Mail ( Company const *company, char const *subject, std::string const &body )
{

	Message *message = new Message ();
	message->SetTo ( "PLAYER" );
	message->SetFrom ( ( std::string ( "internal@" ) + NameGenerator::GenerateEmailDomain ( company->name ) + ".net" ).c_str () );
	message->SetSubject ( subject );
	message->SetBody ( body.c_str () );
	message->Send ();

}

// One company at a time writes to the player what it will do tomorrow

std::vector <Company *> Relations::Angry ( Date const &when ) const
{

	Date day;
	day.SetDate ( &when );
	std::vector <Company *> angry;
	DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i ) {
		Company *company = all->valid (i) ? all->get (i) : NULL;
		if ( !company || company->opinion > RELATION_HOSTILE || !Ordinary ( company ) || Partners ( company ).empty () || !ServerOf ( company->name ) ) continue;
		std::map <std::string, Date>::const_iterator const last = struck.find ( company->name );
		if ( last == struck.end () || day.DaysSince ( last->second ) >= STRIKE_COMPANY_DAYS ) angry.push_back ( company );
	}
	delete all;
	return angry;

}

std::string Relations::Striker () const
{

	if ( !plan.company.empty () ) return plan.company;
	std::vector <Company *> const angry = Angry ( game->GetWorld ()->date );
	return angry.empty () ? "" : angry [0]->name;

}

void Relations::MakePlan ()
{

	if ( !plan.company.empty () || game->GetWorld ()->GetPlayer ()->rating.uplinkrating < STRIKE_MINRATING ) return;

	Date tomorrow;
	tomorrow.SetDate ( &(game->GetWorld ()->date) );
	tomorrow.AdvanceDay ( 1 );
	for ( std::map <std::string, Date>::const_iterator i = struck.begin (); i != struck.end (); ++i )
		if ( tomorrow.DaysSince ( i->second ) < STRIKE_ALL_DAYS ) return;

	std::vector <Company *> const angry = Angry ( tomorrow );
	if ( angry.empty () ) return;

	Company const *company = angry [NumberGenerator::RandomNumber ( (int) angry.size () )];
	Rival const &agent = game->GetWorld ()->plotgenerator.rival;
	int const kind = agent.TakesBounty () && NumberGenerator::RandomNumber ( 2 ) == 0 ? STRIKE_BOUNTY : STRIKE_BLACKLIST;
	{
		CrissCross::System::MutexHolder lock ( &m );
		plan.company = company->name;
		plan.kind = kind;
		plan.date.SetDate ( &tomorrow );
	}
	game->GetWorld ()->plotgenerator.Dirty ();

	std::map <std::string, std::string>::const_iterator const found = reasons.find ( company->name );
	std::string const reason = found == reasons.end () ? "" : found->second;
	std::string body =
		reason == "in"								? "You were in our computers. You did not cover your tracks well enough.\n\n" :
		reason == "failed"							? "You accepted our work and our trust, and we got nothing for it.\n\n" :
		reason.compare ( 0, 7, "partner" ) == 0		? "You were in the computers of our partner " + reason.substr ( 7 ) + ". They have told us everything.\n\n" :
													  "We have heard more than enough about you.\n\n";
	if ( kind == STRIKE_BOUNTY ) body += "From tomorrow on we pay Agent " + agent.Handle () + " to be faster than you. The next job that both of you can do is a race, and nobody will ask you whether you like it.\n\n";
	else body += "Tomorrow our partners get a list, and theirs too. None of them will hire you for the next ";
	if ( kind == STRIKE_BLACKLIST ) body += "10 days. The list is a file on our Internal Services Machine, in case you wonder where your name stands.\n\n";
	body += std::string ( "The management of " ) + company->name + "\n";
	Mail ( company, "We know who you are", body );

}

void Relations::Strike ( Company *company, int kind )
{

	UplinkAssert ( company );
	Diary::Write ( "strike", std::string ( kind == STRIKE_BOUNTY ? "Bounty of " : "Blacklist of " ) + company->name );

	Blacklist list;
	list.ends.SetDate ( &(game->GetWorld ()->date) );
	list.ends.AdvanceDay ( BLACKLIST_DAYS );

	// First its partners, then those of the partners

	std::vector <std::string> const partners = Partners ( company );
	std::vector <std::string> all = partners;
	for ( size_t i = 0; i < partners.size (); ++i ) {
		std::vector <std::string> const theirs = Partners ( Find ( partners [i] ) );
		all.insert ( all.end (), theirs.begin (), theirs.end () );
	}
	for ( size_t i = 0; i < all.size () && list.names.size () < BLACKLIST_SIZE; ++i )
		if ( all [i] != company->name && std::find ( list.names.begin (), list.names.end (), all [i] ) == list.names.end () ) list.names.push_back ( all [i] );

	{
		CrissCross::System::MutexHolder lock ( &m );
		struck [company->name].SetDate ( &(game->GetWorld ()->date) );
	}
	game->GetWorld ()->plotgenerator.Dirty ();

	if ( kind == STRIKE_BOUNTY ) {
		Rival &agent = game->GetWorld ()->plotgenerator.rival;
		if ( agent.TakesBounty () ) {
			agent.Bounty ( company );
			return;
		}
		Mail ( company, "A change of plan", "The agent who was going to work for us is not available. So our partners have got a list with your name today, and theirs too. "
				"The list is a file on our Internal Services Machine.\n\n" + std::string ( "The management of " ) + company->name + "\n" );
	}

	Computer *server = ServerOf ( company->name );
	if ( !server ) return;
	std::string const name = ListName ();
	if ( !server->databank.ContainsData ( name.c_str () ) ) {
		Data *file = new Data ();
		file->SetTitle ( name.c_str () );
		file->SetDetails ( DATATYPE_DATA, 1 );
		if ( server->databank.FindValidPlacement ( 1 ) == (size_t) -1 ) server->databank.setSize ( server->databank.GetSize () + 2 );
		server->databank.insert ( file );
	}

	CrissCross::System::MutexHolder lock ( &m );
	blacklists [company->name] = list;

}

void Relations::RemoveBlacklist ( std::string const &name )
{

	Computer *server = ServerOf ( name );
	std::string const title = ListName ();
	for ( size_t i = 0; server && i < server->databank.GetDataSize (); ++i ) {
		Data *file = server->databank.GetDataFile (i);
		if ( file && title == file->title ) server->databank.RemoveDataFile (i);
	}

	{
		CrissCross::System::MutexHolder lock ( &m );
		blacklists.erase ( name );
	}
	game->GetWorld ()->plotgenerator.Dirty ();

}

// A list lives as long as its file and its company, and 10 days at most

void Relations::CheckBlacklists ()
{

	std::vector <std::string> over;
	for ( std::map <std::string, Blacklist>::const_iterator i = blacklists.begin (); i != blacklists.end (); ++i ) {
		Computer *server = ServerOf ( i->first );
		if ( !Find ( i->first ) || !server || !server->databank.ContainsData ( ListName ().c_str () ) || !game->GetWorld ()->date.Before ( &(i->second.ends) ) )
			over.push_back ( i->first );
	}
	for ( size_t i = 0; i < over.size (); ++i ) RemoveBlacklist ( over [i] );

}

// ============================================================================
// Jobs


Company *Relations::Client ()
{

	std::vector <Company *> circle;
	DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i )
		if ( all->valid (i) && all->get (i)->opinion > 0 && Ordinary ( all->get (i) ) ) circle.push_back ( all->get (i) );
	delete all;

	Company *client = NULL;
	for ( int i = 0; i <= RELATION_REDRAWS; ++i ) {
		bool const known = (int) circle.size () >= RELATION_CIRCLE_LEAST && NumberGenerator::RandomNumber ( 100 ) < RELATION_CIRCLE;
		client = known ? circle [NumberGenerator::RandomNumber ( (int) circle.size () )] : WorldGenerator::GetRandomCompany ();
		if ( !Refuses ( client ) ) break;
	}
	return client;

}

Computer *Relations::Target ( int TYPE, Company const *employer, int maxsize, int minsize )
{

	UplinkAssert ( employer );
	std::vector <std::string> const rivals = Rivals ( employer );

	if ( !rivals.empty () && NumberGenerator::RandomNumber ( 100 ) < RELATION_RIVAL_TARGET ) {

		// The same conditions as for all others, see WorldGenerator::GetRandomComputer

		std::vector <Computer *> fitting;
		DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
		for ( size_t i = 0; i < all->size (); ++i ) {
			Computer *comp = all->valid (i) ? all->get (i) : NULL;
			if ( !comp || !( comp->TYPE & TYPE ) || !comp->istargetable || !comp->isrunning ) continue;
			if ( std::find ( rivals.begin (), rivals.end (), comp->companyname ) == rivals.end () ) continue;
			int const size = Find ( comp->companyname )->size;
			if ( ( maxsize != -1 && size >= maxsize ) || size < minsize || MissionGenerator::IsIPTargetOfMissions ( comp->ip ) ) continue;
			fitting.push_back ( comp );
		}
		delete all;
		if ( !fitting.empty () ) return fitting [NumberGenerator::RandomNumber ( (int) fitting.size () )];

	}
	return WorldGenerator::GetRandomComputer ( TYPE, employer->name, maxsize, minsize );

}

int Relations::Bonus ( Company const *client )
{

	int const level = Level ( client ), character = Character ( client );
	int bonus = level == TRUSTS ? BONUS_TRUSTS : level == FRIENDLY ? BONUS_FRIENDLY : 0;
	if ( character != 0 && character == Offers::Side () ) bonus += BONUS_REPUTATION;
	return std::min ( bonus, BONUS_STANDING_MAX );

}

void Relations::Pay ( Mission *mission, int percent )
{

	UplinkAssert ( mission );
	percent = std::min ( percent, BONUS_MAX - mission->bonus );
	if ( percent <= 0 || mission->payment <= 0 ) return;

	double const factor = ( 100.0 + mission->bonus + percent ) / ( 100.0 + mission->bonus );
	int const before = mission->payment, most = mission->maxpayment;
	mission->SetPayment ( std::max ( (int) ( before * factor / 100 + 0.5 ) * 100, before ), std::max ( (int) ( most * factor / 100 + 0.5 ) * 100, most ) );
	mission->SetBonus ( mission->bonus + percent );

	// The page of the job says it as well

	char old [32], now [32];
	UplinkSnprintf ( old, sizeof ( old ), "is %d credits", before );
	UplinkSnprintf ( now, sizeof ( now ), "is %d credits", mission->payment );
	std::string details = mission->GetDetails () ? mission->GetDetails () : "";
	size_t const at = details.find ( old );
	if ( at == std::string::npos ) return;
	details.replace ( at, strlen ( old ), now );
	mission->SetDetails ( details.c_str () );

}

char const *Relations::Refuses ( Company const *client )
{

	if ( !Ordinary ( client ) ) return NULL;
	if ( game->GetWorld ()->plotgenerator.relations.Blacklisted ( client ) ) return "Your name is on a list that we got from a partner. No.";
	if ( Level ( client ) == HOSTILE ) return "We remember what you did to us. Find another client.";

	int const character = Character ( client ), points = game->GetWorld ()->GetPlayer ()->rating.neuromancerscore;
	if ( character == 1 && points < REPUTATION_BAD ) return "We have heard about your methods. Not with us.";
	if ( character == -1 && points >= REPUTATION_GOOD ) return "We have heard about your methods. You are too honest for us.";
	return NULL;

}

char const *Relations::ClientLine ( Mission const *mission )
{

	UplinkAssert ( mission );
	Company const *client = Find ( mission->employer );
	if ( !Counts ( mission ) || !Ordinary ( client ) ) return NULL;

	switch ( Level ( client ) ) {
		case TRUSTS		:	return "The client trusts you.";
		case FRIENDLY	:	return "The client has worked with you before.";
		case DISTRUSTS	:
		case HOSTILE	:	return "The client has heard bad things about you.";
		default			:	return NULL;
	}

}

void Relations::Accepted ( Mission const *mission )
{

	UplinkAssert ( mission );
	VLocation *vl = game->GetWorld ()->GetVLocation ( mission->completionA );
	Computer *comp = vl ? vl->GetComputer () : NULL;
	if ( comp && Counts ( mission ) ) Learn ( mission->employer, comp->companyname );

}

// ============================================================================


void Relations::Update ()
{

	Date *now = &(game->GetWorld ()->date);

	if ( nextdecay.GetYear () < 2000 ) {				// A new game
		CrissCross::System::MutexHolder lock ( &m );
		nextdecay.SetDate ( now );
		nextdecay.AdvanceDay ( RELATION_DECAY_DAYS );
	}

	while ( now->After ( &nextdecay ) ) {

		DArray <Company *> *all = game->GetWorld ()->companies.ConvertToDArray ();
		for ( size_t i = 0; i < all->size (); ++i ) {
			Company *company = all->valid (i) ? all->get (i) : NULL;
			if ( company && company->opinion != 0 ) company->SetOpinion ( company->opinion + ( company->opinion > 0 ? -1 : 1 ) );
		}
		delete all;

		Date limit;
		limit.SetDate ( now );
		limit.AdvanceDay ( -1 );
		{
			CrissCross::System::MutexHolder lock ( &m );
			nextdecay.AdvanceDay ( RELATION_DECAY_DAYS );
			for ( std::map <std::string, Date>::iterator i = found.begin (); i != found.end (); )
				if ( i->second.Before ( &limit ) ) found.erase ( i++ );
				else ++i;

			// Nobody asks for the reason once the anger is gone

			for ( std::map <std::string, std::string>::iterator i = reasons.begin (); i != reasons.end (); )
				if ( !Find ( i->first ) || Find ( i->first )->opinion >= 0 ) reasons.erase ( i++ );
				else ++i;
			for ( std::map <std::string, Date>::iterator i = struck.begin (); i != struck.end (); )
				if ( now->DaysSince ( i->second ) > 2 * STRIKE_COMPANY_DAYS ) struck.erase ( i++ );
				else ++i;
		}
		game->GetWorld ()->plotgenerator.Dirty ();

	}

	CheckBlacklists ();

	for ( std::map <std::string, Date>::iterator i = feuds.begin (); i != feuds.end (); )
		if ( now->After ( &(i->second) ) ) {
			CrissCross::System::MutexHolder lock ( &m );
			feuds.erase ( i++ );
		}
		else ++i;

	if ( !plan.company.empty () && !now->Before ( &plan.date ) ) {
		Company *company = Find ( plan.company );
		int const kind = plan.kind;
		{
			CrissCross::System::MutexHolder lock ( &m );
			plan.company = "";
		}
		game->GetWorld ()->plotgenerator.Dirty ();
		if ( company && company->opinion <= RELATION_HOSTILE ) Strike ( company, kind );	// Or they have calmed down
	}
	MakePlan ();

}

// ============================================================================
// One line for each thing, its name first


void Relations::Load ( DataFormat *data )
{

	found.clear ();
	known.clear ();
	reasons.clear ();
	feuds.clear ();
	struck.clear ();
	blacklists.clear ();
	plan.company = "";
	char const *text = data->getData ( "relations" );
	std::string rest = text ? text : "";

	while ( !rest.empty () ) {

		size_t const end = rest.find ( '\n' );
		std::string const line = rest.substr ( 0, end );
		rest = end == std::string::npos ? "" : rest.substr ( end + 1 );

		std::vector <std::string> fields;
		std::string left = line;
		for ( size_t split = left.find ( ';' ); split != std::string::npos; split = left.find ( ';' ) ) {
			fields.push_back ( left.substr ( 0, split ) );
			left = left.substr ( split + 1 );
		}

		if ( fields.size () >= 2 && fields [0] == "decay" )			nextdecay.SetDate ( fields [1].c_str () );
		else if ( fields.size () >= 3 && fields [0] == "found" )	found [fields [1]].SetDate ( fields [2].c_str () );
		else if ( fields.size () >= 3 && fields [0] == "known" )	known.insert ( fields [1] + ";" + fields [2] );
		else if ( fields.size () >= 4 && fields [0] == "feud" )		feuds [fields [1] + ";" + fields [2]].SetDate ( fields [3].c_str () );
		else if ( fields.size () >= 3 && fields [0] == "reason" )	reasons [fields [1]] = fields [2];
		else if ( fields.size () >= 3 && fields [0] == "struck" )	struck [fields [1]].SetDate ( fields [2].c_str () );
		else if ( fields.size () >= 4 && fields [0] == "plan" ) {
			plan.company = fields [1];
			plan.kind = atoi ( fields [2].c_str () );
			plan.date.SetDate ( fields [3].c_str () );
		}
		else if ( fields.size () >= 3 && fields [0] == "blacklist" ) {
			Blacklist &list = blacklists [fields [1]];
			list.ends.SetDate ( fields [2].c_str () );
			list.names.assign ( fields.begin () + 3, fields.end () );
		}

	}

}

void Relations::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );

	std::string text = "decay;" + std::string ( nextdecay.GetSaveString () ) + ";\n";
	for ( std::map <std::string, Date>::const_iterator i = found.begin (); i != found.end (); ++i )
		text += "found;" + i->first + ";" + i->second.GetSaveString () + ";\n";

	for ( std::set <std::string>::const_iterator i = known.begin (); i != known.end (); ++i ) text += "known;" + *i + ";\n";

	for ( std::map <std::string, Date>::const_iterator i = feuds.begin (); i != feuds.end (); ++i ) text += "feud;" + i->first + ";" + i->second.GetSaveString () + ";\n";
	for ( std::map <std::string, std::string>::const_iterator i = reasons.begin (); i != reasons.end (); ++i ) text += "reason;" + i->first + ";" + i->second + ";\n";
	for ( std::map <std::string, Date>::const_iterator i = struck.begin (); i != struck.end (); ++i )
		text += "struck;" + i->first + ";" + i->second.GetSaveString () + ";\n";
	if ( !plan.company.empty () ) text += "plan;" + plan.company + ( plan.kind == STRIKE_BOUNTY ? ";1;" : ";0;" ) + plan.date.GetSaveString () + ";\n";
	for ( std::map <std::string, Blacklist>::const_iterator i = blacklists.begin (); i != blacklists.end (); ++i ) {
		text += "blacklist;" + i->first + ";" + i->second.ends.GetSaveString () + ";";
		for ( size_t j = 0; j < i->second.names.size (); ++j ) text += i->second.names [j] + ";";
		text += "\n";
	}

	data->insert ( "relations", text.c_str (), DataFormat::TYPE_STRING );

}
