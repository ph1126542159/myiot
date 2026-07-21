set(VDES_LAYER_DISPLAY_NAME "VDES Gateway Layer")
set(VDES_LAYER_RUN_LEVEL 670)
set(VDES_LAYER_ACTIVATOR_CLASS GatewayBundleActivator)
myiot_add_service_bundle(
    TARGET_NAME JNVDES100A_VDES_GATEWAY BUNDLE_NAME io.jnvdes100a.vdes.gateway
    PACKAGE_VERSION 0.3.0
    BUNDLE_SPEC_TEMPLATE ${CMAKE_SOURCE_DIR}/services/VDESCommon/VDESLayer.bndlspec.in
    SOURCES src/BundleActivator.cpp src/GatewayService.cpp src/Iec61162Codec.cpp src/AivdmAssembler.cpp
    LINK_LIBS JNVDES100A_VDES_Common
    INCLUDE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/src)
