set(VDES_LAYER_DISPLAY_NAME "VDES Media Access Control (MAC)")
set(VDES_LAYER_RUN_LEVEL 610)
set(VDES_LAYER_ACTIVATOR_CLASS MacBundleActivator)
myiot_add_service_bundle(
    TARGET_NAME JNVDES100A_VDES_MAC BUNDLE_NAME io.jnvdes100a.vdes.mac
    PACKAGE_VERSION 0.3.0
    BUNDLE_SPEC_TEMPLATE ${CMAKE_SOURCE_DIR}/services/VDESCommon/VDESLayer.bndlspec.in
    SOURCES src/BundleActivator.cpp src/MacService.cpp src/AccessScheduler.cpp
    LINK_LIBS JNVDES100A_VDES_Common
    INCLUDE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/src)
