#pragma once

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <SyncModules/Core/Payload.hpp>

#include "Instance.hpp"

/**
 * Instances and the instance of each connected user ( one at most ), port of InstancesRegistry.js.
 *
 * SYSTEM payloads `{ command, data }`:
 * - INSTANCE_ADD `{ instanceUUID }`, INSTANCE_REMOVE `{ instanceUUID }`: answered to every user with INSTANCE_LIST,
 * - INSTANCE_JOIN `{ instanceUUID }`, INSTANCE_LEAVE `{ instanceUUID }`: for the sending user,
 * - INSTANCE_CLEAR `{ instanceUUID }`: removes every module of the instance,
 * - INSTANCE_LIST `{ instancesList }`: sent by the server on connection and after add / remove.
 * Commands on unknown instances are ignored with a warning.
 * An instance UUID that is not a string is the JS `undefined`: never an instance.
 */
class InstancesRegistry {
public:
	struct Commands {
		static constexpr const char* instanceList = "INSTANCE_LIST";
		static constexpr const char* instanceAdd = "INSTANCE_ADD";
		static constexpr const char* instanceRemove = "INSTANCE_REMOVE";
		static constexpr const char* instanceJoin = "INSTANCE_JOIN";
		static constexpr const char* instanceLeave = "INSTANCE_LEAVE";
		static constexpr const char* instanceClear = "INSTANCE_CLEAR";
	};

	/// optional string: std::nullopt is the JS undefined
	using OptionalUUID = std::optional< std::string >;
	/// sends SYSTEM / MODULE payloads to users
	using OutputFn = std::function< void ( const std::vector< std::string >& userUUIDs, const SyncModules::Payload& payload ) >;

	InstancesRegistry ( );

	/**
	 * @param outputFn - sends SYSTEM payloads
	 */
	void setOutputFn ( OutputFn outputFn );

	/**
	 * @param instanceOutputFn - sends MODULE payloads of the instances
	 */
	void setInstanceOutputFn ( OutputFn instanceOutputFn );

	/**
	 * Creates an instance. An existing instance is kept as is.
	 * @param instanceUUID
	 * @returns {Instance*} nullptr if the UUID is invalid
	 */
	Instance* addInstance ( const OptionalUUID& instanceUUID );

	/**
	 * Removes an instance, its users leave it first.
	 * @param instanceUUID
	 */
	void removeInstance ( const OptionalUUID& instanceUUID );

	/**
	 * Adds a user to an instance and sends it the instance state. Leaves its current instance first.
	 * @param instanceUUID
	 * @param userUUID
	 */
	void joinInstance ( const OptionalUUID& instanceUUID, const std::string& userUUID );

	/**
	 * @param instanceUUID
	 * @param userUUID
	 */
	void leaveInstance ( const OptionalUUID& instanceUUID, const std::string& userUUID );

	/**
	 * Removes every module of an instance ( synced to its users ).
	 * @param instanceUUID
	 */
	void clearInstance ( const OptionalUUID& instanceUUID );

	/**
	 * Registers a connected user ( in no instance ) and sends it the instances list.
	 * @param userUUID
	 */
	void addUser ( const std::string& userUUID );

	/**
	 * Unregisters a disconnected user, leaving its instance.
	 * @param userUUID
	 */
	void removeUser ( const std::string& userUUID );

	/**
	 * @param instanceUUID
	 * @returns {std::vector<std::string>}
	 */
	std::vector< std::string > instanceUsers ( const std::string& instanceUUID ) const;

	/**
	 * @param userUUID
	 * @returns {Instance*} nullptr if the user is in no instance
	 */
	Instance* userInstance ( const std::string& userUUID ) const;

	/** @returns {std::vector<std::string>} instance UUIDs in creation order */
	const std::vector< std::string >& instancesList ( ) const;

	/**
	 * Applies a SYSTEM payload sent by a user.
	 * @param payload - `{ command, data }`
	 * @param userUUID - sender
	 */
	void input ( const SyncModules::Payload& payload, const std::string& userUUID );

	/**
	 * @param command
	 * @param data
	 * @param usersUUID - every connected user if omitted
	 */
	void output ( const std::string& command, const SyncModules::Payload& data, std::optional< std::vector< std::string > > usersUUID = std::nullopt ) const;

	/**
	 * @param usersUUID - every connected user if omitted
	 */
	void outputInstancesList ( std::optional< std::vector< std::string > > usersUUID = std::nullopt ) const;

private:
	using CommandCallback = std::function< void ( const SyncModules::Payload& data, const std::string& userUUID ) >;

	/**
	 * @param instanceUUID
	 * @param caller - for the warning
	 * @returns {Instance*} nullptr if unknown
	 */
	Instance* instance ( const OptionalUUID& instanceUUID, const std::string& caller ) const;

	/**
	 * @param data - command data
	 * @returns {OptionalUUID} data.instanceUUID if a string
	 */
	static OptionalUUID instanceUUIDOf ( const SyncModules::Payload& data );

	std::vector< std::string > _instancesOrder; /// creation order
	std::unordered_map< std::string, std::unique_ptr< Instance > > _instances; /// UUID -> Instance
	std::vector< std::string > _usersOrder; /// connection order
	std::unordered_map< std::string, OptionalUUID > _users; /// UUID -> instance UUID
	OutputFn _outputFn;
	OutputFn _instanceOutputFn;
	std::map< std::string, CommandCallback > _commandCallbacks;
};
