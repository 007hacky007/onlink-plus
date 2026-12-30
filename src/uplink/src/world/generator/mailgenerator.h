
/*

  Makes up the mail that nobody asked for

  */

#ifndef _included_mailgenerator_h
#define _included_mailgenerator_h


class Computer;
class Company;
class Person;
class Data;


class MailGenerator
{

public:

	static void Initialise ();						// Loads the texts

	static void RemoveOldSecurityMail ( Company *company, Person *person );
	static void GenerateSecurityMail  ( Company *company, Person *person );			// The codes of its computers

	static void GenerateSecurityMails ( Computer *computer );						// For the owner of that gateway
	static void GenerateMails		  ( Computer *computer );

	static void SpamForPlayer ();								// Some of the time, called two or three times a day
	static void ExpireMails ();									// Old advertisements, and old mail of the other agents
	static void GenerateSpam ( Person *person, bool infected );						// An infected one always has a virus

protected:

	static LList <char *> spammers;					// First names, for the address
	static LList <char *> spamtitles;				// Subjects
	static LList <char *> spamstrings;				// Lines of the text

	static void GenerateSpam_ForMale   ( Person *person, bool infected );
	static void GenerateSpam_ForFemale ( Person *person, bool infected );			// Nothing yet

	static char *GenerateSpamString_ForMale ();
	static char *GenerateSpamString_ForFemale ();									// Nothing yet

	static Data *GenerateRandomVirus ();			// A program with a misspelt name

};

#endif
