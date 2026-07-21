set(VDES_LAYER_DISPLAY_NAME "VDES Data Link Service (DLS)")
set(VDES_LAYER_RUN_LEVEL 620)
set(VDES_LAYER_ACTIVATOR_CLASS DlsBundleActivator)
myiot_add_service_bundle(
    TARGET_NAME JNVDES100A_VDES_DLS BUNDLE_NAME io.jnvdes100a.vdes.dls
    PACKAGE_VERSION 0.3.0
    BUNDLE_SPEC_TEMPLATE ${CMAKE_SOURCE_DIR}/services/VDESCommon/VDESLayer.bndlspec.in
    SOURCES src/BundleActivator.cpp src/DlsService.cpp src/DlsCodec.cpp src/LinkIdCodec.cpp
            src/VdeTerMessageCodec.cpp src/VdeTerBulletinCodec.cpp
            src/VdeTerBulletinAssembler.cpp
            src/VdeTerBulletinStore.cpp src/VdeTerPkiAuthenticator.cpp
            src/VdeTerSessionManager.cpp
            src/VdeTerResourceController.cpp
    LINK_LIBS JNVDES100A_VDES_Common
    INCLUDE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/src)
