# CMakeLists.txt netfun

cmake_minimum_required(VERSION 3.10)
project(quicexample LANGUAGES C)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)
include(ExternalProject)
set(BUILD_SHARED_LIBS OFF)

include( ${PROJECT_SOURCE_DIR}/cmake/msquic.cmake )
include( ${PROJECT_SOURCE_DIR}/cmake/numa.cmake )

add_executable(
	qserver
	src/quic/server/server.c
	src/quic/server/server_callbacks.c
	src/quic/common.c
)

target_link_libraries(
	qserver PRIVATE 
	msquic 
	-Wl,--whole-archive NUMA::numa -Wl,--no-whole-archive
)

target_include_directories(
	qserver PRIVATE 
  ${msquic_headers} 
  ${NUMA_INCLUDE_DIR}
)

target_compile_options(qserver PRIVATE -g)
target_link_options(qserver PRIVATE -fsanitize=address)

add_executable(
	qclient
	src/quic/client/client.c
	src/quic/client/client_conn_callback.c
	src/quic/client/client_stream_callback.c
	src/quic/client/client_send.c
	src/quic/common.c
)

target_link_libraries(
	qclient PRIVATE 
	msquic 
	-Wl,--whole-archive NUMA::numa -Wl,--no-whole-archive
)

target_include_directories(
	qclient PRIVATE 
	${msquic_headers} 
	${NUMA_INCLUDE_DIR}
)

target_compile_options(qclient PRIVATE -g)
target_link_options(qclient  PRIVATE -fsanitize=address)

