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
#include <optional>
#include <vector>

#include "CommsPlatform.hpp"
#include "Harness/Assertions.hpp"
#include "Harness/Router.hpp"
#include "Harness/StepLoop.hpp"
#include "Harness/HarnessUtilities.hpp"
#include "Atams/Hub/Bus.hpp"
#include "Atams/Hub/Node.hpp"
#include "Atams/Hub/NodeActions.hpp"
#include "Maps/Hub/MapTest/MapTest.hpp"
#include "Atams/Node/CommsCore/CommsCore.hpp"
#include "NodeTestMap.hpp"
#include "Atams/Shared/Maps/BlockUniversal.hpp"
#include "TestHelpers.hpp"
#include "TestNodeInterface.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

namespace BlockUniversal = Atams::BlockUniversal;

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

/* Only stops a hung test */
static constexpr uint32_t HANG_TIMEOUT_MS {100000U};

static constexpr uint8_t NEW_NODE_ID     {5U};
static constexpr uint8_t UNUSED_NODE_ID  {7U};

/* Long enough that the watchdog never fires during a test */
static constexpr uint32_t NEW_WATCHDOG_PERIOD_MS {10000U};

/* Every value differs from the Node's defaults, so a value that is not applied is seen */
static constexpr Atams::NodeConfig_t s_newConfig
{
  BlockUniversal::DEFAULT_NODE_ID,
  NEW_NODE_ID,
  Atams::BITRATE_OPTION_1,
  NEW_WATCHDOG_PERIOD_MS
};

static_assert(s_newConfig.newNodeID      != BlockUniversal::DEFAULT_NODE_ID,         "s_newConfig must change the Node ID");
static_assert(s_newConfig.bitrateOption  != BlockUniversal::DEFAULT_BITRATE,         "s_newConfig must change the bitrate");
static_assert(s_newConfig.watchdogPeriod != BlockUniversal::DEFAULT_WATCHDOG_PERIOD, "s_newConfig must change the watchdog period");

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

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
 * @brief Check the Node's config variables hold s_newConfig.
 */
static void checkNewConfigVars(void)
{
  checkNodeConfigVars(s_newConfig.newNodeID,
                      static_cast<uint8_t>(s_newConfig.bitrateOption),
                      s_newConfig.watchdogPeriod);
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

  addConnectedTestNode(router, loop);

  loop.start();

  HARNESS_CHECK_EQ(runNodeConfig(bus, loop, s_newConfig, error), Atams::PROCESS_COMPLETE);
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

  addConnectedTestNode(router, loop);

  loop.start();

  HARNESS_REQUIRE_EQ(runNodeConfig(bus, loop, s_newConfig, error), Atams::PROCESS_COMPLETE);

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

  Atams::NodeConfig_t config {s_newConfig};
  config.currentNodeID = UNUSED_NODE_ID;

  addConnectedTestNode(router, loop);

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

  addConnectedTestNode(router, loop);

  Atams::NodePlatform::setConfigurationAllowed(false);

  loop.start();

  HARNESS_CHECK_EQ(runNodeConfig(bus, loop, s_newConfig, error), Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error, Atams::ERROR_CONFIGURATION_STATE_DENIED);

  checkDefaultConfigVars();

  Atams::NodePlatform::setConfigurationAllowed(true);

  HARNESS_CHECK_EQ(runNodeConfig(bus, loop, s_newConfig, error), Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);

  checkNewConfigVars();

  loop.stop();
}

/**
 * @brief The config process fails with ERROR_ATAMS_VERSION_MISMATCH when the Node reports
 *        a different Atams major or minor version, before entering the configuration state,
 *        so the Node keeps its config. A later config process succeeds once the Node reports
 *        its real version again.
 */
void testConfigVersionMismatch(const AtamsTestHarness::Mode_t mode)
{
  static constexpr Atams::VarID_t VERSION_VAR_IDS[] {BlockUniversal::VAR_ATAMS_VERSION_MAJOR,
                                                     BlockUniversal::VAR_ATAMS_VERSION_MINOR};

  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error {Atams::ERROR_NONE};
  std::vector<uint32_t>      nodeVarBits;

  const AtamsTestHarness::DeviceID_t nodeDevice {addConnectedTestNode(router, loop)};

  setRouterContentFaultInfo(router);

  HARNESS_REQUIRE_EQ(Atams::TestNodeInterface::get().getAllVarBits(nodeVarBits), Atams::ERROR_NONE);

  const uint32_t configurationEntryCount {Atams::NodePlatform::getConfigurationEntryCount()};

  loop.start();

  for (const Atams::VarID_t versionVarID : VERSION_VAR_IDS)
  {
    HARNESS_REQUIRE(router.setReadValueOverride(nodeDevice, versionVarID, flipFirstValueBit(nodeVarBits[versionVarID])));

    HARNESS_CHECK_EQ(runNodeConfig(bus, loop, s_newConfig, error), Atams::PROCESS_ERROR);
    HARNESS_CHECK_EQ(error, Atams::ERROR_ATAMS_VERSION_MISMATCH);

    HARNESS_CHECK_EQ(Atams::NodePlatform::getConfigurationEntryCount(), configurationEntryCount);
    checkDefaultConfigVars();

    router.clearReadValueOverrides();
  }

  HARNESS_CHECK_EQ(runNodeConfig(bus, loop, s_newConfig, error), Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);

  checkNewConfigVars();

  loop.stop();
}

/**
 * @brief Where in the config process checkConfigWithNodeReset() power cycles the Node.
 */
enum class ResetPoint_t : uint8_t
{
  APPLIED, /**< The Node runs the new config, but has not stored it */
  STORED   /**< The Node reports the store complete, but the process has not finished */
};

/**
 * @brief Check whether the config process has reached resetPoint, from the Node's own
 *        variables.
 */
static bool resetPointReached(const ResetPoint_t resetPoint)
{
  uint8_t  configStatus  {0U};
  uint8_t  storeComplete {Atams::ATAMS_FALSE};
  uint32_t storePasscode {0U};

  static_cast<void>(Atams::getVar(BlockUniversal::VAR_CONFIGURATION_STATUS,     configStatus));
  static_cast<void>(Atams::getVar(BlockUniversal::VAR_STORAGE_PROCESS_COMPLETE, storeComplete));
  static_cast<void>(Atams::getVar(BlockUniversal::VAR_STORE_ALL,                storePasscode));

  bool reached {false};

  switch (resetPoint)
  {
    case ResetPoint_t::APPLIED:
      reached = (configStatus == Atams::CONFIGURATION_STATUS_APPLIED);
      break;
    case ResetPoint_t::STORED:
      reached = ((storePasscode == Atams::STORE_ALL_PASSCODE) && 
                 (storeComplete == Atams::ATAMS_TRUE        ) );
      break;
    default:
      /* Do Nothing */
      break;
  }

  return (reached);
}

/**
 * @brief Run the config process, power cycling the Node once, between packets, when the
 *        process reaches resetPoint. Check the process does not hang, fails if the reset
 *        lost the new config and completes if it was already stored, and that after a
 *        further power cycle the Node holds the new config only if it was stored before
 *        the reset.
 */
static void checkConfigWithNodeReset(const AtamsTestHarness::Mode_t mode, const ResetPoint_t resetPoint)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error     {Atams::ERROR_NONE};
  bool                       nodeReset {false};

  addConnectedTestNode(router, loop);

  loop.start();

  HARNESS_REQUIRE_EQ(bus.beginSetNodeConfigProcess(s_newConfig), Atams::ERROR_NONE);

  const AtamsTestHarness::Deadline deadline(HANG_TIMEOUT_MS);
  Atams::ProcessState_t            state {Atams::PROCESS_IN_PROGRESS};

  while ((state == Atams::PROCESS_IN_PROGRESS) && !deadline.expired())
  {
    state = bus.updateSetNodeConfigProcess(error);

    /* Resetting only with nothing in flight keeps the reset between packets, so runs repeat */
    const bool nothingInFlight {Atams::NodePlatform::transmitReady(Atams::NodePlatform::COMMS_DEFAULT)};

    if (!nodeReset && nothingInFlight && resetPointReached(resetPoint))
    {
      if (resetPoint == ResetPoint_t::STORED)
      {
        uint8_t storageStatus {Atams::ERROR_STORAGE_PROCESS_FAILED};
        static_cast<void>(Atams::getVar(BlockUniversal::VAR_STORAGE_STATUS, storageStatus));

        /* The store being reset after must have succeeded */
        HARNESS_CHECK_EQ(storageStatus, static_cast<uint8_t>(Atams::ERROR_NONE));
      }

      /* NVM results are covered by the NVM tests */
      static_cast<void>(powerCycleNode());
      nodeReset = true;
    }

    loop.step();
  }

  HARNESS_CHECK(nodeReset);

  if (resetPoint == ResetPoint_t::STORED)
  {
    HARNESS_CHECK_EQ(state, Atams::PROCESS_COMPLETE);
    HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);
  }
  else
  {
    HARNESS_CHECK_EQ(state, Atams::PROCESS_ERROR);
    HARNESS_CHECK(error != Atams::ERROR_NONE);
  }

  /* Nothing the Hub sent after the reset changes the config the Node boots with */
  static_cast<void>(powerCycleNode());

  if (resetPoint == ResetPoint_t::STORED) checkNewConfigVars();
  else                                    checkDefaultConfigVars();

  loop.stop();
}

/**
 * @brief The config process fails when the Node power cycles after applying the new config
 *        but before storing it, and the Node boots with its old config.
 */
void testConfigNodeResetAfterApply(const AtamsTestHarness::Mode_t mode)
{
  checkConfigWithNodeReset(mode, ResetPoint_t::APPLIED);
}

/**
 * @brief The config process completes when the Node power cycles after storing the new
 *        config but before the process exits config state, and the Node boots with the
 *        new config.
 */
void testConfigNodeResetAfterStore(const AtamsTestHarness::Mode_t mode)
{
  checkConfigWithNodeReset(mode, ResetPoint_t::STORED);
}

/**
 * @brief A write to a config variable outside the configuration state is NACKed: the
 *        update cycle fails with ERROR_NACK_RECEIVED, the write is not acknowledged, and the
 *        Node keeps its config.
 */
void testConfigWriteOutsideConfigState(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode;
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error       {Atams::ERROR_NONE};
  bool                       ackReceived {true};

  addConnectedTestNode(router, loop);

  loop.start();

  checkBusInitAtNodeID(bus, loop, hubNode, BlockUniversal::DEFAULT_NODE_ID);

  HARNESS_REQUIRE_EQ(hubNode.setWriteUntilAck(BlockUniversal::VAR_NODE_ID, NEW_NODE_ID), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(beginAndFinishUpdateCycle(bus, loop, hubNode, UPDATE_CYCLE_SINGLE_NODE, error), Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NACK_RECEIVED);

  HARNESS_CHECK_EQ(hubNode.isWriteAcked(BlockUniversal::VAR_NODE_ID, ackReceived), Atams::ERROR_NONE);
  HARNESS_CHECK(!ackReceived);

  checkDefaultConfigVars();

  loop.stop();
}

/**
 * @brief The config process can set the lowest and highest Node IDs, then set the Node back
 *        to unconfigured. The Node keeps each ID after a power cycle.
 */
void testConfigNodeIDLimits(const AtamsTestHarness::Mode_t mode)
{
  static constexpr uint8_t NEW_NODE_IDS[] {Atams::NODE_ID_MIN, Atams::NODE_ID_MAX, Atams::NODE_ID_UNCONFIGURED};

  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode;
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error  {Atams::ERROR_NONE};
  Atams::NodeConfig_t        config {s_newConfig};

  addConnectedTestNode(router, loop);

  loop.start();

  for (const uint8_t newNodeID : NEW_NODE_IDS)
  {
    config.newNodeID = newNodeID;

    HARNESS_REQUIRE_EQ(runNodeConfig(bus, loop, config, error), Atams::PROCESS_COMPLETE);
    HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NONE);

    checkNodeConfigVars(newNodeID, static_cast<uint8_t>(config.bitrateOption), config.watchdogPeriod);

    config.currentNodeID = newNodeID;
  }

  checkBusInitAtNodeID(bus, loop, hubNode, Atams::NODE_ID_UNCONFIGURED);

  loop.stop();
}

/**
 * @brief In the configuration state, a write of the Hub's ID to VAR_NODE_ID is NACKed and
 *        the Node keeps its config. A write of a valid ID is then acknowledged, so it was the
 *        value that was refused.
 */
void testConfigWriteHubID(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode;
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error        {Atams::ERROR_NONE};
  bool                       ackReceived  {true};
  uint8_t                    configStatus {Atams::CONFIGURATION_STATUS_INACTIVE};

  addConnectedTestNode(router, loop);

  loop.start();

  checkBusInitAtNodeID(bus, loop, hubNode, BlockUniversal::DEFAULT_NODE_ID);

  HARNESS_REQUIRE_EQ(hubNode.setWriteUntilAck(BlockUniversal::VAR_CONFIGURATION_PASSKEY, Atams::CONFIGURATION_PASSKEY_ACCESS), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(beginAndFinishUpdateCycle(bus, loop, hubNode, UPDATE_CYCLE_SINGLE_NODE, error), Atams::PROCESS_COMPLETE);
  HARNESS_REQUIRE_EQ(Atams::getVar(BlockUniversal::VAR_CONFIGURATION_STATUS, configStatus), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(configStatus, static_cast<uint8_t>(Atams::CONFIGURATION_STATUS_ACTIVE));

  HARNESS_REQUIRE_EQ(hubNode.setWriteUntilAck(BlockUniversal::VAR_NODE_ID, Atams::NODE_ID_HUB), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(beginAndFinishUpdateCycle(bus, loop, hubNode, UPDATE_CYCLE_SINGLE_NODE, error), Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NACK_RECEIVED);
  HARNESS_CHECK_EQ(hubNode.isWriteAcked(BlockUniversal::VAR_NODE_ID, ackReceived), Atams::ERROR_NONE);
  HARNESS_CHECK(!ackReceived);

  checkDefaultConfigVars();

  HARNESS_REQUIRE_EQ(hubNode.setWriteUntilAck(BlockUniversal::VAR_NODE_ID, NEW_NODE_ID), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(beginAndFinishUpdateCycle(bus, loop, hubNode, UPDATE_CYCLE_SINGLE_NODE, error), Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(hubNode.isWriteAcked(BlockUniversal::VAR_NODE_ID, ackReceived), Atams::ERROR_NONE);
  HARNESS_CHECK(ackReceived);

  loop.stop();
}

/**
 * @brief A Node with the Hub's ID stored in NVM boots as unconfigured, and its variable
 *        matches the ID it answers at.
 */
void testConfigStoredHubID(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode;
  AtamsTestHarness::StepLoop loop(router, mode);
  uint8_t                    nodeID {Atams::NODE_ID_HUB};

  addConnectedTestNode(router, loop);

  HARNESS_REQUIRE_EQ(Atams::setVar(BlockUniversal::VAR_NODE_ID, Atams::NODE_ID_HUB), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(Atams::storeAll(), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(Atams::getVar(BlockUniversal::VAR_NODE_ID, nodeID), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(nodeID, Atams::NODE_ID_UNCONFIGURED);

  loop.start();

  checkBusInitAtNodeID(bus, loop, hubNode, Atams::NODE_ID_UNCONFIGURED);

  loop.stop();
}

/**
 * @brief A new bitrate is stored by the config process, but comms keep the old one, including
 *        when the store restarts them. The Node only uses the new bitrate after a power cycle.
 */
void testConfigBitrateAppliedOnInit(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error {Atams::ERROR_NONE};

  addConnectedTestNode(router, loop);

  HARNESS_CHECK_EQ(Atams::NodePlatform::getCommsBitrateOption(), Atams::BITRATE_OPTION_0);

  const uint32_t commsStartCount {Atams::NodePlatform::getCommsStartCount()};

  loop.start();

  HARNESS_REQUIRE_EQ(runNodeConfig(bus, loop, s_newConfig, error), Atams::PROCESS_COMPLETE);

  checkNewConfigVars();

  /* The store must have restarted comms, or this would not show the restart kept the old bitrate */
  HARNESS_CHECK(Atams::NodePlatform::getCommsStartCount() > commsStartCount);
  HARNESS_CHECK_EQ(Atams::NodePlatform::getCommsBitrateOption(), Atams::BITRATE_OPTION_0);

  HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(Atams::NodePlatform::getCommsBitrateOption(), s_newConfig.bitrateOption);

  loop.stop();
}

/**
 * @brief In the configuration state, a write of a bitrate option above the highest is NACKed
 *        and the Node keeps its config. A write of the highest option is then acknowledged.
 */
void testConfigWriteInvalidBitrate(const AtamsTestHarness::Mode_t mode)
{
  static constexpr uint8_t HIGHEST_OPTION {static_cast<uint8_t>(Atams::BITRATE_OPTION_9)};
  static constexpr uint8_t INVALID_OPTION {HIGHEST_OPTION + 1U};

  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode;
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error        {Atams::ERROR_NONE};
  bool                       ackReceived  {true};
  uint8_t                    configStatus {Atams::CONFIGURATION_STATUS_INACTIVE};

  addConnectedTestNode(router, loop);

  loop.start();

  checkBusInitAtNodeID(bus, loop, hubNode, BlockUniversal::DEFAULT_NODE_ID);

  HARNESS_REQUIRE_EQ(hubNode.setWriteUntilAck(BlockUniversal::VAR_CONFIGURATION_PASSKEY, Atams::CONFIGURATION_PASSKEY_ACCESS), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(beginAndFinishUpdateCycle(bus, loop, hubNode, UPDATE_CYCLE_SINGLE_NODE, error), Atams::PROCESS_COMPLETE);
  HARNESS_REQUIRE_EQ(Atams::getVar(BlockUniversal::VAR_CONFIGURATION_STATUS, configStatus), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(configStatus, static_cast<uint8_t>(Atams::CONFIGURATION_STATUS_ACTIVE));

  HARNESS_REQUIRE_EQ(hubNode.setWriteUntilAck(BlockUniversal::VAR_BITRATE, INVALID_OPTION), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(beginAndFinishUpdateCycle(bus, loop, hubNode, UPDATE_CYCLE_SINGLE_NODE, error), Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NACK_RECEIVED);
  HARNESS_CHECK_EQ(hubNode.isWriteAcked(BlockUniversal::VAR_BITRATE, ackReceived), Atams::ERROR_NONE);
  HARNESS_CHECK(!ackReceived);

  checkDefaultConfigVars();

  HARNESS_REQUIRE_EQ(hubNode.setWriteUntilAck(BlockUniversal::VAR_BITRATE, HIGHEST_OPTION), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(beginAndFinishUpdateCycle(bus, loop, hubNode, UPDATE_CYCLE_SINGLE_NODE, error), Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(hubNode.isWriteAcked(BlockUniversal::VAR_BITRATE, ackReceived), Atams::ERROR_NONE);
  HARNESS_CHECK(ackReceived);

  loop.stop();
}

/**
 * @brief Cancelling the configuration state puts back a Node ID, bitrate and watchdog period
 *        that were written but not applied.
 */
void testConfigCancelRestoresVars(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode;
  Atams::NodeActions         nodeActions;
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error        {Atams::ERROR_NONE};
  uint8_t                    configStatus {Atams::CONFIGURATION_STATUS_ACTIVE};

  addConnectedTestNode(router, loop);

  loop.start();

  checkBusInitAtNodeID(bus, loop, hubNode, BlockUniversal::DEFAULT_NODE_ID);

  nodeActions.beginConfigStateEntry(hubNode);
  HARNESS_REQUIRE_EQ(runNodeActionsProcess(bus, loop, hubNode, nodeActions, &Atams::NodeActions::updateConfigStateEntry, error),
                     Atams::PROCESS_COMPLETE);

  HARNESS_REQUIRE_EQ(hubNode.setWriteUntilAck(BlockUniversal::VAR_NODE_ID,         s_newConfig.newNodeID),                           Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(hubNode.setWriteUntilAck(BlockUniversal::VAR_BITRATE,         static_cast<uint8_t>(s_newConfig.bitrateOption)), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(hubNode.setWriteUntilAck(BlockUniversal::VAR_WATCHDOG_PERIOD, s_newConfig.watchdogPeriod),                      Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(beginAndFinishUpdateCycle(bus, loop, hubNode, UPDATE_CYCLE_SINGLE_NODE, error), Atams::PROCESS_COMPLETE);

  checkNewConfigVars();

  nodeActions.beginConfigStateExit(hubNode, false, std::nullopt);
  HARNESS_CHECK_EQ(runNodeActionsProcess(bus, loop, hubNode, nodeActions, &Atams::NodeActions::updateConfigStateExit, error),
                   Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);

  checkDefaultConfigVars();

  HARNESS_CHECK_EQ(Atams::getVar(BlockUniversal::VAR_CONFIGURATION_STATUS, configStatus), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(configStatus, static_cast<uint8_t>(Atams::CONFIGURATION_STATUS_INACTIVE));

  loop.stop();
}

/**
 * @brief Request a store and an exit from the configuration state in one packet, after writing
 *        a new config. Check the store runs before the exit, the exit happens once, and the
 *        new config is stored.
 */
static void checkConfigStoreAndExit(const AtamsTestHarness::Mode_t mode, const uint32_t exitPasskey)
{
  const AtamsTestHarness::Deadline deadline(HANG_TIMEOUT_MS);

  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode;
  Atams::NodeActions         nodeActions;
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error        {Atams::ERROR_NONE};
  uint8_t                    configStatus {Atams::CONFIGURATION_STATUS_ACTIVE};

  const bool applied {exitPasskey == Atams::CONFIGURATION_PASSKEY_APPLY};

  addConnectedTestNode(router, loop);

  loop.start();

  checkBusInitAtNodeID(bus, loop, hubNode, BlockUniversal::DEFAULT_NODE_ID);

  nodeActions.beginConfigStateEntry(hubNode);
  HARNESS_REQUIRE_EQ(runNodeActionsProcess(bus, loop, hubNode, nodeActions, &Atams::NodeActions::updateConfigStateEntry, error),
                     Atams::PROCESS_COMPLETE);

  HARNESS_REQUIRE_EQ(hubNode.setWriteUntilAck(BlockUniversal::VAR_NODE_ID,         s_newConfig.newNodeID),                           Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(hubNode.setWriteUntilAck(BlockUniversal::VAR_BITRATE,         static_cast<uint8_t>(s_newConfig.bitrateOption)), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(hubNode.setWriteUntilAck(BlockUniversal::VAR_WATCHDOG_PERIOD, s_newConfig.watchdogPeriod),                      Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(beginAndFinishUpdateCycle(bus, loop, hubNode, UPDATE_CYCLE_SINGLE_NODE, error), Atams::PROCESS_COMPLETE);

  HARNESS_REQUIRE_EQ(hubNode.setWriteUntilAck(BlockUniversal::VAR_STORE_ALL,             Atams::STORE_ALL_PASSCODE), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(hubNode.setWriteUntilAck(BlockUniversal::VAR_CONFIGURATION_PASSKEY, exitPasskey),               Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(beginAndFinishUpdateCycle(bus, loop, hubNode, UPDATE_CYCLE_SINGLE_NODE, error), Atams::PROCESS_COMPLETE);

  /* The Node's comms restart after the store, so they show that it has finished */
  const uint32_t commsStartCount {Atams::NodePlatform::getCommsStartCount()};

  while (Atams::NodePlatform::getCommsStartCount() == commsStartCount)
  {
    if (deadline.expired()) HARNESS_FAIL("The Node did not run the store");

    loop.step();
  }

  HARNESS_CHECK_EQ(Atams::NodePlatform::getConfigurationEraseCount(), 1U);
  HARNESS_CHECK_EQ(Atams::NodePlatform::getConfigurationExitCount(),  1U);

  HARNESS_CHECK_EQ(Atams::getVar(BlockUniversal::VAR_CONFIGURATION_STATUS, configStatus), Atams::ERROR_NONE);

  if (applied)
  {
    HARNESS_CHECK_EQ(configStatus, static_cast<uint8_t>(Atams::CONFIGURATION_STATUS_APPLIED));
    checkNewConfigVars();
  }
  else
  {
    HARNESS_CHECK_EQ(configStatus, static_cast<uint8_t>(Atams::CONFIGURATION_STATUS_INACTIVE));
    checkDefaultConfigVars();
  }

  /* The store ran before the exit, so a cancel does not change what was stored */
  HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NONE);
  checkNewConfigVars();

  loop.stop();
}

/**
 * @brief A store requested in the same packet as applying the config runs before the Node
 *        leaves the configuration state.
 */
void testConfigStoreAndApply(const AtamsTestHarness::Mode_t mode)
{
  checkConfigStoreAndExit(mode, Atams::CONFIGURATION_PASSKEY_APPLY);
}

/**
 * @brief A store requested in the same packet as cancelling the config runs before the Node
 *        leaves the configuration state.
 */
void testConfigStoreAndCancel(const AtamsTestHarness::Mode_t mode)
{
  checkConfigStoreAndExit(mode, Atams::CONFIGURATION_PASSKEY_CANCEL);
}

/**
 * @brief The NodeActions setters each change only their own config variable, and the Hub Node
 *        follows a new Node ID. After a store and a power cycle the Node keeps all three
 *        values, uses the new bitrate and answers at its new ID.
 */
void testConfigIndividualSetters(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode;
  Atams::NodeActions         nodeActions;
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error {Atams::ERROR_NONE};

  addConnectedTestNode(router, loop);

  loop.start();

  checkBusInitAtNodeID(bus, loop, hubNode, BlockUniversal::DEFAULT_NODE_ID);

  nodeActions.beginSetWatchdogPeriod(hubNode, s_newConfig.watchdogPeriod);
  HARNESS_REQUIRE_EQ(runNodeActionsProcess(bus, loop, hubNode, nodeActions, &Atams::NodeActions::updateSetWatchdogPeriod, error),
                     Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);
  checkNodeConfigVars(BlockUniversal::DEFAULT_NODE_ID, BlockUniversal::DEFAULT_BITRATE, s_newConfig.watchdogPeriod);

  HARNESS_REQUIRE_EQ(nodeActions.beginSetNodeID(hubNode, s_newConfig.newNodeID), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(runNodeActionsProcess(bus, loop, hubNode, nodeActions, &Atams::NodeActions::updateSetNodeID, error),
                     Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(hubNode.getNodeID(), s_newConfig.newNodeID);
  checkNodeConfigVars(s_newConfig.newNodeID, BlockUniversal::DEFAULT_BITRATE, s_newConfig.watchdogPeriod);

  HARNESS_REQUIRE_EQ(nodeActions.beginSetBitrate(hubNode, s_newConfig.bitrateOption), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(runNodeActionsProcess(bus, loop, hubNode, nodeActions, &Atams::NodeActions::updateSetBitrate, error),
                     Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(hubNode.getNodeID(), s_newConfig.newNodeID);
  checkNewConfigVars();

  nodeActions.beginStorageProcess(hubNode);
  HARNESS_REQUIRE_EQ(runNodeActionsProcess(bus, loop, hubNode, nodeActions, &Atams::NodeActions::updateStoreAll, error),
                     Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(Atams::NodePlatform::getCommsBitrateOption(), Atams::BITRATE_OPTION_0);

  HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NONE);

  checkNewConfigVars();
  HARNESS_CHECK_EQ(Atams::NodePlatform::getCommsBitrateOption(), s_newConfig.bitrateOption);

  HARNESS_CHECK_EQ(runBusInit(bus, loop, error), Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);

  loop.stop();
}

/**
 * @brief A NodeActions setter fails when the Node refuses the configuration state, the Node
 *        keeps its config, and a later setter succeeds once the Node allows it.
 */
void testConfigIndividualSetterDenied(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode;
  Atams::NodeActions         nodeActions;
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error {Atams::ERROR_NONE};

  addConnectedTestNode(router, loop);

  loop.start();

  checkBusInitAtNodeID(bus, loop, hubNode, BlockUniversal::DEFAULT_NODE_ID);

  Atams::NodePlatform::setConfigurationAllowed(false);

  HARNESS_REQUIRE_EQ(nodeActions.beginSetBitrate(hubNode, s_newConfig.bitrateOption), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(runNodeActionsProcess(bus, loop, hubNode, nodeActions, &Atams::NodeActions::updateSetBitrate, error),
                   Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error, Atams::ERROR_CONFIGURATION_STATE_DENIED);
  checkDefaultConfigVars();

  Atams::NodePlatform::setConfigurationAllowed(true);

  HARNESS_REQUIRE_EQ(nodeActions.beginSetBitrate(hubNode, s_newConfig.bitrateOption), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(runNodeActionsProcess(bus, loop, hubNode, nodeActions, &Atams::NodeActions::updateSetBitrate, error),
                   Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);

  loop.stop();
}

} /* End Namespace - AtamsTests */


/**
  * @}End of File
  */
