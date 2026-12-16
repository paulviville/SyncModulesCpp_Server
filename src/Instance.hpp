#pragma once

#include <functional>
#include <string>
#include <vector>

#include <SyncModules/SyncModules.hpp>

/**
 * One shared scene: the server copy of the modules and the users that joined it, port of Instance.js.
 * Module payloads from users are applied to the server copy, which is sent to users joining later.
 * SyncModules.hpp registers every module type, so the copy keeps each module state.
 */
class Instance {
public:
	/// sends module payloads to users
	using OutputFn = std::function< void ( const std::vector< std::string >& userUUIDs, const SyncModules::Payload& payload ) >;

	/**
	 * @param UUID
	 */
	explicit Instance ( std::string UUID );

	Instance ( const Instance& ) = delete;
	Instance& operator= ( const Instance& ) = delete;

	/**
	 * @param outputFn - sends module payloads to users
	 */
	void setOutputFn ( OutputFn outputFn );

	/**
	 * Adds a user and sends it the instance state.
	 * @param userUUID
	 */
	void addUser ( const std::string& userUUID );

	/** @param userUUID */
	void removeUser ( const std::string& userUUID );

	/** @returns {std::vector<std::string>} users in joining order */
	const std::vector< std::string >& users ( ) const;

	void log ( ) const;

	/** @returns {std::string} */
	const std::string& UUID ( ) const;

	/**
	 * Applies a module payload to the server copy. Unknown modules are ignored.
	 * A module that fails on the payload is reported, the payload is still forwarded ( as in JS ).
	 * @param payload - `{ moduleUUID, command, data }`
	 */
	void input ( const SyncModules::Payload& payload );

	/**
	 * @param userUUIDs
	 * @param payload
	 */
	void output ( const std::vector< std::string >& userUUIDs, const SyncModules::Payload& payload ) const;

	/**
	 * Sends the registry state, then the state of every module, to one user.
	 * @param userUUID
	 */
	void outputState ( const std::string& userUUID ) const;

	/**
	 * Removes every module, synced to the users.
	 */
	void clearModules ( );

private:
	std::string _UUID;
	std::vector< std::string > _usersUUID; /// insertion order, unique
	OutputFn _outputFn;
	SyncModules::ModulesRegistry _moduleRegistry;
};
