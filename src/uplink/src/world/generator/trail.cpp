#ifdef WIN32
#include <windows.h>
#endif

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/diary.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/agent.h"
#include "world/message.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/company/news.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/logbank.h"
#include "world/generator/affairs.h"
#include "world/generator/filetexts.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/prototypes.h"
#include "world/generator/relations.h"
#include "world/generator/rival.h"
#include "world/generator/routes.h"
#include "world/generator/trail.h"

#include "world/generator/doubles.h"

#include "mmgr.h"


static char const ARCHIVE [] = "archive@uplinkcorp.net";
static char const SUBJECT [] = "The order of ";
static size_t const MOST_PROOFS = 10;


static Computer *At ( std::string const &ip )
{

	VLocation *vl = ip.empty () ? NULL : game->GetWorld ()->GetVLocation ( ip.c_str () );
	return vl ? vl->GetComputer () : NULL;

}

static Company *Named ( std::string const &name )
{

	return game->GetWorld ()->GetCompany ( name.c_str () );

}

static Agent *AgentNamed ( std::string const &name )
{

	Person *person = name.empty () ? NULL : game->GetWorld ()->GetPerson ( name.c_str () );
	return person && person->GetOBJECTID () == OID_AGENT && person->GetStatus () == PERSON_STATUS_NONE ? (Agent *) person : NULL;

}

static std::string Number ( int number )
{

	char text [32];
	UplinkSnprintf ( text, sizeof ( text ), "%d", number );
	return text;

}

static void RemoveFile ( Computer *comp, std::string const &title )
{

	for ( size_t i = 0; comp && i < comp->databank.GetDataSize (); ++i ) {
		Data const *file = comp->databank.GetDataFile (i);
		if ( file && title == file->title ) comp->databank.RemoveDataFile (i);
	}

}


Trail::Trail ()
{

	introduced = false;
	number = 0;

}

void Trail::Dirty ()
{

	game->GetWorld ()->plotgenerator.Dirty ();

}

// ============================================================================
// Who and where


// Somebody from the ranking with a computer that the player has the tools for

Agent *Trail::DrawAgent ()
{

	Rival const &rival = game->GetWorld ()->plotgenerator.rival;
	int const ours = game->GetWorld ()->GetPlayer ()->rating.uplinkrating, best = ours < 8 ? 7 : ours < 10 ? 9 : NUM_UPLINKRATINGS;
	std::vector <Agent *> free;

	DArray <Person *> *all = game->GetWorld ()->people.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i ) {
		Person *person = all->valid (i) ? all->get (i) : NULL;
		if ( !person || person->GetOBJECTID () != OID_AGENT || person->GetStatus () != PERSON_STATUS_NONE || person->rating.uplinkrating > best ) continue;
		if ( person == (Person *) rival.Get () ? rival.State () != Rival::ACTIVE || rival.Attitude () == Rival::ALLY : !person->istargetable ) continue;	// Others are part of a story
		Computer const *comp = At ( person->localhost );
		if ( comp && comp->isrunning && comp->TYPE == COMPUTER_TYPE_PERSONALCOMPUTER && !person->GetConnection ()->Connected () ) free.push_back ( (Agent *) person );
	}
	delete all;

	return free.empty () ? NULL : free [NumberGenerator::RandomNumber ( (int) free.size () )];

}

// Servers on the way: everybody can go through them, and the player can read their logs

static std::vector <Computer *> Stations ( Computer const *place )
{

	std::vector <Computer *> stations;
	DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
	for ( size_t i = 0; i < all->size (); ++i ) {
		Computer *comp = all->valid (i) ? all->get (i) : NULL;
		if ( !comp || comp == place || game->GetWorld ()->plotgenerator.doubles.Is ( comp->ip ) || !comp->isrunning || !comp->isexternallyopen || Routes::Limit ( comp ) || comp->security.IsRunning_AccessControl () || comp->security.IsRunning_Gateway () ) continue;
		if ( comp->TYPE == COMPUTER_TYPE_PUBLICBANKSERVER || ( comp->TYPE == COMPUTER_TYPE_INTERNALSERVICESMACHINE && Relations::Ordinary ( Named ( comp->companyname ) ) ) ) stations.push_back ( comp );
	}
	delete all;
	return stations;

}

Data *Trail::MakeProof ( std::string const &forwhom, std::string const &handle )
{

	Proof proof;
	{
		CrissCross::System::MutexHolder lock ( &m );
		proof.id = ++number;
		proof.company = forwhom;
		proof.agent = handle;
		proof.since.SetDate ( &(game->GetWorld ()->date) );
		proof.state = FOUND;
		proof.price = 0;
		if ( proofs.size () >= MOST_PROOFS ) proofs.erase ( proofs.begin () );
		proofs.push_back ( proof );
	}
	Dirty ();

	Prototype const like = { "", 1, SOFTWARETYPE_NONE, game->GetWorld ()->GetPlayer ()->rating.uplinkrating };
	Data *file = new Data ();
	file->SetTitle ( ( "payment-order " + Number ( 1000 + NumberGenerator::RandomNumber ( 9000 ) ) ).c_str () );
	file->SetDetails ( DATATYPE_DATA, 1, Prototypes::Encryption ( like ) );
	FileTexts::MarkProof ( file, forwhom, proof.id, handle );
	return file;

}

static void Put ( Computer *comp, Data *file )
{

	if ( comp->databank.FindValidPlacement ( file ) == (size_t) -1 ) comp->databank.setSize ( comp->databank.GetSize () + file->size + 2 );
	comp->databank.insert ( file );

}

void Trail::Lay ( ::Agent *who, Computer *where, std::string const &forwhom )
{

	UplinkAssert ( who );
	UplinkAssert ( where );
	Forget ();
	Computer *own = At ( who->localhost );
	if ( !own ) return;

	std::vector <Computer *> stations = Stations ( where );
	int const steps = TRAIL_LEAST + NumberGenerator::RandomNumber ( TRAIL_MOST - TRAIL_LEAST + 1 );
	std::vector <std::string> way;

	Connection &connection = who->connection;
	connection.Reset ();
	for ( int i = 0; i < steps && !stations.empty (); ++i ) {
		size_t const next = NumberGenerator::RandomNumber ( (int) stations.size () );
		Computer *station = stations [next];
		stations.erase ( stations.begin () + next );
		if ( station->logbank.generate ) generateRandomLogs ( &(station->logbank) );
		connection.AddVLocation ( station->ip );
		way.push_back ( station->ip );
	}
	if ( where->logbank.generate ) generateRandomLogs ( &(where->logbank) );
	connection.AddVLocation ( where->ip );
	connection.Connect ();
	connection.Disconnect ();
	if ( connection.Connected () ) {							// The gateway of the player lets nobody go by itself
		who->SetRemoteHost ( who->localhost );
		++connection.bounceid;
		connection.Reset ();
	}
	if ( way.empty () ) return;

	// They cover their tracks on one of them at most, and what they delete can be restored

	if ( NumberGenerator::RandomNumber ( 2 ) == 0 ) {
		LogBank &bank = At ( way [NumberGenerator::RandomNumber ( (int) way.size () )] )->logbank;
		for ( size_t i = bank.logs.size (); i-- > 0; ) {
			AccessLog const *log = bank.logs.valid (i) ? bank.logs.get (i) : NULL;
			if ( !log || log->TYPE != LOG_TYPE_BOUNCE || strcmp ( log->fromname, who->name ) != 0 ) continue;
			AccessLog *blank = new AccessLog ();
			blank->SetProperties ( &(log->date), "Unknown", " ", LOG_NOTSUSPICIOUS, LOG_TYPE_DELETED );
			bank.AddLog ( blank, i );
			break;
		}
	}

	Data *file = MakeProof ( forwhom, who->handle );
	Put ( own, file );
	{
		CrissCross::System::MutexHolder lock ( &m );
		place = where->ip;
		first = way.back ();
		home = own->ip;
		agent = who->name;
		company = forwhom;
		title = file->title;
		introduced = false;
		until.SetDate ( &(game->GetWorld ()->date) );
		until.AdvanceDay ( TRAIL_DAYS );
	}
	Dirty ();

}

void Trail::ProofOn ( Computer *comp, std::string const &forwhom )
{

	UplinkAssert ( comp );
	Put ( comp, MakeProof ( forwhom, "" ) );

}

void Trail::Forget ()
{

	if ( !Open () ) return;
	RemoveFile ( At ( home ), title );
	{
		CrissCross::System::MutexHolder lock ( &m );
		place = first = home = agent = company = title = "";
	}
	Dirty ();

}

void Trail::Reveal ()
{

	if ( !Open () ) return;
	game->GetWorld ()->GetPlayer ()->GiveLink ( home.c_str () );
	Introduce ();

}

// Nobody finds their telephone otherwise, and the computer asks for their voice

void Trail::Introduce ()
{

	Agent const *who = AgentNamed ( agent );
	if ( introduced || !who ) return;
	{
		CrissCross::System::MutexHolder lock ( &m );
		introduced = true;
	}
	Dirty ();

	static char const *const texts [] = {
		"The computer {i} belongs to one of our agents. We do not like it when they work against each other, so we make an exception and tell you who it is.",
		"You are looking for the owner of {i}. We are not supposed to give out such things. We are not supposed to look away either.",
		"{i} is registered with us. Its owner has broken a few of our rules this week, so we feel free to break one as well.",
	};
	std::string text = texts [NumberGenerator::RandomNumber ( 3 )];
	text.replace ( text.find ( "{i}" ), 3, home );
	text += std::string ( "\n\nAgent " ) + who->handle + "\nName: " + who->name + "\nTelephone: " + who->phonenumber +
			"\n\nWhat they were paid for should lie on that computer.\n\nUplink Corporation";
	game->GetWorld ()->GetPlayer ()->GiveLink ( who->phonenumber );
	Affairs::Write ( "internal@uplinkcorp.net", "Somebody you should know", text );

}

void Trail::PlayerConnects ( std::string const &ip )
{

	if ( Open () && ip == home ) Introduce ();

}

// ============================================================================
// The proof


Trail::Proof *Trail::Find ( int id )
{

	for ( size_t i = 0; i < proofs.size (); ++i ) if ( proofs [i].id == id ) return &proofs [i];
	return NULL;

}

int Trail::WorthOfAJob ()
{

	CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	UplinkAssert ( uplink );
	int const rating = game->GetWorld ()->GetPlayer ()->rating.uplinkrating;
	std::vector <int> payments;
	for ( size_t i = 0; i < uplink->missions.size (); ++i ) {
		Mission const *mission = uplink->missions.get (i);
		if ( mission->TYPE != MISSION_SPECIAL && mission->payment > 0 && mission->acceptrating <= rating && mission->minuplinkrating <= rating ) payments.push_back ( mission->payment );
	}
	if ( payments.empty () ) return PAYMENT_MISSION_STEALFILE * std::max ( rating, 1 );
	std::sort ( payments.begin (), payments.end () );
	return payments [payments.size () / 2];

}

void Trail::Read ( int id )
{

	Proof *proof = Find ( id );
	if ( proof && proof->state != FOUND ) return;

	Date limit;
	limit.SetDate ( &(game->GetWorld ()->date) );
	limit.AdvanceDay ( -PROOF_DAYS );
	bool const late = proof && !proof->since.After ( &limit );
	if ( !proof || late || !Relations::Ordinary ( Named ( proof->company ) ) ) {
		if ( !proof ) return;
		{
			CrissCross::System::MutexHolder lock ( &m );
			proof->state = USED;
		}
		Dirty ();
		static char const *const texts [] = {
			"You have opened an old order. We have checked it: the account is closed and nobody remembers the signature. A month ago it was worth something.",
			"The order that you have just read is too old. The people in it have found better excuses since then.",
			"About that order: it would have been a nice story last month. Now it is only paper."
		};
		if ( !late ) {
			Affairs::Write ( ARCHIVE, "Nobody is left", "You have opened an order of " + proof->company + ". That company does not exist any more, so there is nobody to blame and nobody to pay for it.\n\nUplink Corporation, Archive" );
			return;
		}
		Affairs::Write ( ARCHIVE, "Too late for that", std::string ( texts [NumberGenerator::RandomNumber ( 3 )] ) + "\n\nUplink Corporation, Archive" );
		return;
	}

	std::string const company = proof->company;
	{
		CrissCross::System::MutexHolder lock ( &m );
		proof->state = TOLD;
		proof->price = WorthOfAJob () * PROOF_SOLD_PERCENT / 100;
	}
	Dirty ();

	static char const *const texts [] = {
		"You have found an order of {c}, and your name is in it. Papers like that are our business, so we offer to handle it for you.",
		"So it was {c}. They have paid somebody to harm you and have written it down. We never understand why they write it down.",
		"The order that you have just read is real, we have compared the signature. {c} would like to have it back, but they do not know yet who has it."
	};
	std::string text = texts [NumberGenerator::RandomNumber ( 3 )];
	text.replace ( text.find ( "{c}" ), 3, company );
	text += "\n\nYou can do three things with it, and only one of them. Reply with the sentence:\n\n"
			"I publish it.\nEverybody will read it, and " + company + " will not dare to try again for a long time.\n\n"
			"I sell it.\nOne of their rivals pays " + Number ( proof->price ) + " credits and will remember who has sold it to them.\n\n"
			"I want peace.\nThey get it back. Then they forget what was between you, and leave you alone.\n\n"
			"The offer is good for " + Number ( PROOF_DAYS ) + " days after the order was given.\n\nUplink Corporation, Archive";
	game->GetWorld ()->LoadMailAddress ( ARCHIVE, NULL );
	Affairs::Write ( ARCHIVE, ( SUBJECT + company ).c_str (), text );

}

void Trail::Publish ( Company *company )
{

	static char const *const texts [] = {
		"An order has been sent to all editors tonight. In it {c} pays an agent to harm another agent. The signature is real, and so is the coffee stain.\n\n"
		"\"We know nothing about this,\" says {c}. Five minutes later the company called again to ask who else has a copy.\n\n"
		"Two partners of {c} have cancelled their lunch for tomorrow.",
		"{c} hires people for the dirty work and keeps a file about it. Since this morning everybody can read the file.\n\n"
		"\"It is a joke that was taken out of its context,\" says a speaker. He could not say what the context was.\n\n"
		"The partners of the company are \"surprised and disappointed\", which costs nothing.",
		"Who pays agents to frighten other agents? {c} does, and at a good price. The order reached us without a sender.\n\n"
		"The management has announced an investigation. It will be led by the management.\n\n"
		"Nobody at the partners of {c} wanted to be in the picture for this article."
	};
	std::string text = texts [NumberGenerator::RandomNumber ( 3 )];
	for ( size_t at = text.find ( "{c}" ); at != std::string::npos; at = text.find ( "{c}" ) ) text.replace ( at, 3, company->name );

	News *news = new News ();
	news->SetHeadline ( ( std::string ( company->name ) + " paid for an attack" ).c_str () );
	news->SetDetails ( text.c_str () );
	CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
	UplinkAssert ( uplink );
	uplink->CreateNews ( news );
	game->GetWorld ()->plotgenerator.affairs.LeaveAlone ( company->name, PROOF_PUBLISHED_DAYS );

}

bool Trail::Sell ( Company *company, int price )
{

	std::vector <std::string> const rivals = Relations::Rivals ( company );
	Company *buyer = NULL;
	for ( size_t i = 0; i < rivals.size (); ++i ) if ( !buyer || Named ( rivals [i] )->opinion > buyer->opinion ) buyer = Named ( rivals [i] );
	if ( !buyer ) return false;

	game->GetWorld ()->GetPlayer ()->ChangeBalance ( price, ( std::string ( buyer->name ) + " : Consulting" ).c_str () );
	Relations::Change ( buyer, PROOF_SOLD_OPINION );
	Relations::Learn ( company->name, buyer->name );
	Affairs::Write ( ARCHIVE, "Sold", std::string ( buyer->name ) + " has paid " + Number ( price ) + " credits, and did not even try to bargain. The money is in your account.\n\nUplink Corporation, Archive" );
	return true;

}

void Trail::Peace ( Company *company )
{

	Relations::Change ( company, PROOF_PEACE_OPINION - company->opinion );
	game->GetWorld ()->plotgenerator.affairs.LeaveAlone ( company->name, PROOF_PEACE_DAYS );
	Affairs::Write ( ARCHIVE, "Settled", std::string ( company->name ) + " has its order back. They have read it twice, and then they have asked us to thank you. They did not look happy.\n\n"
			"You will not hear from them for the next " + Number ( PROOF_PEACE_DAYS ) + " days.\n\nUplink Corporation, Archive" );

}

bool Trail::PlayerWrites ( Message *message )
{

	UplinkAssert ( message );
	if ( strcmp ( message->to, ARCHIVE ) != 0 ) return false;

	// The newest one that the answer names, or the newest of all.  One that can still be used comes first

	std::string text = message->GetBody ();
	int id = -1;
	for ( int pass = 0; pass < 4; ++pass )
		for ( size_t i = proofs.size (); i-- > 0 && id == -1; )
			if ( proofs [i].state == ( pass % 2 ? USED : TOLD ) && ( pass > 1 || text.find ( SUBJECT + proofs [i].company ) != std::string::npos ) ) id = proofs [i].id;
	Proof *proof = id == -1 ? NULL : Find ( id );

	Date limit;
	limit.SetDate ( &(game->GetWorld ()->date) );
	limit.AdvanceDay ( -PROOF_DAYS );
	Company *company = proof ? Named ( proof->company ) : NULL;

	if ( !proof || proof->state == USED ) {
		Affairs::Write ( ARCHIVE, "Re", "There is nothing left to decide. Every order can be used once, and yours is gone.\n\nUplink Corporation, Archive" );
		return true;
	}
	if ( !proof->since.After ( &limit ) || !Relations::Ordinary ( company ) ) {
		{
			CrissCross::System::MutexHolder lock ( &m );
			proof->state = USED;
		}
		Dirty ();
		Affairs::Write ( ARCHIVE, "Re", "You have thought about it for too long. Nobody is interested in that order any more.\n\nUplink Corporation, Archive" );
		return true;
	}

	// The name of the company can have such a word in it

	size_t const name = text.find ( SUBJECT + proof->company );
	if ( name != std::string::npos ) text.erase ( name, strlen ( SUBJECT ) + proof->company.size () );
	for ( size_t i = 0; i < text.size (); ++i ) text [i] = (char) tolower ( (unsigned char) text [i] );
	bool const publish = text.find ( "publish" ) != std::string::npos, sell = text.find ( "sell" ) != std::string::npos, peace = text.find ( "peace" ) != std::string::npos;

	if ( publish + sell + peace != 1 || ( sell && Relations::Rivals ( company ).empty () ) ) {
		Affairs::Write ( ARCHIVE, "Re", std::string ( publish + sell + peace == 1 ? "We have asked around, and nobody wants to buy it.\n\n" : "We are not sure what you want.\n\n" ) +
				"Please send us one of these sentences, and only one:\n\nI publish it.\nI sell it.\nI want peace.\n\nUplink Corporation, Archive" );
		return true;
	}

	{
		CrissCross::System::MutexHolder lock ( &m );
		proof->state = USED;
	}
	Dirty ();
	Diary::Write ( "affair", std::string ( "Proof against " ) + company->name + ": " + ( publish ? "published" : sell ? "sold" : "peace" ) );
	if ( publish )	{
		Publish ( company );
		Affairs::Write ( ARCHIVE, "Published", "It is out. Read the news, and enjoy it while it lasts.\n\nUplink Corporation, Archive" );
	}
	else if ( sell )	Sell ( company, proof->price );
	else				Peace ( company );
	return true;

}

// ============================================================================


void Trail::Update ()
{

	if ( !proofs.empty () && !game->GetWorld ()->GetMailTarget ( ARCHIVE ) ) game->GetWorld ()->LoadMailAddress ( ARCHIVE, NULL );
	if ( Open () && ( !game->GetWorld ()->date.Before ( &until ) || !AgentNamed ( agent ) || !Relations::Ordinary ( Named ( company ) ) || !At ( home ) ) ) Forget ();

	// The oldest are forgotten, a while after they have become worthless

	if ( proofs.empty () || game->GetWorld ()->date.DaysSince ( proofs [0].since ) <= 3 * PROOF_DAYS ) return;
	{
		CrissCross::System::MutexHolder lock ( &m );
		proofs.erase ( proofs.begin () );
	}
	Dirty ();

}

// ============================================================================
// Lines: name;value, and proof;id;company;agent;since;state;price


void Trail::Load ( DataFormat *data )
{

	char const *text = data->getData ( "trail" );
	std::string rest = text ? text : "";

	while ( !rest.empty () ) {

		size_t const end = rest.find ( '\n' );
		std::string line = rest.substr ( 0, end );
		rest = end == std::string::npos ? "" : rest.substr ( end + 1 );

		std::vector <std::string> parts;
		for ( size_t split = line.find ( ';' ); split != std::string::npos; split = line.find ( ';' ) ) {
			parts.push_back ( line.substr ( 0, split ) );
			line = line.substr ( split + 1 );
		}
		parts.push_back ( line );
		if ( parts.size () < 2 ) continue;
		std::string const &key = parts [0], &value = parts [1];

		if		( key == "place" )		place = value;
		else if ( key == "first" )		first = value;
		else if ( key == "home" )		home = value;
		else if ( key == "agent" )		agent = value;
		else if ( key == "company" )	company = value;
		else if ( key == "title" )		title = value;
		else if ( key == "until" )		until.SetDate ( value.c_str () );
		else if ( key == "introduced" )	introduced = value == "1";
		else if ( key == "number" )		number = atoi ( value.c_str () );
		else if ( key == "proof" && parts.size () >= 6 ) {
			Proof proof;
			proof.id = atoi ( value.c_str () );
			proof.company = parts [2];
			proof.agent = parts [3];
			proof.since.SetDate ( parts [4].c_str () );
			proof.state = atoi ( parts [5].c_str () );
			proof.price = parts.size () > 6 ? atoi ( parts [6].c_str () ) : 0;
			proofs.push_back ( proof );
		}

	}

}

void Trail::Save ( DataFormat *data ) const
{

	CrissCross::System::MutexHolder lock ( &m );

	std::string text = "number;" + Number ( number ) + "\n";
	if ( !home.empty () )
		text += "place;" + place + "\nfirst;" + first + "\nhome;" + home + "\nagent;" + agent + "\ncompany;" + company + "\ntitle;" + title +
				"\nuntil;" + until.GetSaveString () + "\nintroduced;" + ( introduced ? "1" : "0" ) + "\n";
	for ( size_t i = 0; i < proofs.size (); ++i )
		text += "proof;" + Number ( proofs [i].id ) + ";" + proofs [i].company + ";" + proofs [i].agent + ";" + proofs [i].since.GetSaveString () + ";" + Number ( proofs [i].state ) + ";" + Number ( proofs [i].price ) + "\n";
	data->insert ( "trail", text.c_str (), DataFormat::TYPE_STRING );

}
