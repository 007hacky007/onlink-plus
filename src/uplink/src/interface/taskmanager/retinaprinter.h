/*

  Retina Printer

	Takes the sample of an eye from the memory and draws it on a retina
	scanner, slice by slice

  */

#ifndef _included_retinaprinter_h
#define _included_retinaprinter_h

#include <string>

#include "interface/taskmanager/windowtask.h"

class Person;
class RetinaScreenInterface;


class RetinaPrinter : public WindowTask
{

protected:

	std::string person;								// Whose sample is loaded, empty = none
	std::string ip;									// Of the scanner that it prints on, empty = none
	int progress, required;							// Steps
	int slices;

protected:

	void CreateParts ();

	RetinaScreenInterface *Scanner () const;			// NULL when the player looks at something else
	void LoadSample ( Person const *newperson );
	void ShowSlices ( int newslices );
	void Start ();
	void Finish ();

	static void ImageDraw ( EclButton *button, bool highlighted, bool clicked );
	static void PrintClick ( EclButton *button );

public:

	RetinaPrinter ();

	void SetTarget ( UplinkObject *uo, char const *uos, int uoi );
	void Tick ( int n );

};


#endif

