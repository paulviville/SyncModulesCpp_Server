#include "Instance.hpp"

#include <algorithm>
#include <exception>
#include <iostream>

using namespace SyncModules;

Instance::Instance ( std::string UUID )
	: _UUID( std::move( UUID ) ),
	_moduleRegistry( [ this ] ( const Payload& payload ) { output( _usersUUID, payload ); } ) {
}

void Instance::setOutputFn ( OutputFn outputFn ) {
	_outputFn = std::move( outputFn );
}

void Instance::addUser ( const std::string& userUUID ) {
	if ( std::find( _usersUUID.begin( ), _usersUUID.end( ), userUUID ) == _usersUUID.end( ) ) {
		_usersUUID.push_back( userUUID );
	}
	log( );

	outputState( userUUID );
}

void Instance::removeUser ( const std::string& userUUID ) {
	_usersUUID.erase( std::remove( _usersUUID.begin( ), _usersUUID.end( ), userUUID ), _usersUUID.end( ) );
	log( );
}

const std::vector< std::string >& Instance::users ( ) const {
	return _usersUUID;
}

void Instance::log ( ) const {
	std::string users;
	for ( const std::string& userUUID : _usersUUID ) {
		users += ( users.empty( ) ? "" : ", " ) + userUUID;
	}
	std::cout << "instance " << _UUID << " - users: " << ( users.empty( ) ? "none" : users ) << std::endl;
}

const std::string& Instance::UUID ( ) const {
	return _UUID;
}

void Instance::input ( const Payload& payload ) {
	try {
		_moduleRegistry.route( payload );
	} catch ( const std::exception& error ) {
		std::cerr << "Instance " << _UUID << " - input failed: " << error.what( ) << std::endl;
	}
}

void Instance::output ( const std::vector< std::string >& userUUIDs, const Payload& payload ) const {
	if ( _outputFn ) {
		_outputFn( userUUIDs, payload );
	}
}

void Instance::outputState ( const std::string& userUUID ) const {
	/// registry SET_STATE first, then one per module
	for ( const Payload& state : _moduleRegistry.outputStates( ) ) {
		output( { userUUID }, state );
	}
}

void Instance::clearModules ( ) {
	for ( const std::string& moduleUUID : _moduleRegistry.modulesList( ) ) {
		if ( moduleUUID == _moduleRegistry.UUID( ) )
			continue;

		_moduleRegistry.removeModule( moduleUUID, true );
	}
}
