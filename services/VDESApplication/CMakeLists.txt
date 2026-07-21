set(VDES_LAYER_DISPLAY_NAME "VDES Application Layer")
set(VDES_LAYER_RUN_LEVEL 660)
set(VDES_LAYER_ACTIVATOR_CLASS ApplicationBundleActivator)
myiot_add_service_bundle(
    TARGET_NAME JNVDES100A_VDES_APPLICATION BUNDLE_NAME io.jnvdes100a.vdes.application
    PACKAGE_VERSION 0.3.0
    BUNDLE_SPEC_TEMPLATE ${CMAKE_SOURCE_DIR}/services/VDESCommon/VDESLayer.bndlspec.in
    SOURCES src/BundleActivator.cpp src/ApplicationService.cpp src/MessageParser.cpp
            src/AsmMessageParser.cpp
    LINK_LIBS JNVDES100A_VDES_Common
    INCLUDE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/src)
