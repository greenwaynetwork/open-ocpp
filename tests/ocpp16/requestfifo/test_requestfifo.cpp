/*
Copyright (c) 2020 Cedric Jimenez
This file is part of OpenOCPP.

OpenOCPP is free software: you can redistribute it and/or modify
it under the terms of the GNU Lesser General Public License as published by
the Free Software Foundation, either version 2.1 of the License, or
(at your option) any later version.

OpenOCPP is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU Lesser General Public License for more details.

You should have received a copy of the GNU Lesser General Public License
along with OpenOCPP. If not, see <http://www.gnu.org/licenses/>.
*/

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "AuthentManagerStub.h"
#include "ChargePointEventsHandlerStub.h"
#include "Connectors.h"
#include "Database.h"
#include "GenericMessageSender.h"
#include "IMeterValuesManager.h"
#include "ISmartChargingManager.h"
#include "MessageDispatcherStub.h"
#include "MessagesConverter.h"
#include "MessagesValidator.h"
#include "MeterValues.h"
#include "OcppConfigStub.h"
#include "RequestFifo.h"
#include "RequestFifoManager.h"
#include "ReservationManager.h"
#include "RpcStub.h"
#include "SecurityEventNotification.h"
#include "StartTransaction.h"
#include "StatusManagerStub.h"
#include "StopTransaction.h"
#include "TestableTimerPool.h"
#include "TestableWorkerThreadPool.h"
#include "Timer.h"
#include "TransactionManager.h"
#include "doctest_wrapper.h"

#include <filesystem>

using namespace ocpp::chargepoint;
using namespace ocpp::config;
using namespace ocpp::database;
using namespace ocpp::helpers;
using namespace ocpp::messages;
using namespace ocpp::messages::ocpp16;
using namespace ocpp::rpc;
using namespace ocpp::types;
using namespace ocpp::types::ocpp16;

static constexpr const char* DATABASE_PATH = TEST_TMP_DIR "/test_requestfifo.db";

/** @brief Meter values manager which does nothing */
class NullMeterValuesManager : public IMeterValuesManager
{
  public:
    /** @copydoc bool IMeterValuesManager::sendMeterValues(unsigned int, const std::vector<ocpp::types::ocpp16::MeterValue>&) */
    bool sendMeterValues(unsigned int, const std::vector<MeterValue>&) override { return true; }
    /** @copydoc void IMeterValuesManager::startSampledMeterValues(unsigned int) */
    void startSampledMeterValues(unsigned int) override { }
    /** @copydoc void IMeterValuesManager::stopSampledMeterValues(unsigned int) */
    void stopSampledMeterValues(unsigned int) override { }
    /** @copydoc void IMeterValuesManager::getTxStopMeterValues(unsigned int, std::vector<ocpp::types::ocpp16::MeterValue>&) */
    void getTxStopMeterValues(unsigned int, std::vector<MeterValue>&) override { }
};

/** @brief Smart charging manager which does nothing */
class NullSmartChargingManager : public ISmartChargingManager
{
  public:
    /** @copydoc bool ISmartChargingManager::getSetpoint(unsigned int, Optional<SmartChargingSetpoint>&,
                                                         Optional<SmartChargingSetpoint>&, ChargingRateUnitType) */
    bool getSetpoint(unsigned int, Optional<SmartChargingSetpoint>&, Optional<SmartChargingSetpoint>&, ChargingRateUnitType) override
    {
        return false;
    }
    /** @copydoc bool ISmartChargingManager::installTxProfile(unsigned int, const ocpp::types::ocpp16::ChargingProfile&) */
    bool installTxProfile(unsigned int, const ChargingProfile&) override { return true; }
    /** @copydoc void ISmartChargingManager::assignPendingTxProfiles(unsigned int, int) */
    void assignPendingTxProfiles(unsigned int, int) override { }
    /** @copydoc void ISmartChargingManager::clearTxProfiles(unsigned int) */
    void clearTxProfiles(unsigned int) override { }
};

/** @brief Charge point components involved in the retransmission of the transaction related messages */
struct Fixture
{
    /** @brief Constructor : connected and accepted charge point with an empty FIFO */
    Fixture()
    {
        std::filesystem::remove(DATABASE_PATH);
        CHECK(database.open(DATABASE_PATH));
        ocpp_config.setConfigValue("NumberOfConnectors", "2");
        ocpp_config.setConfigValue("ReserveConnectorZeroSupported", "false");
        ocpp_config.setConfigValue("TransactionMessageAttempts", "3");
        ocpp_config.setConfigValue("TransactionMessageRetryInterval", "60");
        CHECK(msgs_validator.load(SCHEMAS_DIR));
        connectors.initDatabaseTable();
        fifo.initDatabaseTable();
        rpc.setConnected(true);
        status_mgr.forceRegistrationStatus(RegistrationStatus::Accepted);
    }

    /** @brief Make the Central System answer with a CALLERROR */
    void answerError() { rpc.setError("InternalError"); }

    /** @brief Make the Central System answer with a CALLRESULT */
    void answer(const char* json)
    {
        rapidjson::Document response;
        response.Parse(json);
        rpc.setResponse(response);
        rpc.setError("");
    }

    /** @brief Get the retry timer */
    Timer& timer() { return *timer_pool.getTimer("Requests FIFO"); }

    /** @brief Simulate the expiration of the retry timer */
    void expire()
    {
        CHECK(timer().isStarted());
        timer().stop();
        timer().getCallback()();
    }

    /** @brief Get the number of requests sent to the Central System for an action */
    size_t sent(const std::string& action) const
    {
        size_t count = 0;
        for (const auto& call : rpc.getCalls())
        {
            if (call.first == action)
            {
                count++;
            }
        }
        return count;
    }

    /** @brief Get the transaction id of the last request sent to the Central System */
    int lastTransactionId() const { return (*rpc.getCalls().back().second)["transactionId"].GetInt(); }

    /** @brief Send a meter value the same way as the meter values manager */
    CallResult sendMeterValues()
    {
        MeterValuesReq  request;
        MeterValuesConf response;
        request.connectorId = 1u;
        MeterValue   meter_value;
        SampledValue value;
        value.value           = "1";
        meter_value.timestamp = DateTime::now();
        meter_value.sampledValue.push_back(value);
        request.meterValue.push_back(meter_value);
        return msg_sender.call(METER_VALUES_ACTION, request, response, &fifo, 1u, true);
    }

    Database                     database;
    OcppConfigStub               ocpp_config;
    ChargePointEventsHandlerStub event_handler;
    RpcStub                      rpc;
    TestableTimerPool            timer_pool;
    TestableWorkerThreadPool     worker_pool;
    MessagesValidator            msgs_validator;
    MessagesConverter            msgs_converter;
    MessageDispatcherStub        msg_dispatcher;
    GenericMessageSender         msg_sender{rpc, msgs_converter, msgs_validator, std::chrono::milliseconds(1000)};
    Connectors                   connectors{ocpp_config, database, timer_pool};
    StatusManagerStub            status_mgr;
    AuthentManagerStub           authent_mgr;
    NullMeterValuesManager       meter_values_mgr;
    NullSmartChargingManager     smart_charging_mgr;
    RequestFifo                  fifo{database};
    ReservationManager           reservation_mgr{
        ocpp_config, event_handler, timer_pool, worker_pool, connectors, msgs_converter, msg_dispatcher, status_mgr, authent_mgr};
    RequestFifoManager fifo_mgr{ocpp_config, event_handler, timer_pool, worker_pool, connectors, msg_sender, fifo, status_mgr, authent_mgr};
    TransactionManager transaction_mgr{ocpp_config,
                                       event_handler,
                                       connectors,
                                       msgs_converter,
                                       msg_dispatcher,
                                       msg_sender,
                                       fifo,
                                       status_mgr,
                                       authent_mgr,
                                       reservation_mgr,
                                       meter_values_mgr,
                                       smart_charging_mgr};
};

TEST_SUITE("Transaction related messages answered with a CALLERROR")
{
    TEST_CASE_FIXTURE(Fixture, "StopTransaction - retry with increasing wait then drop")
    {
        int transaction_id = 0;
        answer(R"({"transactionId": 1234, "idTagInfo": {"status": "Accepted"}})");
        CHECK_EQ(transaction_mgr.startTransaction(1u, "TAG", transaction_id), AuthorizationStatus::Accepted);
        CHECK_EQ(transaction_id, 1234);
        CHECK(fifo.empty());

        // OCPP 1.6 section 3.7.1 example : first failure => wait for the retry interval
        answerError();
        CHECK(transaction_mgr.stopTransaction(1u, "TAG", Reason::Local));
        CHECK_EQ(sent(STOP_TRANSACTION_ACTION), 1u);
        CHECK_EQ(fifo.size(), 1u);
        CHECK(timer().isStarted());
        CHECK_EQ(timer().getInterval(), std::chrono::seconds(60));

        // Second failure => wait for twice the retry interval
        expire();
        CHECK_EQ(sent(STOP_TRANSACTION_ACTION), 2u);
        CHECK_EQ(lastTransactionId(), 1234);
        CHECK_EQ(fifo.size(), 1u);
        CHECK_EQ(timer().getInterval(), std::chrono::seconds(120));

        // Final attempt failed => message is dropped
        expire();
        CHECK_EQ(sent(STOP_TRANSACTION_ACTION), 3u);
        CHECK(fifo.empty());
        CHECK_FALSE(timer().isStarted());
    }

    TEST_CASE_FIXTURE(Fixture, "StartTransaction - accepted on retry")
    {
        int transaction_id = 0;
        answerError();
        CHECK_EQ(transaction_mgr.startTransaction(1u, "TAG", transaction_id), AuthorizationStatus::Accepted);
        CHECK_EQ(transaction_id, -1);
        CHECK_EQ(fifo.size(), 1u);

        // The id given by the Central System is applied to the transaction in progress
        answer(R"({"transactionId": 1234, "idTagInfo": {"status": "Accepted"}})");
        expire();
        CHECK_EQ(sent(START_TRANSACTION_ACTION), 2u);
        CHECK(fifo.empty());
        CHECK_EQ(connectors.getConnector(1u)->transaction_id, 1234);
    }

    TEST_CASE_FIXTURE(Fixture, "StartTransaction - never accepted")
    {
        // A previous transaction has been started while the Central System was not responding
        int transaction_id = 0;
        rpc.setCallWilFail(true);
        transaction_mgr.startTransaction(1u, "TAG", transaction_id);
        rpc.setCallWilFail(false);
        answer(R"({"transactionId": 1234, "idTagInfo": {"status": "Accepted"}})");
        expire();
        CHECK_EQ(connectors.getConnector(1u)->transaction_id, 1234);
        answer(R"({})");
        CHECK(transaction_mgr.stopTransaction(1u, "TAG", Reason::Local));
        CHECK(fifo.empty());

        // New transaction, all the attempts to send the StartTransaction fail
        answerError();
        transaction_mgr.startTransaction(1u, "TAG", transaction_id);
        expire();
        expire();
        CHECK(fifo.empty());

        // OCPP 1.6 errata 3.18 : the transaction goes on with the id -1, not with the id of the previous one
        CHECK_EQ(connectors.getConnector(1u)->transaction_id, -1);
        answer(R"({})");
        CHECK(transaction_mgr.stopTransaction(1u, "TAG", Reason::Local));
        CHECK_EQ(rpc.getCalls().back().first, STOP_TRANSACTION_ACTION);
        CHECK_EQ(lastTransactionId(), -1);
    }

    TEST_CASE_FIXTURE(Fixture, "Order of the messages is kept")
    {
        int transaction_id = 0;
        answerError();
        transaction_mgr.startTransaction(1u, "TAG", transaction_id);
        CHECK_EQ(sendMeterValues(), CallResult::Delayed);
        CHECK(transaction_mgr.stopTransaction(1u, "TAG", Reason::Local));
        CHECK_EQ(fifo.size(), 3u);
        CHECK_EQ(rpc.getCalls().size(), 1u);

        // StartTransaction is dropped, then the next messages have their own attempts
        expire();
        expire();
        CHECK_EQ(sent(START_TRANSACTION_ACTION), 3u);
        CHECK_EQ(sent(METER_VALUES_ACTION), 1u);
        CHECK_EQ(sent(STOP_TRANSACTION_ACTION), 0u);
        CHECK_EQ(timer().getInterval(), std::chrono::seconds(60));

        answer(R"({})");
        expire();
        CHECK_EQ(sent(METER_VALUES_ACTION), 2u);
        CHECK_EQ(sent(STOP_TRANSACTION_ACTION), 1u);
        CHECK_EQ(lastTransactionId(), -1);
        CHECK(fifo.empty());
    }

    TEST_CASE_FIXTURE(Fixture, "Only one attempt configured")
    {
        ocpp_config.setConfigValue("TransactionMessageAttempts", "1");
        answerError();
        CHECK_EQ(sendMeterValues(), CallResult::Delayed);
        CHECK_EQ(sent(METER_VALUES_ACTION), 1u);

        // The only attempt has already been made => message is not sent again
        expire();
        CHECK_EQ(sent(METER_VALUES_ACTION), 1u);
        CHECK(fifo.empty());
    }

    TEST_CASE_FIXTURE(Fixture, "Messages not related to a transaction are not retried")
    {
        SecurityEventNotificationReq  request;
        SecurityEventNotificationConf response;
        request.type.assign("SettingSystemTime");
        request.timestamp = DateTime::now();
        answerError();
        CHECK_EQ(msg_sender.call(SECURITY_EVENT_NOTIFICATION_ACTION, request, response, &fifo), CallResult::Error);
        CHECK(fifo.empty());
        CHECK_FALSE(timer().isStarted());
    }
}

TEST_SUITE("Transaction related messages without response")
{
    TEST_CASE_FIXTURE(Fixture, "All the configured attempts are made from the FIFO")
    {
        // The first call may not have reached the Central System => it is not an attempt
        rpc.setCallWilFail(true);
        CHECK_EQ(sendMeterValues(), CallResult::Delayed);
        CHECK_EQ(timer().getInterval(), std::chrono::seconds(60));
        expire();
        CHECK_EQ(timer().getInterval(), std::chrono::seconds(60));
        expire();
        CHECK_EQ(timer().getInterval(), std::chrono::seconds(120));
        expire();
        CHECK_EQ(sent(METER_VALUES_ACTION), 4u);
        CHECK(fifo.empty());
    }
}
