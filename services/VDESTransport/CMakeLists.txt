set(VDES_LAYER_DISPLAY_NAME "VDES Transport Layer")
set(VDES_LAYER_RUN_LEVEL 650)
set(VDES_LAYER_ACTIVATOR_CLASS TransportBundleActivator)
myiot_add_service_bundle(
    TARGET_NAME JNVDES100A_VDES_TRANSPORT BUNDLE_NAME io.jnvdes100a.vdes.transport
    PACKAGE_VERSION 0.3.0
    BUNDLE_SPEC_TEMPLATE ${CMAKE_SOURCE_DIR}/services/VDESCommon/VDESLayer.bndlspec.in
    SOURCES src/BundleActivator.cpp src/TransportService.cpp src/SegmentCodec.cpp src/ReliableArq.cpp
    LINK_LIBS JNVDES100A_VDES_Common
    INCLUDE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/src)
