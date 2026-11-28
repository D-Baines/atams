/**
  ******************************************************************************
  * @file    ConfigTests.cpp
  *
  * @author  D. Baines
  *
  * @brief   Tests of the Hub's Node config process, with one Node on the router.
  *
  * @details Uses the plain Node library copy, so its variables and Platform are read and
  *          set directly. Runs before the tests that give several Nodes their IDs with
  *          the config process.
  *
  * @version v1.0
  ******************************************************************************
  * @attention
  *
  * Copyright (c) D. Baines
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */

/*************************************************************************************/
/* INCLUDES                                                                          */
/*************************************************************************************/

#include <stdint.h>

#include "CommsPlatform.hpp"
#include "Harness/Assertions.hpp"
#include "Harness/Router.hpp"
#include "Harness/StepLoop.hpp"
#include "Harness/TestUtilities.hpp"
#include "Hub/Bus.hpp"
#include "Hub/Node.hpp"
#include "Maps/Hub/MapTest/MapTest.hpp"
#include "Node/CommsCore/CommsCore.hpp"
#include "NodeTestMap.hpp"
#include "Shared/Maps/BlockUniversal.hpp"
#include "TestHelpers.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

namespace BlockUniversal = Atams::BlockUniversal;

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

/* Only stops a hung test */
static constexpr uint32_t HANG_TIMEOUT_MS {10000U};

static constexpr uint8_t NEW_NODE_ID     {5U};
static constexpr uint8_t UNUSED_NODE_ID  {7U};

/* Long enough that the watchdog never fires during a test */
static constexpr uint32_t NEW_WATCHDOG_PERIOD_MS {10000U};

/* Every value differs from the Node's defaults, so a value that is not applied is seen */
static constexpr Atams::NodeConfig_t NEW_CONFIG
{
  BlockUniversal::DEFAULT_NODE_ID,
  NEW_NODE_ID,
  Atams::BITRATE_OPTION_1,
  NEW_WATCHDOG_PERIOD_MS
};

static_assert(NEW_CONFIG.newNodeID      != BlockUniversal::DEFAULT_NODE_ID,         "NEW_CONFIG must change the Node ID");
static_assert(NEW_CONFIG.bitrateOption  != BlockUniversal::DEFAULT_BITRATE,         "NEW_CONFIG must change the bitrate");
static_assert(NEW_CONFIG.watchdogPeriod != BlockUniversal::DEFAULT_WATCHDOG_PERIOD, "NEW_CONFIG must change the watchdog period");

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

/**
 * @brief Add the plain Node library copy to the router and the loop, connected.
 */
static void addConnectedNode(AtamsTestHarness::Router &router, AtamsTestHarness::StepLoop &loop)
{
  const TestNodeDevices_t devices {addTestNodes(router, loop, 1U)};

  HARNESS_REQUIRE(router.setConnected(devices[0U], true));
}

/**
 * @brief Check the Node's own config variables hold the expected ID, bitrate and period.
 */
static void checkNodeConfigVars(const uint8_t nodeID, const uint8_t bitrate, const uint32_t watchdogPeriod)
{
  uint8_t  actualNodeID         {0U};
  uint8_t  actualBitrate        {0U};
  uint32_t actualWatchdogPeriod {0U};

  HARNESS_CHECK_EQ(Atams::getVar(BlockUniversal::VAR_NODE_ID,         actualNodeID),         Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(Atams::getVar(BlockUniversal::VAR_BITRATE,         actualBitrate),        Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(Atams::getVar(BlockUniversal::VAR_WATCHDOG_PERIOD, actualWatchdogPeriod), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(actualNodeID,         nodeID);
  HARNESS_CHECK_EQ(actualBitrate,        bitrate);
  HARNESS_CHECK_EQ(actualWatchdogPeriod, watchdogPeriod);
}

/**
 * @brief Check the Node's config variables hold NEW_CONFIG.
 */
static void checkNewConfigVars(void)
{
  checkNodeConfigVars(NEW_CONFIG.newNodeID,
                      static_cast<uint8_t>(NEW_CONFIG.bitrateOption),
                      NEW_CONFIG.watchdogPeriod);
}

/**
 * @brief Check the Node's config variables still hold the defaults.
 */
static void checkDefaultConfigVars(void)
{
  checkNodeConfigVars(BlockUniversal::DEFAULT_NODE_ID,
                      BlockUniversal::DEFAULT_BITRATE,
                      BlockUniversal::DEFAULT_WATCHDOG_PERIOD);
}

/**
 * @brief Check Bus init completes with the Hub Node at nodeID, which shows the Node answers
 *        at that ID.
 */
static void checkBusInitAtNodeID(Atams::Bus                 &bus,
                                 AtamsTestHarness::StepLoop &loop,
                                 Atams::Node                &hubNode,
                                 const uint8_t               nodeID)
{
  Atams::Error_t error {Atams::ERROR_NONE};

  hubNode.setNodeID(nodeID);

  HARNESS_REQUIRE_EQ(hubNode.init(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(bus.addNodeToBus(hubNode),                  Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(runBusInit(bus, loop, error), Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);
}

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief The config process sets the Node's ID, bitrate and watchdog period, and the Node
 *        then answers at its new ID.
 */
void testConfigApplied(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode;
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error {Atams::ERROR_NONE};

  addConnectedNode(router, loop);

  loop.start();

  HARNESS_CHECK_EQ(runNodeConfig(bus, loop, NEW_CONFIG, error), Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);

  checkNewConfigVars();

  checkBusInitAtNodeID(bus, loop, hubNode, NEW_NODE_ID);

  loop.stop();
}

/**
 * @brief The config process stores the new config, so the Node keeps it after a power cycle.
 */
void testConfigStoredInNVM(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode;
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error {Atams::ERROR_NONE};

  addConnectedNode(router, loop);

  loop.start();

  HARNESS_REQUIRE_EQ(runNodeConfig(bus, loop, NEW_CONFIG, error), Atams::PROCESS_COMPLETE);

  HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NONE);

  checkNewConfigVars();

  checkBusInitAtNodeID(bus, loop, hubNode, NEW_NODE_ID);

  loop.stop();
}

/**
 * @brief The config process fails when no Node has the given current ID, and the Node on
 *        the router keeps its config.
 */
void testConfigWrongCurrentID(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error {Atams::ERROR_NONE};

  Atams::NodeConfig_t config {NEW_CONFIG};
  config.currentNodeID = UNUSED_NODE_ID;

  addConnectedNode(router, loop);

  loop.start();

  HARNESS_CHECK_EQ(runNodeConfig(bus, loop, config, error), Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error, Atams::ERROR_RESPONSE_TIMEOUT);

  checkDefaultConfigVars();

  loop.stop();
}

/**
 * @brief The config process fails when the Node refuses the configuration state, the Node
 *        keeps its config, and a later config process succeeds once the Node allows it.
 */
void testConfigDenied(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error {Atams::ERROR_NONE};

  addConnectedNode(router, loop);

  Atams::NodePlatform::setConfigurationAllowed(false);

  loop.start();

  HARNESS_CHECK_EQ(runNodeConfig(bus, loop, NEW_CONFIG, error), Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error, Atams::ERROR_CONFIGURATION_STATE_DENIED);

  checkDefaultConfigVars();

  Atams::NodePlatform::setConfigurationAllowed(true);

  HARNESS_CHECK_EQ(runNodeConfig(bus, loop, NEW_CONFIG, error), Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);

  checkNewConfigVars();

  loop.stop();
}

/**
 * @brief Run the config process, power cycling the Node once after it enters the
 *        configuration state, and check the process fails with expectedError and the Node
 *        keeps its config.
 *
 * @param waitForNothingInFlight false to reset as soon as the Node is in the configuration
 *                               state, which can stop a response part way. true to reset
 *                               only once the Node has nothing in flight.
 */
static void checkConfigWithNodeReset(const AtamsTestHarness::Mode_t mode,
                                     const bool                     waitForNothingInFlight,
                                     const Atams::Error_t           expectedError)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error     {Atams::ERROR_NONE};
  bool                       nodeReset {false};

  addConnectedNode(router, loop);

  loop.start();

  HARNESS_REQUIRE_EQ(bus.beginSetNodeConfigProcess(NEW_CONFIG), Atams::ERROR_NONE);

  const AtamsTestHarness::Deadline deadline(HANG_TIMEOUT_MS);
  Atams::ProcessState_t            state {Atams::PROCESS_IN_PROGRESS};

  while ((state == Atams::PROCESS_IN_PROGRESS) && !deadline.expired())
  {
    state = bus.updateSetNodeConfigProcess(error);

    uint8_t configStatus {0U};
    static_cast<void>(Atams::getVar(BlockUniversal::VAR_CONFIGURATION_STATUS, configStatus));

    const bool nothingInFlight {Atams::NodePlatform::transmitReady(Atams::NodePlatform::COMMS_DEFAULT)};

    if (!nodeReset                                           &&
        (configStatus == Atams::CONFIGURATION_STATUS_ACTIVE) &&
        (nothingInFlight || !waitForNothingInFlight)         )
    {
      /* Nothing was stored before the reset, so the Node boots from erased NVM */
      HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NVM_HEADER_VALIDITY);
      nodeReset = true;
    }

    loop.step();
  }

  HARNESS_CHECK(nodeReset);
  HARNESS_CHECK_EQ(state, Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error, expectedError);

  checkDefaultConfigVars();

  loop.stop();
}

/**
 * @brief The config process fails with ERROR_RESPONSE_TIMEOUT when the Node power cycles
 *        while sending a response, so the response never arrives.
 */
void testConfigNodeResetDuringResponse(const AtamsTestHarness::Mode_t mode)
{
  checkConfigWithNodeReset(mode, false, Atams::ERROR_RESPONSE_TIMEOUT);
}

/**
 * @brief The config process fails with ERROR_CONFIGURATION_STATE_INACTIVE when the Node
 *        power cycles between packets, as it then NACKs the config writes.
 */
void testConfigNodeResetBetweenPackets(const AtamsTestHarness::Mode_t mode)
{
  checkConfigWithNodeReset(mode, true, Atams::ERROR_CONFIGURATION_STATE_INACTIVE);
}

/**
 * @brief A write to a config variable outside the configuration state is NACKed: the
 *        update cycle fails with ERROR_CONFIGURATION_STATE_INACTIVE, the write is not
 *        acknowledged, and the Node keeps its config.
 */
void testConfigWriteOutsideConfigState(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode;
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error       {Atams::ERROR_NONE};
  bool                       ackReceived {true};

  addConnectedNode(router, loop);

  loop.start();

  checkBusInitAtNodeID(bus, loop, hubNode, BlockUniversal::DEFAULT_NODE_ID);

  HARNESS_REQUIRE_EQ(hubNode.setWriteUntilAck(BlockUniversal::VAR_NODE_ID, NEW_NODE_ID), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(runUpdateCycle(bus, loop, hubNode, UPDATE_CYCLE_SINGLE_NODE, error), Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error, Atams::ERROR_CONFIGURATION_STATE_INACTIVE);

  HARNESS_CHECK_EQ(hubNode.isWriteAcked(BlockUniversal::VAR_NODE_ID, ackReceived), Atams::ERROR_NONE);
  HARNESS_CHECK(!ackReceived);

  checkDefaultConfigVars();

  loop.stop();
}

} /* End Namespace - AtamsTests */


/**
  * @}End of File
  */
