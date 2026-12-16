#include "InstancesRegistry.hpp"

#include <algorithm>
#include <iostream>

using namespace SyncModules;

namespace {

/**
 * @param UUID
 * @returns {std::string} the UUID, "undefined" if absent ( JS template string )
 */
std::string describe ( const InstancesRegistry::OptionalUUID& UUID ) {
	return UUID.value_or( "undefined" );
}

}

InstancesRegistry::InstancesRegistry ( ) {
	_commandCallbacks = {
		{ Commands::instanceAdd, [ this ] ( const Payload& data, const std::string& ) {
			addInstance( instanceUUIDOf( data ) );
			outputInstancesList( );
		} },
		{ Commands::instanceRemove, [ this ] ( const Payload& data, const std::string& ) {
			removeInstance( instanceUUIDOf( data ) );
			outputInstancesList( );
		} },
		{ Commands::instanceJoin, [ this ] ( const Payload& data, const std::string& userUUID ) {
			joinInstance( instanceUUIDOf( data ), userUUID );
		} },
		{ Commands::instanceLeave, [ this ] ( const Payload& data, const std::string& userUUID ) {
			leaveInstance( instanceUUIDOf( data ), userUUID );
		} },
		{ Commands::instanceClear, [ this ] ( const Payload& data, const std::string& ) {
			clearInstance( instanceUUIDOf( data ) );
		} },
	};
}

void InstancesRegistry::setOutputFn ( OutputFn outputFn ) {
	_outputFn = std::move( outputFn );
}

void InstancesRegistry::setInstanceOutputFn ( OutputFn instanceOutputFn ) {
	_instanceOutputFn = std::move( instanceOutputFn );
}

Instance* InstancesRegistry::addInstance ( const OptionalUUID& instanceUUID ) {
	if ( !instanceUUID ) {
		std::cerr << "InstancesRegistry - addInstance - invalid instance UUID undefined" << std::endl;
		return nullptr;
	}

	auto existing = _instances.find( *instanceUUID );
	if ( existing != _instances.end( ) ) {
		return existing->second.get( );
	}

	std::cout << "InstancesRegistry - addInstance " << *instanceUUID << std::endl;

	auto instance = std::make_unique< Instance >( *instanceUUID );
	instance->setOutputFn( _instanceOutputFn );
	Instance* pointer = instance.get( );
	_instances.emplace( *instanceUUID, std::move( instance ) );
	_instancesOrder.push_back( *instanceUUID );
	return pointer;
}

void InstancesRegistry::removeInstance ( const OptionalUUID& instanceUUID ) {
	Instance* instance = this->instance( instanceUUID, "removeInstance" );
	if ( instance == nullptr )
		return;

	std::cout << "InstancesRegistry - removeInstance " << *instanceUUID << std::endl;

	const std::vector< std::string > users = instance->users( ); /// copy: leaving edits the list
	for ( const std::string& userUUID : users ) {
		leaveInstance( instanceUUID, userUUID );
	}
	_instances.erase( *instanceUUID );
	_instancesOrder.erase( std::remove( _instancesOrder.begin( ), _instancesOrder.end( ), *instanceUUID ), _instancesOrder.end( ) );
}

void InstancesRegistry::joinInstance ( const OptionalUUID& instanceUUID, const std::string& userUUID ) {
	Instance* instance = this->instance( instanceUUID, "joinInstance" );
	if ( instance == nullptr )
		return;

	std::cout << "InstancesRegistry - joinInstance " << *instanceUUID << " " << userUUID << std::endl;

	auto user = _users.find( userUUID );
	if ( user != _users.end( ) && user->second && *user->second != *instanceUUID ) {
		const OptionalUUID currentUUID = user->second;
		leaveInstance( currentUUID, userUUID );
	}

	if ( _users.find( userUUID ) == _users.end( ) ) {
		_usersOrder.push_back( userUUID );
	}
	_users[ userUUID ] = instanceUUID;
	instance->addUser( userUUID );
}

void InstancesRegistry::leaveInstance ( const OptionalUUID& instanceUUID, const std::string& userUUID ) {
	auto user = _users.find( userUUID );
	if ( user != _users.end( ) && user->second == instanceUUID ) {
		user->second = std::nullopt;
	}

	Instance* instance = this->instance( instanceUUID, "leaveInstance" );
	if ( instance == nullptr )
		return;

	std::cout << "InstancesRegistry - leaveInstance " << *instanceUUID << " " << userUUID << std::endl;

	instance->removeUser( userUUID );
}

void InstancesRegistry::clearInstance ( const OptionalUUID& instanceUUID ) {
	Instance* instance = this->instance( instanceUUID, "clearInstance" );
	if ( instance == nullptr )
		return;

	std::cout << "InstancesRegistry - clearInstance " << *instanceUUID << std::endl;

	instance->clearModules( );
}

void InstancesRegistry::addUser ( const std::string& userUUID ) {
	if ( _users.find( userUUID ) == _users.end( ) ) {
		_usersOrder.push_back( userUUID );
	}
	_users[ userUUID ] = std::nullopt;
	outputInstancesList( std::vector< std::string >{ userUUID } );
}

void InstancesRegistry::removeUser ( const std::string& userUUID ) {
	auto user = _users.find( userUUID );
	if ( user != _users.end( ) && user->second ) {
		const OptionalUUID instanceUUID = user->second;
		leaveInstance( instanceUUID, userUUID );
	}

	_users.erase( userUUID );
	_usersOrder.erase( std::remove( _usersOrder.begin( ), _usersOrder.end( ), userUUID ), _usersOrder.end( ) );
}

std::vector< std::string > InstancesRegistry::instanceUsers ( const std::string& instanceUUID ) const {
	auto instance = _instances.find( instanceUUID );
	return instance == _instances.end( ) ? std::vector< std::string >{ } : instance->second->users( );
}

Instance* InstancesRegistry::userInstance ( const std::string& userUUID ) const {
	auto user = _users.find( userUUID );
	if ( user == _users.end( ) || !user->second )
		return nullptr;

	auto instance = _instances.find( *user->second );
	return instance == _instances.end( ) ? nullptr : instance->second.get( );
}

const std::vector< std::string >& InstancesRegistry::instancesList ( ) const {
	return _instancesOrder;
}

void InstancesRegistry::input ( const Payload& payload, const std::string& userUUID ) {
	const Payload command = payload.is_object( ) ? payload.value( "command", Payload( ) ) : Payload( );
	const Payload data = payload.is_object( ) ? payload.value( "data", Payload( ) ) : Payload( );

	auto callback = command.is_string( ) ? _commandCallbacks.find( command.get< std::string >( ) ) : _commandCallbacks.end( );
	if ( callback != _commandCallbacks.end( ) ) {
		callback->second( data, userUUID );
	}
	else {
		std::cerr << "InstancesRegistry - has no handler for " << ( command.is_string( ) ? command.get< std::string >( ) : command.is_null( ) ? "undefined" : command.dump( ) ) << std::endl;
	}
}

void InstancesRegistry::output ( const std::string& command, const Payload& data, std::optional< std::vector< std::string > > usersUUID ) const {
	if ( !_outputFn )
		return;

	Payload payload = Payload::object( );
	payload[ "command" ] = command;
	payload[ "data" ] = data;
	_outputFn( usersUUID.value_or( _usersOrder ), payload );
}

void InstancesRegistry::outputInstancesList ( std::optional< std::vector< std::string > > usersUUID ) const {
	Payload instancesList = Payload::array( );
	for ( const std::string& instanceUUID : _instancesOrder ) {
		instancesList.push_back( instanceUUID );
	}

	Payload data = Payload::object( );
	data[ "instancesList" ] = instancesList;
	output( Commands::instanceList, data, std::move( usersUUID ) );
}

Instance* InstancesRegistry::instance ( const OptionalUUID& instanceUUID, const std::string& caller ) const {
	Instance* instance = nullptr;
	if ( instanceUUID ) {
		auto found = _instances.find( *instanceUUID );
		instance = found == _instances.end( ) ? nullptr : found->second.get( );
	}

	if ( instance == nullptr ) {
		std::cerr << "InstancesRegistry - " << caller << " - unknown instance " << describe( instanceUUID ) << std::endl;
	}
	return instance;
}

InstancesRegistry::OptionalUUID InstancesRegistry::instanceUUIDOf ( const Payload& data ) {
	if ( !data.is_object( ) || !data.contains( "instanceUUID" ) || !data[ "instanceUUID" ].is_string( ) )
		return std::nullopt;

	return data[ "instanceUUID" ].get< std::string >( );
}
