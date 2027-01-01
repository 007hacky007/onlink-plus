
#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>

#include <math.h>
#include <string.h>

#include <algorithm>

#include "eclipse.h"
#include "gucci.h"
#include "vanbakel.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"

#include "interface/interfacescreen.h"
#include "interface/localinterface/localinterfacescreen.h"
#include "interface/taskmanager/taskscheduler.h"

#include "mmgr.h"

static char const NAME [] = "Task_Scheduler";

static double const MOST = 0.9;						// For the chosen program
static double const LEAST = 0.01;					// With less a program would stand still

static int const COLUMNS = 40;
static int const ROWS = 8;
static int const PITCH = 5;							// From one cell to the next
static int const EDGE = 3;
static int const WIDTH = COLUMNS * PITCH + 2 * EDGE - 1;
static int const HEIGHT = ROWS * PITCH + 2 * EDGE - 1;
static int const ROW = 13;

static int const WAVE_MS = 1100;
static int const TEXT_MS = 2000;
static float const FOLLOW_MS = 180.0f;				// The shares move to their new places

static float const COLOURS [] [3] = { { 0.20f, 0.45f, 1.00f }, { 0.10f, 0.70f, 0.90f }, { 0.45f, 0.35f, 1.00f }, { 0.25f, 0.60f, 0.75f } };
static float const GREEN [3] = { 0.25f, 1.00f, 0.45f };
static float const AMBER [3] = { 1.00f, 0.60f, 0.10f };


TaskScheduler::TaskScheduler () : WindowTask ( "taskscheduler", "Task Scheduler", WIDTH )
{

	nextcolour = 0;
	looked = false;
	chosen = -1;
	given = 0.0;
	byhand = false;
	wave = STEADY;
	wavetime = 0;
	wavefrom = 0.0f;
	lastlook = (int) EclGetAccurateTime ();

	// Beside the list with the CPU usage

	left = std::max ( 0, InterfaceScreen::screenw - LocalInterfaceScreen::panelwidth - 140 - 40 - WIDTH );
	top = 22;

}

bool TaskScheduler::NeedsTime ( char const *name )
{

	static char const *const others [] = {
		NAME, "Trace_Tracker", "File_Viewer", "Note_Viewer", "Intruder", "PC_TraceBack", "Ping", "Traceroute", "Latency_Masker", "Night_Shift",
		"Long_Ear", "Motion_Sensor", "Darwin_Monitor", "Uplink_Agent_List", "Tutorial", "Trace_Jammer", "Deep_Freeze", "Skeleton_Key",
		"Token_Cloner", "IP_Lookup", "SDR_Tuner", "Link_Booster", "Bearing_Scrambler", "Downlink_Recorder", "Orbit_Planner" };
	for ( size_t i = 0; i < sizeof ( others ) / sizeof ( others [0] ); ++i ) if ( strcmp ( name, others [i] ) == 0 ) return false;
	return strstr ( name, "_Bypass" ) == NULL;

}

bool TaskScheduler::Replace ( float version )
{

	TaskScheduler *running = (TaskScheduler *) SvbGetTask ( NAME );
	if ( !running ) return true;
	if ( running->version >= version ) {
		running->ShowInterface ();
		return false;
	}
	SvbRemoveTask ( running );
	return true;

}

void TaskScheduler::CreateParts ()
{

	AddPart ( "field", 0, 0, ROW, WIDTH, HEIGHT, "", "What your processor works on. Every cell is a part of its time" );
	EclRegisterButtonCallbacks ( PartName ( "field" ).c_str (), FieldDraw, NULL, NULL, NULL );
	AddPart ( "say", 0, 0, ROW + HEIGHT, WIDTH, ROW, "", "The program that gets the most" );
	EclRegisterButtonCallbacks ( PartName ( "say" ).c_str (), PanelDraw, NULL, NULL, NULL );

}

// ============================================================================
// Who gets how much

static TaskWrapper *Wrapper ( size_t index )
{

	LList <TaskWrapper *> *tasks = SvbGetTaskList ();
	return tasks->valid ( index ) ? tasks->get ( index ) : NULL;

}

static size_t CountOthers ()
{

	size_t count = 0;
	for ( size_t i = 0; i < SvbGetTaskList ()->size (); ++i ) if ( Wrapper (i) && strcmp ( Wrapper (i)->name, NAME ) != 0 ) ++count;
	return count;

}

void TaskScheduler::Choose ( int pid )
{

	size_t const others = CountOthers () - 1;
	double const rest = others ? std::max ( LEAST, ( 1.0 - MOST ) / others ) : 0.0;
	given = std::max ( rest, 1.0 - rest * others );
	chosen = pid;
	byhand = false;
	for ( size_t i = 0; i < SvbGetTaskList ()->size (); ++i ) {
		TaskWrapper *task = Wrapper (i);
		if ( task ) task->SetPriority ( strcmp ( task->name, NAME ) == 0 ? 0.0 : task->pid == pid ? given : rest );
	}

}

void TaskScheduler::Share ()
{

	size_t const others = CountOthers ();
	for ( size_t i = 0; i < SvbGetTaskList ()->size (); ++i ) {
		TaskWrapper *task = Wrapper (i);
		if ( task ) task->SetPriority ( strcmp ( task->name, NAME ) == 0 ? 0.0 : 1.0 / others );
	}

}

void TaskScheduler::Restore ()
{

	double sum = 0.0;
	for ( size_t i = 0; i < SvbGetTaskList ()->size (); ++i )
		if ( Wrapper (i) && strcmp ( Wrapper (i)->name, NAME ) != 0 ) sum += Wrapper (i)->priority;
	if ( sum <= 0.0 ) {
		Share ();
		return;
	}
	for ( size_t i = 0; i < SvbGetTaskList ()->size (); ++i ) {
		TaskWrapper *task = Wrapper (i);
		if ( task ) task->SetPriority ( strcmp ( task->name, NAME ) == 0 ? 0.0 : task->priority / sum );
	}

}

// The newest one that is at work, else the newest one

int TaskScheduler::NextOne () const
{

	int waiting = -1;
	for ( size_t i = SvbGetTaskList ()->size (); i > 0; --i ) {
		TaskWrapper *task = Wrapper ( i - 1 );
		if ( !task || !NeedsTime ( task->name ) ) continue;
		if ( ( (UplinkTask *) task->task )->status > 0 ) return task->pid;
		if ( waiting == -1 ) waiting = task->pid;
	}
	return waiting;

}

void TaskScheduler::Update ()
{

	TaskScheduler *running = (TaskScheduler *) SvbGetTask ( NAME );
	if ( running && running->IsInterfaceVisible () ) running->Look ();

}

void TaskScheduler::Look ()
{

	int const now = (int) EclGetAccurateTime ();
	float const step = std::min ( 1.0f, ( now - lastlook ) / FOLLOW_MS );
	lastlook = now;

	// The player has set something else

	TaskWrapper *best = chosen == -1 ? NULL : SvbGetTaskWrapper ( chosen );
	bool changed = false, lost = false;

	// Who is gone

	size_t closed = programs.size ();
	for ( size_t i = 0; i < programs.size (); ++i ) {
		if ( programs [i].gone || SvbLookupIndex ( programs [i].pid ) != -1 ) continue;
		programs [i].gone = true;
		changed = true;
		closed = i;
		if ( programs [i].pid == chosen ) {
			chosen = -1;
			lost = true;
		}
	}

	// Who is new

	size_t begun = programs.size ();
	int newest = -1;
	for ( size_t i = 0; i < SvbGetTaskList ()->size (); ++i ) {
		TaskWrapper *task = Wrapper (i);
		if ( !task || strcmp ( task->name, NAME ) == 0 ) continue;
		bool known = false;
		for ( size_t j = 0; j < programs.size () && !known; ++j ) known = programs [j].pid == task->pid && !programs [j].gone;
		if ( known ) continue;
		Program added;
		added.pid = task->pid;
		added.name = task->name;
		std::replace ( added.name.begin (), added.name.end (), '_', ' ' );
		added.share = 0.0f;
		added.colour = nextcolour++ % ( sizeof ( COLOURS ) / sizeof ( COLOURS [0] ) );
		added.gone = false;
		programs.push_back ( added );
		changed = true;
		begun = programs.size () - 1;
		if ( NeedsTime ( task->name ) ) newest = task->pid;
	}

	if ( !looked ) {
		looked = true;
		Restore ();
	}
	else if ( changed ) {
		if ( newest != -1 )								Choose ( newest );
		else if ( chosen != -1 )						Choose ( chosen );
		else if ( lost && version >= 2.0f && NextOne () != -1 )	Choose ( NextOne () );
		else if ( lost )								Share ();
		else											Restore ();
		if ( begun < programs.size () )			Wave ( BEGUN, begun, " started" );
		else if ( closed < programs.size () )	Wave ( ENDED, closed, " closed" );
		SvbUpdateInterface ();
	}
	else if ( best && fabs ( best->priority - given ) > 0.001 ) {
		chosen = -1;
		byhand = true;
	}

	// The field follows

	for ( size_t i = programs.size (); i > 0; --i ) {
		Program &program = programs [i - 1];
		TaskWrapper *task = program.gone ? NULL : SvbGetTaskWrapper ( program.pid );
		program.share += ( ( task ? (float) task->priority : 0.0f ) - program.share ) * step;
		if ( program.gone && program.share < 0.004f ) programs.erase ( programs.begin () + ( i - 1 ) );
	}
	if ( wave != STEADY && now - wavetime > TEXT_MS ) wave = STEADY;
	SetText ( "say", 0, Text ().c_str () );
	EclDirtyButton ( PartName ( "field" ).c_str () );

}

void TaskScheduler::Wave ( int kind, size_t which, char const *what )
{

	wave = kind;
	wavetime = (int) EclGetAccurateTime ();
	event = programs [which].name + what;

	// From the place where that program stands or will stand

	float before = 0.0f;
	for ( size_t i = 0; i < which; ++i ) before += programs [i].share;
	wavefrom = std::min ( before + programs [which].share / 2, 1.0f ) * COLUMNS;

}

std::string TaskScheduler::Text () const
{

	if ( wave != STEADY ) return event;
	if ( CountOthers () == 0 ) return "Waiting for programs";
	if ( byhand ) return "Set by hand";
	for ( size_t i = 0; i < programs.size (); ++i )
		if ( programs [i].pid == chosen && !programs [i].gone ) {
			char text [96];
			UplinkSnprintf ( text, sizeof ( text ), "%s: %d%%", programs [i].name.c_str (), (int) ( given * 100 + 0.5 ) );
			return text;
		}
	return "Shared equally";

}

// ============================================================================
// The field

static float Noise ( int cell, int time )
{

	unsigned int n = (unsigned int) cell * 374761393u + (unsigned int) time * 668265263u;
	n = ( n ^ ( n >> 13 ) ) * 1274126177u;
	return ( ( n ^ ( n >> 16 ) ) & 255 ) / 255.0f;

}

void TaskScheduler::FieldDraw ( EclButton *button, bool highlighted, bool clicked )
{

	TaskScheduler *task = (TaskScheduler *) FromButton ( button );
	int const now = (int) EclGetAccurateTime ();
	float const seconds = ( now % 3600000 ) / 1000.0f;

	float const age = task->wave == STEADY ? 1.0f : std::min ( 1.0f, (float) ( now - task->wavetime ) / WAVE_MS );
	float const *const wavecolour = task->wave == BEGUN ? GREEN : AMBER;
	float const radius = ( task->wave == BEGUN ? age : 1.0f - age ) * ( COLUMNS + ROWS );	// Outwards, or back to where it was

	PanelBackground ( button );

	glBegin ( GL_QUADS );
	for ( int cell = 0; cell < COLUMNS * ROWS; ++cell ) {

		int const column = cell / ROWS, row = cell % ROWS;

		// Whose cell is it?

		float const place = ( cell + 0.5f ) / ( COLUMNS * ROWS );
		float sum = 0.0f;
		Program const *owner = NULL;
		for ( size_t i = 0; i < task->programs.size () && !owner; ++i ) {
			sum += task->programs [i].share;
			if ( place < sum ) owner = &(task->programs [i]);
		}

		// Pulses run along the rows, faster in the program that gets the most

		bool const favourite = owner && owner->pid == task->chosen && !owner->gone;
		float const *const colour = !owner ? COLOURS [0] : owner->gone ? AMBER : favourite ? GREEN : COLOURS [owner->colour];
		float light = 0.12f;
		if ( owner ) {
			float const run = seconds * ( favourite ? 1.6f : 0.5f ) - column / 14.0f + Noise ( row, 7 );
			float const tail = 1.0f - ( run - floorf ( run ) );
			light = 0.35f + 0.55f * tail * tail * tail + 0.15f * Noise ( cell, now / ( favourite ? 90 : 260 ) );
		}
		else light += 0.06f * Noise ( cell, now / 500 );

		float mix = 0.0f;
		if ( age < 1.0f ) {
			float const dx = column - task->wavefrom, dy = row - ROWS / 2.0f;
			float const away = fabsf ( sqrtf ( dx * dx + dy * dy ) - radius );
			mix = std::max ( 0.0f, 1.0f - away / 5.0f ) * ( 1.0f - age * 0.6f );
		}

		float const white = mix > 0.75f ? ( mix - 0.75f ) * 2.0f : 0.0f;
		glColor4f ( std::min ( 1.0f, colour [0] * light * ( 1 - mix ) + wavecolour [0] * mix + white ),
					std::min ( 1.0f, colour [1] * light * ( 1 - mix ) + wavecolour [1] * mix + white ),
					std::min ( 1.0f, colour [2] * light * ( 1 - mix ) + wavecolour [2] * mix + white ), 1.0f );

		int const x = button->x + EDGE + column * PITCH, y = button->y + EDGE + row * PITCH;
		glVertex2i ( x, y );
		glVertex2i ( x, y + PITCH - 1 );
		glVertex2i ( x + PITCH - 1, y + PITCH - 1 );
		glVertex2i ( x + PITCH - 1, y );

	}
	glEnd ();
	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );

}
