#ifndef _included_rowsinterface_h
#define _included_rowsinterface_h

/*

	Rows: a panel with a list, eight at a time.  Each row has two lines
	and can have a picture

  */

#include <time.h>

#include <string>
#include <vector>

#include "interface/localinterface/localinterfacescreen.h"

class Image;

// ============================================================================


class RowsInterface : public LocalInterfaceScreen
{

protected:

	struct Row
	{
		std::string title;
		std::string details;
		std::string picture;							// File, empty = none
		bool operator== ( Row const &other ) const { return title == other.title && details == other.details && picture == other.picture; }
	};

	char const *prefix;								// Of all names of buttons
	char const *heading;
	char const *nothing;							// What an empty list says
	char const *tooltip;
	std::vector <Row> rows;
	std::vector <Image *> images;					// On the screen.  A button does not own its picture
	std::vector <std::string> pictures;				// Their files
	int offset;
	time_t lastupdate;

protected:

	virtual void Read () = 0;						// Fills the rows
	virtual bool HasPictures () const { return false; }
	virtual void Click ( int index, char const *buttonname ) = 0;

	int NumRows () const;							// How many fit
	virtual int Above () const { return 0; }		// Room for other things between the title and the list
	std::string Name ( char const *part, int number = -1 ) const;
	void Show ();
	void SetRows ();								// Reads them, and shows them when something is different

	static RowsInterface *Current ();				// The one on the screen, NULL when it is something else
	static void TitleClick ( EclButton *button );
	static void RowClick ( EclButton *button );
	static void RowDraw ( EclButton *button, bool highlighted, bool clicked );
	static void PictureDraw ( EclButton *button, bool highlighted, bool clicked );
	static void ScrollChange ( char const *scrollname, int newindex );

public:

	RowsInterface ( char const *newprefix, char const *newheading, char const *newnothing, char const *newtooltip );
	~RowsInterface ();

	void Create ();
	void Remove ();
	void Update ();
	bool IsVisible () const;

};

#endif
