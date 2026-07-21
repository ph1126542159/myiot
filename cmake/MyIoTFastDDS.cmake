include_guard(GLOBAL)

set(_myiot_fastrtps_config_dir "${JNVDES_FASTDDS_ROOT}/share/fastrtps/cmake")
set(_myiot_fastcdr_config_dir "${JNVDES_FASTDDS_ROOT}/lib/cmake/fastcdr")
set(_myiot_foonathan_config_dir
    "${JNVDES_FASTDDS_ROOT}/lib/foonathan_memory/cmake")

macro(myiot_find_fastdds)
    set(fastrtps_DIR "${_myiot_fastrtps_config_dir}" CACHE PATH
        "Fast-DDS package directory" FORCE)
    set(fastcdr_DIR "${_myiot_fastcdr_config_dir}" CACHE PATH
        "Fast-CDR package directory" FORCE)
    set(foonathan_memory_DIR "${_myiot_foonathan_config_dir}" CACHE PATH
        "foonathan-memory package directory" FORCE)

    find_package(fastrtps CONFIG QUIET NO_DEFAULT_PATH
        PATHS "${_myiot_fastrtps_config_dir}")
endmacro()

list(PREPEND CMAKE_PREFIX_PATH "${JNVDES_FASTDDS_ROOT}")
myiot_find_fastdds()

if(fastrtps_FOUND)
    message(STATUS "Found Fast-DDS in shared prefix: ${JNVDES_FASTDDS_ROOT}")
elseif(MYIOT_ENABLE_FASTDDS_BOOTSTRAP)
    myiot_collect_bootstrap_context_definitions(_myiot_fastdds_bootstrap_defs)
    list(APPEND _myiot_fastdds_bootstrap_defs
        "MYIOT_BOOTSTRAP_INSTALL_PREFIX:PATH=${JNVDES_FASTDDS_ROOT}"
        "MYIOT_BOOTSTRAP_PREFIX_PATH:PATH=${JNVDES_FASTDDS_ROOT}"
        "MYIOT_FASTDDS_SOURCE_ROOT:PATH=${MYIOT_FASTDDS_SOURCE_ROOT}"
        "MYIOT_FASTDDS_BUILD_ROOT:PATH=${MYIOT_FASTDDS_BUILD_ROOT}"
        "MYIOT_FASTDDS_VERSION:STRING=${MYIOT_FASTDDS_VERSION}"
        "MYIOT_FASTCDR_VERSION:STRING=${MYIOT_FASTCDR_VERSION}"
        "MYIOT_FOONATHAN_MEMORY_VERSION:STRING=${MYIOT_FOONATHAN_MEMORY_VERSION}"
    )

    myiot_execute_bootstrap_script(
        "${CMAKE_SOURCE_DIR}/cmake/MyIoTFastDDSBootstrap.cmake"
        DEFINITIONS ${_myiot_fastdds_bootstrap_defs}
    )

    myiot_find_fastdds()
    if(NOT fastrtps_FOUND)
        message(FATAL_ERROR
            "Fast-DDS bootstrap completed, but fastrtps-config.cmake was not found under "
            "${_myiot_fastrtps_config_dir}.")
    endif()
else()
    message(FATAL_ERROR
        "Fast-DDS was not found under ${JNVDES_FASTDDS_ROOT} and "
        "MYIOT_ENABLE_FASTDDS_BOOTSTRAP is OFF.")
endif()

unset(_myiot_fastdds_bootstrap_defs)
unset(_myiot_fastrtps_config_dir)
unset(_myiot_fastcdr_config_dir)
unset(_myiot_foonathan_config_dir)
