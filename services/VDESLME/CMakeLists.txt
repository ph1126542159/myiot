set(VDES_LAYER_DISPLAY_NAME "VDES Link Management Entity (LME)")
set(VDES_LAYER_RUN_LEVEL 630)
set(VDES_LAYER_ACTIVATOR_CLASS LmeBundleActivator)
myiot_add_service_bundle(
    TARGET_NAME JNVDES100A_VDES_LME BUNDLE_NAME io.jnvdes100a.vdes.lme
    PACKAGE_VERSION 0.3.0
    BUNDLE_SPEC_TEMPLATE ${CMAKE_SOURCE_DIR}/services/VDESCommon/VDESLayer.bndlspec.in
    SOURCES src/BundleActivator.cpp src/LmeService.cpp src/SlotTable.cpp
    LINK_LIBS JNVDES100A_VDES_Common
    INCLUDE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/src)
