#include "stdafx.h"

#include "app/app.h"

#include "lib/synchronizer/plugin/plugin.h"
#include "lib/synchronizer/plugin/sqlite_plugin.h"


Plugin::Plugin ()
{
}

Plugin::~Plugin ()
{
}

Plugin *Plugin::newPlugin ( size_t newtype )
{

	Plugin *plugin = NULL;

	switch ( newtype ) {

		case PLUGIN_SQLITE :
			plugin = new sqlite_plugin ();
			plugin->type = newtype;
			break;

		default :
			App::Output ( "plugin type invalid" );

	}

	return plugin;

}

char const *Plugin::getExtension ( size_t type )
{

	switch ( type ) {

		case PLUGIN_SQLITE :	return sqlite_plugin::fileExtension ();

		default :
			App::Output ( "plugin type invalid" );
			return NULL;

	}

}
