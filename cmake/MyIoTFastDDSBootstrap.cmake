include("${CMAKE_CURRENT_LIST_DIR}/MyIoTBootstrapHelpers.cmake")

myiot_bootstrap_require(MYIOT_BOOTSTRAP_INSTALL_PREFIX)
myiot_bootstrap_require(MYIOT_FASTDDS_SOURCE_ROOT)
myiot_bootstrap_require(MYIOT_FASTDDS_BUILD_ROOT)
myiot_bootstrap_require(MYIOT_FASTDDS_VERSION)
myiot_bootstrap_require(MYIOT_FASTCDR_VERSION)
myiot_bootstrap_require(MYIOT_FOONATHAN_MEMORY_VERSION)

file(MAKE_DIRECTORY
    "${MYIOT_FASTDDS_SOURCE_ROOT}"
    "${MYIOT_FASTDDS_BUILD_ROOT}"
    "${MYIOT_BOOTSTRAP_INSTALL_PREFIX}"
)

string(REGEX REPLACE "^v" "" _myiot_foonathan_version
    "${MYIOT_FOONATHAN_MEMORY_VERSION}")
string(REGEX REPLACE "^v" "" _myiot_fastcdr_version
    "${MYIOT_FASTCDR_VERSION}")
string(REGEX REPLACE "^v" "" _myiot_fastdds_version
    "${MYIOT_FASTDDS_VERSION}")

set(_myiot_foonathan_source
    "${MYIOT_FASTDDS_SOURCE_ROOT}/foonathan-memory-${_myiot_foonathan_version}")
set(_myiot_fastcdr_source
    "${MYIOT_FASTDDS_SOURCE_ROOT}/Fast-CDR-${_myiot_fastcdr_version}")
set(_myiot_fastdds_source
    "${MYIOT_FASTDDS_SOURCE_ROOT}/Fast-DDS-${_myiot_fastdds_version}")

myiot_bootstrap_clone_if_missing(
    "${_myiot_foonathan_source}"
    "https://github.com/foonathan/memory.git"
    "${MYIOT_FOONATHAN_MEMORY_VERSION}"
    "foonathan-memory"
)
myiot_bootstrap_clone_if_missing(
    "${_myiot_fastcdr_source}"
    "https://github.com/eProsima/Fast-CDR.git"
    "${MYIOT_FASTCDR_VERSION}"
    "Fast-CDR"
)
myiot_bootstrap_clone_if_missing(
    "${_myiot_fastdds_source}"
    "https://github.com/eProsima/Fast-DDS.git"
    "${MYIOT_FASTDDS_VERSION}"
    "Fast-DDS"
)
myiot_bootstrap_update_submodules(
    "${_myiot_fastdds_source}"
    "Fast-DDS"
    PATHS
        thirdparty/android-ifaddrs
        thirdparty/asio
        thirdparty/fastcdr
        thirdparty/tinyxml2
)

set(_myiot_common_args
    -DBUILD_SHARED_LIBS:BOOL=ON
    -DBUILD_TESTING:BOOL=OFF
)

myiot_bootstrap_configure_build_install(
    "foonathan-memory"
    "${_myiot_foonathan_source}"
    "${MYIOT_FASTDDS_BUILD_ROOT}/foonathan-memory-${_myiot_foonathan_version}"
    EXTRA_CMAKE_ARGS
        ${_myiot_common_args}
        -DFOONATHAN_MEMORY_BUILD_EXAMPLES:BOOL=OFF
        -DFOONATHAN_MEMORY_BUILD_TESTS:BOOL=OFF
        -DFOONATHAN_MEMORY_BUILD_TOOLS:BOOL=OFF
)

myiot_bootstrap_configure_build_install(
    "Fast-CDR"
    "${_myiot_fastcdr_source}"
    "${MYIOT_FASTDDS_BUILD_ROOT}/fastcdr-${_myiot_fastcdr_version}"
    EXTRA_CMAKE_ARGS
        ${_myiot_common_args}
)

myiot_bootstrap_configure_build_install(
    "Fast-DDS"
    "${_myiot_fastdds_source}"
    "${MYIOT_FASTDDS_BUILD_ROOT}/fastdds-${_myiot_fastdds_version}"
    EXTRA_CMAKE_ARGS
        ${_myiot_common_args}
        -DCOMPILE_EXAMPLES:BOOL=OFF
        -DCOMPILE_TOOLS:BOOL=OFF
        -DTHIRDPARTY:BOOL=ON
        -DTHIRDPARTY_Asio:BOOL=ON
        -DTHIRDPARTY_TinyXML2:BOOL=ON
        -DTHIRDPARTY_UPDATE:BOOL=OFF
        -Dfastcdr_DIR:PATH=${MYIOT_BOOTSTRAP_INSTALL_PREFIX}/lib/cmake/fastcdr
        -Dfoonathan_memory_DIR:PATH=${MYIOT_BOOTSTRAP_INSTALL_PREFIX}/lib/foonathan_memory/cmake
)

unset(_myiot_common_args)
unset(_myiot_foonathan_version)
unset(_myiot_fastcdr_version)
unset(_myiot_fastdds_version)
unset(_myiot_foonathan_source)
unset(_myiot_fastcdr_source)
unset(_myiot_fastdds_source)
