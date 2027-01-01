
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/serialise.h"

#include "game/data/data.h"

#include "world/computer/computerhardware.h"
#include "world/generator/numbergenerator.h"

#include "mmgr.h"

static CrissCross::System::Mutex m;


Hardware::Hardware ()
{

	strncpy ( name, "", sizeof ( name ) );
	value = 0;
	cost = 0;
	durability = 100;
	fucked = false;
	defective = false;
	TYPE = 0;

}

int Hardware::GetOBJECTID () const
{

	return OID_HARDWARE;

}

Hardware::Hardware ( char const *newname )
{

	UplinkAssert ( newname );
	ComputerUpgrade const *copyfrom = GetHardwareUpgrade ( newname );
	UplinkAssert ( copyfrom );

	value = copyfrom->data;
	cost = copyfrom->cost;
	TYPE = copyfrom->TYPE;
	durability = 100;
	defective = ( NumberGenerator::RandomNumber ( 100 ) < 5 );
	fucked = false;

	strncpy ( name, newname, sizeof ( name ) );

}

void Hardware::setName ( char const *newname )
{

	CrissCross::System::MutexHolder lock ( &m );
	strncpy ( name, newname, sizeof ( name ) );
	Dirty ();

}

char const *Hardware::getName () const
{

	return name;

}

int Hardware::GetMeanValue () const
{

	if ( durability == 0 ) return 0;

	if ( durability <= 10 && TYPE != 4 )
		return (int) ( durability * 0.1f * value );

	return value;

}

int Hardware::GetRepairCost () const
{

	if ( durability == 0 ) return cost;

	if ( durability <= 10 )
		return (int) ( ( 100.0f - durability ) * 0.4f * cost );

	return (int) ( ( 100.0f - durability ) * 0.1f * cost );

}

void Hardware::Wear ( int )
{
}

void Hardware::RepairItem ()
{
}

void Hardware::Load ( DataFormat *data )
{

	UplinkObject::Load ( data );

	char const *text = data->getData ( "name" );
	if ( !text ) name [0] = '\0';
	else UplinkStrncpy ( name, NewUnits ( text ).c_str (), sizeof ( name ) );

	TYPE = data->getInt ( "type" );
	value = data->getInt ( "value" );
	cost = data->getInt ( "cost" );
	durability = data->getInt ( "durability" );
	defective = ( data->getInt ( "defective" ) != 0 );
	fucked = ( data->getInt ( "fucked" ) != 0 );
	nextdecrement.SetDate ( data->getData ( "nextdecrement" ) );

}

DataFormat *Hardware::Save ( bool &children, bool &removed )
{

	CrissCross::System::MutexHolder lock ( &m );
	DataFormat *data = UplinkObject::Save ( children, removed );

	data->insert ( "name", name, DataFormat::TYPE_STRING );
	data->insert ( "type", TYPE );
	data->insert ( "value", value );
	data->insert ( "cost", cost );
	data->insert ( "durability", durability );
	data->insert ( "defective", defective );
	data->insert ( "fucked", fucked );
	data->insert ( "nextdecrement", nextdecrement.GetSaveString ().c_str (), DataFormat::TYPE_STRING );

	return data;

}

void Hardware::Update ()
{
}

