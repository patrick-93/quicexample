ExternalProject_Add(
    numactl_external
	URL https://github.com/numactl/numactl/releases/download/v2.0.19/numactl-2.0.19.tar.gz
    PREFIX ${CMAKE_BINARY_DIR}/external/numactl
    
    # Release tarballs come with configure pre-generated
    CONFIGURE_COMMAND 
        <SOURCE_DIR>/configure 
            --prefix=<INSTALL_DIR>
            --enable-static
            --disable-shared
            CC=${CMAKE_C_COMPILER}
    
    BUILD_COMMAND make -j${CMAKE_BUILD_PARALLEL_LEVEL}
    INSTALL_COMMAND make install
    
    BUILD_IN_SOURCE 0
    BUILD_BYPRODUCTS <INSTALL_DIR>/lib/libnuma.a
    LOG_CONFIGURE 1
    LOG_BUILD 1
    LOG_INSTALL 1
)

# Get installation paths
ExternalProject_Get_Property(numactl_external install_dir)
set(NUMA_STATIC_LIB ${install_dir}/lib/libnuma.a)
set(NUMA_INCLUDE_DIR ${install_dir}/include)

# Create imported target with system dependencies
add_library(NUMA::numa STATIC IMPORTED)
set_target_properties(NUMA::numa PROPERTIES
    IMPORTED_LOCATION ${NUMA_STATIC_LIB}
    INTERFACE_INCLUDE_DIRECTORIES ${NUMA_INCLUDE_DIR}
    IMPORTED_LINK_INTERFACE_LANGUAGES "C"
    # Add system dependencies that numa needs
    INTERFACE_LINK_LIBRARIES "${CMAKE_DL_LIBS};pthread;m"
)

# Ensure the library file exists before CMake tries to use it
add_dependencies(NUMA::numa numactl_external)
file(MAKE_DIRECTORY ${NUMA_INCLUDE_DIR})

# CRITICAL: Make msquic depend on numa since msquic uses numa functions
# This ensures numa is available when msquic is built
add_dependencies(msquic numactl_external)

