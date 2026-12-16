### Patch of the fetched IXWebSocket v11.4.5 ( run as its PATCH_COMMAND, idempotent ).
###
### After the server sends a CLOSE frame ( 1008 on a failed identification ), IXWebSocket closes the TCP connection
### on the answer only if the peer echoes the same code AND reason. Browsers and Node echo the code alone, so the
### connection stayed open for kClosingMaximumWaitingDelayInMs ( 300 ms ), much later than with ws.
### RFC 6455 §5.5.1: once both CLOSE frames are exchanged, the TCP connection is closed, whatever their reason.

set( FILE "${SOURCE_DIR}/ixwebsocket/IXWebSocketTransport.cpp" )
file( READ "${FILE}" CONTENT )

set( ORIGINAL "bool identicalReason = _closeCode == code && getCloseReason() == reason;" )
set( PATCHED "bool identicalReason = true; /// SyncModulesCpp_Server patch, see cmake/PatchIXWebSocket.cmake" )

string( FIND "${CONTENT}" "${PATCHED}" ALREADY )
if ( ALREADY EQUAL -1 )
	string( FIND "${CONTENT}" "${ORIGINAL}" FOUND )
	if ( FOUND EQUAL -1 )
		message( FATAL_ERROR "PatchIXWebSocket: close handling not found, check the IXWebSocket version" )
	endif ( )
	string( REPLACE "${ORIGINAL}" "${PATCHED}" CONTENT "${CONTENT}" )
	file( WRITE "${FILE}" "${CONTENT}" )
endif ( )
