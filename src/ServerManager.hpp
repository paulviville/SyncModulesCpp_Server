#pragma once

#include <string>
#include <unordered_set>

#include <SyncModules/Core/Payload.hpp>

#include "InstancesRegistry.hpp"
#include "ServerNetwork.hpp"

/**
 * Routes client messages `{ scope, senderUUID, payload }`, port of ServerManager.js:
 * - SYSTEM payloads go to the InstancesRegistry,
 * - MODULE payloads are applied to the sender's instance and forwarded to its other users.
 * The sender is the identified connection; the senderUUID field of the message is ignored.
 * Malformed messages are ignored with a warning.
 */
class ServerManager {
public:
	struct Scopes {
		static constexpr const char* system = "SYSTEM";
		static constexpr const char* instance = "INSTANCE";
		static constexpr const char* module = "MODULE";
	};

	/// sender UUID of server messages, and UUID of the default instance joined by the clients
	static constexpr const char* SERVER_UUID = "00000000-0000-0000-0000-000000000000";
	static constexpr const char* DEFAULT_INSTANCE_UUID = "00000000-0000-0000-0000-000000000000";

	ServerManager ( );

	ServerManager ( const ServerManager& ) = delete;
	ServerManager& operator= ( const ServerManager& ) = delete;

	/**
	 * @param config - see ServerNetwork::start
	 * @returns {bool} false if the server could not start
	 */
	bool start ( const ServerNetwork::Config& config );

	/** Closes every connection and stops the server. */
	void shutdown ( );

private:
	/**
	 * @param scope
	 * @param payload
	 * @param senderUUID
	 * @returns {std::string} JSON message
	 */
	static std::string createMessage ( const char* scope, const SyncModules::Payload& payload, const std::string& senderUUID = SERVER_UUID );

	/**
	 * @param userUUID - identified sender
	 * @param message
	 */
	void onMessage ( const std::string& userUUID, const std::string& message );

	/**
	 * @param senderUUID
	 * @param payload
	 */
	void onModuleMessage ( const std::string& senderUUID, const SyncModules::Payload& payload );

	ServerNetwork _serverNetwork;
	InstancesRegistry _instancesRegistry;
	std::unordered_set< std::string > _users; /// UUID
	ServerNetwork::BroadcastFn _broadcastFn;
};
