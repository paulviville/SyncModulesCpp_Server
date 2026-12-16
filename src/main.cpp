/// Server [port=3000] [https=true] [httpsPort=443] [key=path] [cert=path]
/// port of index.js: values are read as JSON ( numbers, booleans ), plain strings otherwise ( paths )

#include <atomic>
#include <chrono>
#include <csignal>
#include <iostream>
#include <string>
#include <thread>

#include <nlohmann/json.hpp>

#include "ServerManager.hpp"

namespace {

std::atomic< bool > stopRequested{ false };

void onSignal ( int ) {
	stopRequested = true;
}

/**
 * @param config - JSON object of the arguments
 * @param name
 * @param fallback
 * @returns {int} the number argument, fallback if absent or not a number
 */
int intArgument ( const nlohmann::json& config, const char* name, int fallback ) {
	return config.contains( name ) && config[ name ].is_number( ) ? config[ name ].get< int >( ) : fallback;
}

/**
 * @param config
 * @param name
 * @param fallback
 * @returns {std::string} the argument as text ( a JSON value is dumped ), fallback if absent
 */
std::string stringArgument ( const nlohmann::json& config, const char* name, const std::string& fallback ) {
	if ( !config.contains( name ) )
		return fallback;
	return config[ name ].is_string( ) ? config[ name ].get< std::string >( ) : config[ name ].dump( );
}

}

int main ( int argc, char* argv[ ] ) {
	nlohmann::json config = nlohmann::json::object( );
	for ( int i = 1; i < argc; ++i ) {
		const std::string arg = argv[ i ];
		const std::size_t separator = arg.find( '=' );

		if ( separator == std::string::npos ) {
			std::cerr << "WARNING: poorly formatted argument " << arg << std::endl;
			continue;
		}

		const std::string argName = arg.substr( 0, separator );
		const std::string argValue = arg.substr( separator + 1 );
		nlohmann::json value = nlohmann::json::parse( argValue, nullptr, false );
		config[ argName ] = value.is_discarded( ) ? nlohmann::json( argValue ) : value;
	}

	ServerNetwork::Config networkConfig;
	networkConfig.port = intArgument( config, "port", networkConfig.port );
	networkConfig.https = config.contains( "https" ) && config[ "https" ].is_boolean( ) && config[ "https" ].get< bool >( );
	networkConfig.httpsPort = intArgument( config, "httpsPort", networkConfig.httpsPort );
	networkConfig.key = stringArgument( config, "key", networkConfig.key );
	networkConfig.cert = stringArgument( config, "cert", networkConfig.cert );

	ServerManager serverManager;
	if ( !serverManager.start( networkConfig ) )
		return 1;

	std::signal( SIGINT, onSignal );
	std::signal( SIGTERM, onSignal );
	while ( !stopRequested ) {
		std::this_thread::sleep_for( std::chrono::milliseconds( 100 ) );
	}

	serverManager.shutdown( );
	return 0;
}
