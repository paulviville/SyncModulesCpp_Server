cmake_minimum_required( VERSION 3.16 )
project( SyncModulesCpp_Server LANGUAGES CXX )

option( SYNCMODULES_SERVER_TLS "wss:// support ( IXWebSocket with mbedTLS / OpenSSL / SChannel )" OFF )

include( FetchContent )

### SyncModulesCpp, git submodule, with the nlohmann adapter
set( SYNCMODULES_NLOHMANN ON CACHE BOOL "" FORCE )
add_subdirectory( SyncModulesCpp )

### IXWebSocket, patched to close on any CLOSE answer ( see cmake/PatchIXWebSocket.cmake )
set( USE_TLS ${SYNCMODULES_SERVER_TLS} CACHE BOOL "" FORCE )
set( USE_ZLIB OFF CACHE BOOL "" FORCE )
FetchContent_Declare( ixwebsocket
	GIT_REPOSITORY https://github.com/machinezone/IXWebSocket.git
	GIT_TAG v11.4.5
	GIT_SHALLOW TRUE
	PATCH_COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=<SOURCE_DIR> -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/PatchIXWebSocket.cmake )
FetchContent_MakeAvailable( ixwebsocket )

### server: port of JS/SyncModules_Server
add_executable( Server
	src/Instance.cpp
	src/InstancesRegistry.cpp
	src/ServerManager.cpp
	src/ServerNetwork.cpp
	src/main.cpp )
target_compile_features( Server PRIVATE cxx_std_17 )
target_link_libraries( Server PRIVATE SyncModules::Nlohmann ixwebsocket )
if ( SYNCMODULES_SERVER_TLS )
	target_compile_definitions( Server PRIVATE SYNCMODULES_SERVER_TLS )
endif ( )
