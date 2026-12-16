#include "ServerNetwork.hpp"

#include <exception>
#include <iostream>

#include <ixwebsocket/IXNetSystem.h>
#include <ixwebsocket/IXWebSocket.h>
#include <ixwebsocket/IXWebSocketServer.h>
#include <nlohmann/json.hpp>

namespace {

/// max simultaneous connections, ws has no limit
constexpr std::size_t MAX_CONNECTIONS = 1024;

}

ServerNetwork::ServerNetwork ( ) {
	ix::initNetSystem( );
}

ServerNetwork::~ServerNetwork ( ) {
	if ( _server ) {
		_server->stop( );
	}
	ix::uninitNetSystem( );
}

bool ServerNetwork::start ( const Config& config ) {
	const int port = config.https ? config.httpsPort : config.port;

	/// every interface, as ws
	_server = std::make_unique< ix::WebSocketServer >( port, "0.0.0.0", ix::SocketServer::kDefaultTcpBacklog, MAX_CONNECTIONS );
	_server->disablePerMessageDeflate( );

	if ( config.https ) {
#ifdef SYNCMODULES_SERVER_TLS
		ix::SocketTLSOptions tlsOptions;
		tlsOptions.tls = true;
		tlsOptions.keyFile = config.key;
		tlsOptions.certFile = config.cert;
		tlsOptions.caFile = "NONE"; /// clients do not present certificates
		_server->setTLSOptions( tlsOptions );
#else
		std::cerr << "ServerNetwork - https needs a build with SYNCMODULES_SERVER_TLS" << std::endl;
		return false;
#endif
	}

	_server->setOnClientMessageCallback( [ this ] ( std::shared_ptr< ix::ConnectionState > connectionState, ix::WebSocket& socket, const ix::WebSocketMessagePtr& message ) {
		const std::string& connectionId = connectionState->getId( );
		std::lock_guard< std::recursive_mutex > lock( _mutex );

		switch ( message->type ) {
			case ix::WebSocketMessageType::Open:
				_connections[ connectionId ] = Connection{ Connection::State::pending, { }, &socket };
				break;
			case ix::WebSocketMessageType::Message: {
				auto connection = _connections.find( connectionId );
				if ( connection == _connections.end( ) )
					break;

				switch ( connection->second.state ) {
					case Connection::State::pending:
						handleIdentification( connectionId, socket, message->str );
						break;
					case Connection::State::identified: {
						const std::string UUID = connection->second.UUID;
						callback( "onMessage", [ & ] ( ) {
							if ( _systemCallbacks.onMessage )
								_systemCallbacks.onMessage( UUID, message->str );
						} );
						break;
					}
					default:
						break;
				}
				break;
			}
			case ix::WebSocketMessageType::Close: {
				auto connection = _connections.find( connectionId );
				if ( connection == _connections.end( ) )
					break;

				const Connection closed = connection->second;
				_connections.erase( connection );
				if ( closed.state == Connection::State::identified ) {
					handleClose( closed.UUID, connectionId );
				}
				break;
			}
			case ix::WebSocketMessageType::Error:
				std::cerr << "ServerNetwork - socket error " << message->errorInfo.reason << std::endl;
				break;
			default:
				break;
		}
	} );

	const auto listening = _server->listen( );
	if ( !listening.first ) {
		std::cerr << "ServerNetwork - server error " << listening.second << std::endl;
		return false;
	}
	_server->start( );

	if ( config.https ) {
		std::cout << "HTTPS server running on port " << port << std::endl;
	}
	else {
		std::cout << "ServerNetwork - listening on " << port << std::endl;
	}
	return true;
}

void ServerNetwork::handleIdentification ( const std::string& connectionId, ix::WebSocket& socket, const std::string& message ) {
	Connection& connection = _connections[ connectionId ];

	nlohmann::json data = nlohmann::json::parse( message, nullptr, false );
	if ( !data.is_object( ) || !data.contains( "UUID" ) || !data[ "UUID" ].is_string( ) ) {
		std::cout << "ServerNetwork - client failed to identify" << std::endl;
		connection.state = Connection::State::rejected;
		socket.close( Closing::policyViolation, "Identification required { UUID }" );
		return;
	}

	const std::string UUID = data[ "UUID" ].get< std::string >( );

	/// same UUID reconnecting: the previous connection is closed first
	auto previous = _clients.find( UUID );
	if ( previous != _clients.end( ) ) {
		const std::string previousId = previous->second;
		handleClose( UUID, previousId );

		auto previousConnection = _connections.find( previousId );
		if ( previousConnection != _connections.end( ) ) {
			previousConnection->second.state = Connection::State::rejected;
			previousConnection->second.socket->close( Closing::policyViolation, "Replaced by a new connection" );
		}
	}

	std::cout << "ServerNetwork - client identified " << UUID << std::endl;
	connection.state = Connection::State::identified;
	connection.UUID = UUID;
	_clients[ UUID ] = connectionId;
	callback( "onNewClient", [ & ] ( ) {
		if ( _systemCallbacks.onNewClient )
			_systemCallbacks.onNewClient( UUID );
	} );
}

void ServerNetwork::handleClose ( const std::string& clientUUID, const std::string& connectionId ) {
	auto client = _clients.find( clientUUID );
	if ( client == _clients.end( ) || client->second != connectionId )
		return;

	std::cout << "ServerNetwork - client closed " << clientUUID << std::endl;

	_clients.erase( client );
	callback( "onClose", [ & ] ( ) {
		if ( _systemCallbacks.onClose )
			_systemCallbacks.onClose( clientUUID );
	} );
}

void ServerNetwork::callback ( const char* name, const std::function< void ( ) >& call ) {
	try {
		call( );
	} catch ( const std::exception& error ) {
		std::cerr << "ServerNetwork - " << name << " failed " << error.what( ) << std::endl;
	} catch ( ... ) {
		std::cerr << "ServerNetwork - " << name << " failed" << std::endl;
	}
}

void ServerNetwork::shutdown ( ) {
	if ( !_server )
		return;

	{
		std::lock_guard< std::recursive_mutex > lock( _mutex );
		for ( const auto& client : _server->getClients( ) ) {
			client->close( Closing::shutdown, "Server shutting down" );
		}
	}

	_server->stop( );
}

void ServerNetwork::send ( const std::string& clientUUID, const std::string& message ) {
	auto client = _clients.find( clientUUID );
	if ( client == _clients.end( ) )
		return;

	auto connection = _connections.find( client->second );
	if ( connection == _connections.end( ) || connection->second.socket->getReadyState( ) != ix::ReadyState::Open )
		return;

	connection->second.socket->sendText( message );
}

ServerNetwork::BroadcastFn ServerNetwork::broadcast ( ) {
	return [ this ] ( const std::vector< std::string >& clientUUIDs, const std::string& message ) {
		for ( const std::string& clientUUID : clientUUIDs ) {
			send( clientUUID, message );
		}
	};
}

void ServerNetwork::setSystemCallbacks ( SystemCallbacks callbacks ) {
	_systemCallbacks = std::move( callbacks );
}
