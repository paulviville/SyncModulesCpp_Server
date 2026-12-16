#include "ServerManager.hpp"

#include <iostream>

#include <SyncModules/Json/NlohmannPayload.hpp>

using namespace SyncModules;

ServerManager::ServerManager ( ) {
	_broadcastFn = _serverNetwork.broadcast( );
	_instancesRegistry.setOutputFn( [ this ] ( const std::vector< std::string >& clientUUIDs, const Payload& payload ) {
		const std::string message = createMessage( Scopes::system, payload );
		_broadcastFn( clientUUIDs, message );
	} );

	_instancesRegistry.setInstanceOutputFn( [ this ] ( const std::vector< std::string >& clientUUIDs, const Payload& payload ) {
		const std::string message = createMessage( Scopes::module, payload );
		_broadcastFn( clientUUIDs, message );
	} );

	_serverNetwork.setSystemCallbacks( {
		[ this ] ( const std::string& userUUID ) {
			_users.insert( userUUID );
			_instancesRegistry.addUser( userUUID );
		},
		[ this ] ( const std::string& userUUID ) {
			_users.erase( userUUID );
			_instancesRegistry.removeUser( userUUID );
		},
		[ this ] ( const std::string& userUUID, const std::string& message ) { onMessage( userUUID, message ); },
	} );

	_instancesRegistry.addInstance( std::string( DEFAULT_INSTANCE_UUID ) );
}

bool ServerManager::start ( const ServerNetwork::Config& config ) {
	return _serverNetwork.start( config );
}

void ServerManager::shutdown ( ) {
	_serverNetwork.shutdown( );
}

std::string ServerManager::createMessage ( const char* scope, const Payload& payload, const std::string& senderUUID ) {
	nlohmann::ordered_json messageData = nlohmann::ordered_json::object( );
	messageData[ "scope" ] = scope;
	messageData[ "senderUUID" ] = senderUUID;
	messageData[ "payload" ] = NlohmannPayload::toJson( payload );

	/// invalid UTF-8 replaced instead of throwing
	return messageData.dump( -1, ' ', false, nlohmann::ordered_json::error_handler_t::replace );
}

void ServerManager::onMessage ( const std::string& userUUID, const std::string& message ) {
	const nlohmann::ordered_json messageData = nlohmann::ordered_json::parse( message, nullptr, false );
	if ( messageData.is_discarded( ) ) {
		std::cerr << "ServerManager - " << userUUID << " - message is not JSON, ignored" << std::endl;
		return;
	}

	/// payload: any JS object ( arrays included ), never null
	const bool isObject = messageData.is_object( );
	if ( !isObject || !messageData.contains( "payload" ) || !( messageData[ "payload" ].is_object( ) || messageData[ "payload" ].is_array( ) ) ) {
		std::cerr << "ServerManager - " << userUUID << " - message without payload, ignored" << std::endl;
		return;
	}

	const Payload payload = NlohmannPayload::toPayload( messageData[ "payload" ] );
	const auto scope = messageData.find( "scope" );
	const std::string scopeName = scope == messageData.end( ) ? "undefined" : scope->is_string( ) ? scope->get< std::string >( ) : scope->dump( );

	if ( scope != messageData.end( ) && scope->is_string( ) && scopeName == Scopes::system ) {
		_instancesRegistry.input( payload, userUUID );
	}
	else if ( scope != messageData.end( ) && scope->is_string( ) && scopeName == Scopes::module ) {
		onModuleMessage( userUUID, payload );
	}
	else {
		std::cerr << "ServerManager - " << userUUID << " - unknown scope " << scopeName << ", ignored" << std::endl;
	}
}

void ServerManager::onModuleMessage ( const std::string& senderUUID, const Payload& payload ) {
	Instance* instance = _instancesRegistry.userInstance( senderUUID );
	if ( instance == nullptr )
		return;

	instance->input( payload );

	/// transfer message to instance users
	const std::string message = createMessage( Scopes::module, payload, senderUUID );
	std::vector< std::string > targetUUIDs;
	for ( const std::string& userUUID : instance->users( ) ) {
		if ( userUUID != senderUUID ) {
			targetUUIDs.push_back( userUUID );
		}
	}
	_broadcastFn( targetUUIDs, message );
}
