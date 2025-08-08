set( QUIC_BUILD_SHARED OFF )
FetchContent_Declare(
	msquic
	GIT_REPOSITORY https://github.com/microsoft/msquic.git
	GIT_TAG 4922536a9b0b5d1d5c14f907eb3bd0977201123d
)
FetchContent_MakeAvailable(msquic)
set( msquic_headers "${msquic_SOURCE_DIR}/src/inc" ) 

