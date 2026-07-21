add_library(JNVDES100A_VDES_Common SHARED
    src/DdsFrame.cpp
    src/LayerDdsEndpoint.cpp
)

target_include_directories(JNVDES100A_VDES_Common
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(JNVDES100A_VDES_Common
    PUBLIC
        Poco::OSP
        Poco::Util
        Poco::Foundation
        fastrtps
        fastcdr
)
install(TARGETS JNVDES100A_VDES_Common
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})

add_executable(JNVDES100A_VDES_DDS_SMOKE
    tests/DdsSmoke.cpp
)
target_link_libraries(JNVDES100A_VDES_DDS_SMOKE PRIVATE JNVDES100A_VDES_Common)
install(TARGETS JNVDES100A_VDES_DDS_SMOKE RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

add_executable(JNVDES100A_VDES_PROTOCOL_TESTS
    tests/ProtocolCoreTests.cpp
    ../VDESDLS/src/DlsCodec.cpp
    ../VDESDLS/src/LinkIdCodec.cpp
    ../VDESDLS/src/VdeTerMessageCodec.cpp
    ../VDESDLS/src/VdeTerSessionManager.cpp
    ../VDESDLS/src/VdeTerResourceController.cpp
    ../VDESDLS/src/VdeTerBulletinCodec.cpp
    ../VDESDLS/src/VdeTerBulletinAssembler.cpp
    ../VDESDLS/src/VdeTerBulletinStore.cpp
    ../VDESDLS/src/VdeTerPkiAuthenticator.cpp
    ../VDESLME/src/SlotTable.cpp
    ../VDESMAC/src/AccessScheduler.cpp
    ../VDESNetwork/src/NetworkScheduler.cpp
    ../VDESTransport/src/SegmentCodec.cpp
    ../VDESTransport/src/ReliableArq.cpp
    ../VDESApplication/src/MessageParser.cpp
    ../VDESApplication/src/AsmMessageParser.cpp
    ../VDESGateway/src/Iec61162Codec.cpp
    ../VDESGateway/src/AivdmAssembler.cpp
)
target_include_directories(JNVDES100A_VDES_PROTOCOL_TESTS PRIVATE
    ../VDESDLS/src ../VDESLME/src ../VDESMAC/src ../VDESNetwork/src
    ../VDESTransport/src ../VDESApplication/src ../VDESGateway/src)
target_link_libraries(JNVDES100A_VDES_PROTOCOL_TESTS PRIVATE JNVDES100A_VDES_Common)
install(TARGETS JNVDES100A_VDES_PROTOCOL_TESTS RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

add_executable(JNVDES100A_VDES_PIPELINE_TESTS
    tests/PipelineTests.cpp
    ../VDESGateway/src/GatewayService.cpp ../VDESGateway/src/Iec61162Codec.cpp
    ../VDESGateway/src/AivdmAssembler.cpp
    ../VDESApplication/src/ApplicationService.cpp ../VDESApplication/src/MessageParser.cpp
    ../VDESApplication/src/AsmMessageParser.cpp
    ../VDESTransport/src/TransportService.cpp ../VDESTransport/src/SegmentCodec.cpp
    ../VDESTransport/src/ReliableArq.cpp
    ../VDESNetwork/src/NetworkService.cpp ../VDESNetwork/src/NetworkScheduler.cpp
    ../VDESLME/src/LmeService.cpp ../VDESLME/src/SlotTable.cpp
    ../VDESDLS/src/DlsService.cpp ../VDESDLS/src/DlsCodec.cpp
    ../VDESDLS/src/VdeTerMessageCodec.cpp
    ../VDESDLS/src/VdeTerSessionManager.cpp
    ../VDESDLS/src/VdeTerResourceController.cpp
    ../VDESMAC/src/MacService.cpp ../VDESMAC/src/AccessScheduler.cpp
)
target_include_directories(JNVDES100A_VDES_PIPELINE_TESTS PRIVATE
    ../VDESGateway/src ../VDESApplication/src ../VDESTransport/src ../VDESNetwork/src
    ../VDESLME/src ../VDESDLS/src ../VDESMAC/src)
target_link_libraries(JNVDES100A_VDES_PIPELINE_TESTS PRIVATE JNVDES100A_VDES_Common)
install(TARGETS JNVDES100A_VDES_PIPELINE_TESTS RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
