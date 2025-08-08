# https://github.com/numactl/numactl

# Build numactl from source
ExternalProject_Add(
    numactl_external
    GIT_REPOSITORY https://github.com/numactl/numactl.git
	GIT_TAG "3bc85e37d5a30da6790cb7e8bb488bb8f679170f"
	PREFIX ${CMAKE_BINARY_DIR}/external/numactl
    
    # Configure step - run autogen.sh and configure
    CONFIGURE_COMMAND 
        <SOURCE_DIR>/autogen.sh &&
        <SOURCE_DIR>/configure 
			--prefix=<INSTALL_DIR>
            --enable-static
            --disable-shared
            CC=${CMAKE_C_COMPILER}
            CXX=${CMAKE_CXX_COMPILER}
    
    # Build step
    BUILD_COMMAND make -j${CMAKE_BUILD_PARALLEL_LEVEL}
    
    # Install step
    INSTALL_COMMAND make install
    
    # Don't build in source directory
    BUILD_IN_SOURCE 0
    
    # Log output for debugging
    LOG_CONFIGURE 1
    LOG_BUILD 1
    LOG_INSTALL 1
)

# Get the install directory paths
ExternalProject_Get_Property(numactl_external install_dir)
message("numa 'install_dir' = ${install_dir}")
set(NUMA_INCLUDE_DIR ${install_dir}/include)
set(NUMA_LIBRARY_DIR ${install_dir}/lib)
set(NUMA_LIBRARY ${NUMA_LIBRARY_DIR}/libnuma.a)
message("'NUMA_LIBRARY_DIR' = ${NUMA_LIBRARY_DIR}")

# Create imported library target
add_library(numa STATIC IMPORTED)
set_property(TARGET numa PROPERTY IMPORTED_LOCATION ${NUMA_LIBRARY})
set_property(TARGET numa PROPERTY INTERFACE_INCLUDE_DIRECTORIES ${NUMA_INCLUDE_DIR})

# Ensure the external project is built before the imported target
add_dependencies(numa numactl_external)

