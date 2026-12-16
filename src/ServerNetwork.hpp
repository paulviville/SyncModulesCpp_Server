#pragma once

#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace ix {
class WebSocket;
class WebSocketServer;
}

/**
 * WebSocket server, port of ServerNetwork.js over IXWebSocket. A client identifies with a first message
 * `{ UUID }`, then its messages are passed to onMessage with that UUID. A callback that throws is
 * reported and never stops the server.
 *
 * IXWebSocket runs each connection on its own thread: every event is handled under one mutex, so the
 * callbacks run one at a time, as on the JS event loop.
 */
class ServerNetwork {
public:
	struct Closing {
		static constexpr int normal = 1000;
		static constexpr int shutdown = 1001;
		static constexpr int policyViolation = 1008;
		static constexpr int internalError = 1011;
	};

	/**
	 * - port: WebSocket port without https ( default 3000 )
	 * - https: serve wss on httpsPort ( default 443 ) with key and cert ( file paths, see HTTPSServer.js );
	 *   needs a build with SYNCMODULES_SERVER_TLS
	 */
	struct Config {
		int port = 3000;
		bool https = false;
		int httpsPort = 443;
		std::string key = "/etc/ssl/icos/icos.univ-reims.fr.key";
		std::string cert = "/etc/ssl/icos/Cert_bundle.pem";
	};

	/// client identified / client disconnected
	using ClientCallback = std::function< void ( const std::string& userUUID ) >;
	/// message from an identified client
	using MessageCallback = std::function< void ( const std::string& userUUID, const std::string& message ) >;

	struct SystemCallbacks {
		ClientCallback onNewClient;
		ClientCallback onClose;
		MessageCallback onMessage;
	};

	/// sends a message to clients
	using BroadcastFn = std::function< void ( const std::vector< std::string >& clientUUIDs, const std::string& message ) >;

	ServerNetwork ( );
	~ServerNetwork ( );

	ServerNetwork ( const ServerNetwork& ) = delete;
	ServerNetwork& operator= ( const ServerNetwork& ) = delete;

	/**
	 * Listens, the connections are handled on IXWebSocket threads.
	 * @param config
	 * @returns {bool} false if the server could not listen
	 */
	bool start ( const Config& config );

	/** Closes every connection with 1001 and stops the server. */
	void shutdown ( );

	/** @returns {BroadcastFn} to call from the callbacks only ( under the event mutex ) */
	BroadcastFn broadcast ( );

	/** @param callbacks */
	void setSystemCallbacks ( SystemCallbacks callbacks );

private:
	/// a connection: pending its `{ UUID }`, identified, or rejected
	struct Connection {
		enum class State { pending, identified, rejected };
		State state = State::pending;
		std::string UUID;
		ix::WebSocket* socket = nullptr;
	};

	/**
	 * @param connectionId
	 * @param socket
	 * @param message - `{ UUID }`
	 */
	void handleIdentification ( const std::string& connectionId, ix::WebSocket& socket, const std::string& message );

	/**
	 * @param clientUUID
	 * @param connectionId - ignored if the UUID now belongs to another connection
	 */
	void handleClose ( const std::string& clientUUID, const std::string& connectionId );

	/**
	 * Calls a callback, catching and reporting its exceptions.
	 * @param name - for the report
	 * @param call
	 */
	void callback ( const char* name, const std::function< void ( ) >& call );

	/**
	 * Sends to a client, ignored if it is not connected.
	 * @param clientUUID
	 * @param message
	 */
	void send ( const std::string& clientUUID, const std::string& message );

	std::unique_ptr< ix::WebSocketServer > _server;
	std::recursive_mutex _mutex; /// one event at a time, recursive: closing a socket may report it at once
	std::unordered_map< std::string, Connection > _connections; /// connection id -> connection
	std::unordered_map< std::string, std::string > _clients; /// UUID -> connection id
	SystemCallbacks _systemCallbacks;
};
