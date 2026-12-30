
/*

  Global Medical Database

	Its records and texts were in the game from the start, but no computer had them

  */

#ifndef _included_medical_h
#define _included_medical_h

class Computer;
class MedicalRecord;

#define COMPUTERNAME_MEDICALDATABASE		"Global Medical Database"


void generateGlobalMedicalDatabase ();
void generateGlobalMedicalDatabaseScreens ( Computer *comp );


class MedicalGenerator
{

public:

	static void GenerateRecord ( char const *personname );		// Does nothing in a world without the database
	static void GenerateRecord_Null ();							// What the search shows first

	static char const *BloodType ( int bloodtype );				// The number that a Person has

};


#endif
