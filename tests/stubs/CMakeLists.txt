
# Stubs for the unit tests
add_library(unit_tests_stubs STATIC
    ChargePointEventsHandlerStub.cpp
    MessageDispatcherStub.cpp
    RequestFifoStub.cpp
    RpcStub.cpp
    StatusManagerStub.cpp
    TestableTimerPool.cpp
    WebsocketClientStub.cpp
)
target_include_directories(unit_tests_stubs PUBLIC . 
    ${PROJECT_SOURCE_DIR}/src/ocpp16/chargepoint/authent
    ${PROJECT_SOURCE_DIR}/src/ocpp16/chargepoint/config
    ${PROJECT_SOURCE_DIR}/src/ocpp16/chargepoint/connector
    ${PROJECT_SOURCE_DIR}/src/ocpp16/chargepoint/datatransfer
    ${PROJECT_SOURCE_DIR}/src/ocpp16/chargepoint/maintenance
    ${PROJECT_SOURCE_DIR}/src/ocpp16/chargepoint/metervalues
    ${PROJECT_SOURCE_DIR}/src/ocpp16/chargepoint/requestfifo
    ${PROJECT_SOURCE_DIR}/src/ocpp16/chargepoint/reservation
    ${PROJECT_SOURCE_DIR}/src/ocpp16/chargepoint/security
    ${PROJECT_SOURCE_DIR}/src/ocpp16/chargepoint/smartcharging
    ${PROJECT_SOURCE_DIR}/src/ocpp16/chargepoint/status
    ${PROJECT_SOURCE_DIR}/src/ocpp16/chargepoint/transaction
    ${PROJECT_SOURCE_DIR}/src/ocpp16/chargepoint/trigger
)

# Dependencies
target_link_libraries(unit_tests_stubs
    centralsystem
    chargepoint
    config 
    types16
    messages16
    log
    database
    json
    rpc
    ws
    helpers
    x509
)
