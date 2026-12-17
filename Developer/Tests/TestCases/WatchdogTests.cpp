/**
  ******************************************************************************
  * @file    WatchdogTests.cpp
  *
  * @author  D. Baines
  *
  * @brief   Tests of the Node watchdog, with one Node on the router.
  *
  * @details The Node's watchdog fault trips when no request has been processed for the
  *          watchdog period, and stays active until the Hub clears it with the
  *          NodeActions clear watchdog fault process. Each test sets the period with the
  *          config process, then keeps a read stream of VAR_WATCHDOG_FAULT_ACTIVE on the
  *          Hub Node, so every update cycle both feeds the watchdog and reads the fault.
  *          NodeActions processes are run as the GUI runs them: one update per completed
  *          update cycle.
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
#include "Harness/HarnessUtilities.hpp"
#include "Hub/Bus.hpp"
#include "Hub/Node.hpp"
#include "Hub/NodeActions.hpp"
#include "Maps/Hub/MapTest/MapTest.hpp"
#include "Node/CommsCore/CommsCore.hpp"
#include "Shared/Maps/BlockUniversal.hpp"
#include "TestHelpers.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

namespace BlockUniversal = Atams::BlockUniversal;

/*************************************************************************************/
/* PRIVATE TYPEDEFS                                                                  */
/*************************************************************************************/

/** @brief A NodeActions update function, run once per completed update cycle */
typedef Atams::ProcessState_t (Atams::NodeActions::*NodeActionsUpdate_t)(Atams::Error_t &error);

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

/* Only stops a hung NodeActions process */
static constexpr uint32_t HANG_TIMEOUT_MS {10000U};

static constexpr uint8_t WATCHDOG_NODE_ID {FIRST_TEST_NODE_ID};

static constexpr uint32_t WATCHDOG_PERIOD_MS {100U};

/* Allowed past the period for the Node's next update to see the fault, so OS scheduling delays don't fail the test */
static constexpr uint32_t TRIP_MARGIN_MS {100U};

/* How long the tests keep the watchdog fed to show it doesn't trip */
static constexpr uint32_t FED_DURATION_MS {3U * WATCHDOG_PERIOD_MS};

/* How long the disabled watchdog goes without requests */
static constexpr uint32_t DISABLED_WAIT_MS {2U * WATCHDOG_PERIOD_MS};

static constexpr uint8_t CLEAR_COUNT {2U};

/* Below the time a store leaves the Node deaf, so the store would trip the watchdog if it counted, and above the
 * longest gap the Hub's requests leave once the Node hears again, which is one response timeout */
static constexpr uint32_t STORE_WATCHDOG_PERIOD_MS {75U};

static_assert(STORE_WATCHDOG_PERIOD_MS < Atams::NodePlatform::NVM_ERASE_DELAY_MS,
              "A store must leave the Node deaf for longer than the watchdog period");
static_assert(STORE_WATCHDOG_PERIOD_MS > Atams::HubPlatform::BUS_RESPONSE_TIMEOUT,
              "The watchdog period must cover the Hub's longest gap between requests");

/* VAR_WATCHDOG_FAULT_ACTIVE values */
static constexpr uint8_t FAULT_INACTIVE {0U};
static constexpr uint8_t FAULT_ACTIVE   {1U};

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

/**
 * @brief Stream reads of VAR_WATCHDOG_FAULT_ACTIVE, so every update cycle feeds the watchdog
 *        and reads the fault. Must be started again after every NodeActions process, which
 *        clears the Hub Node's Universal var requests when it ends.
 */
static void startFaultReadStream(Atams::Node &hubNode)
{
  HARNESS_REQUIRE_EQ(hubNode.clearDataReadySetReadStream(BlockUniversal::VAR_WATCHDOG_FAULT_ACTIVE), Atams::ERROR_NONE);
}

/**
 * @brief Give the Node WATCHDOG_NODE_ID and watchdogPeriod with the config process, add the
 *        Hub Node to the Bus and complete Bus init, then stream reads of
 *        VAR_WATCHDOG_FAULT_ACTIVE. The loop must be started.
 */
static void setUpWatchdogNode(Atams::Bus                 &bus,
                              AtamsTestHarness::StepLoop &loop,
                              Atams::Node                &hubNode,
                              const uint32_t              watchdogPeriod)
{
  const Atams::NodeConfig_t config
  {
    BlockUniversal::DEFAULT_NODE_ID,
    WATCHDOG_NODE_ID,
    static_cast<Atams::BitrateOption_t>(BlockUniversal::DEFAULT_BITRATE),
    watchdogPeriod
  };

  Atams::Error_t error {Atams::ERROR_NONE};

  HARNESS_REQUIRE_EQ(runNodeConfig(bus, loop, config, error),     Atams::PROCESS_COMPLETE);
  HARNESS_REQUIRE_EQ(hubNode.init(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(bus.addNodeToBus(hubNode),                  Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(runBusInit(bus, loop, error),               Atams::PROCESS_COMPLETE);

  startFaultReadStream(hubNode);
}

/**
 * @brief  Run one Async update cycle and process its response.
 *
 * @return Bus::processResponseBuffers()'s result.
 */
static Atams::Error_t runCycle(Atams::Bus &bus, AtamsTestHarness::StepLoop &loop, Atams::Node &hubNode)
{
  Atams::Error_t error {Atams::ERROR_NONE};

  HARNESS_REQUIRE_EQ(beginAndFinishUpdateCycle(bus, loop, hubNode, UPDATE_CYCLE_ASYNC, error), Atams::PROCESS_COMPLETE);

  return (bus.processResponseBuffers());
}

/**
 * @brief  Run one update cycle that feeds the watchdog.
 *
 * @return VAR_WATCHDOG_FAULT_ACTIVE as the cycle read it.
 */
static uint8_t runFeedingCycle(Atams::Bus &bus, AtamsTestHarness::StepLoop &loop, Atams::Node &hubNode)
{
  uint8_t faultActive {FAULT_INACTIVE};

  HARNESS_REQUIRE_EQ(runCycle(bus, loop, hubNode), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(hubNode.getVarIfDataReady(BlockUniversal::VAR_WATCHDOG_FAULT_ACTIVE, faultActive), Atams::ERROR_NONE);

  return (faultActive);
}

/**
 * @brief Run feeding update cycles for durationMs, checking the fault stays inactive on the
 *        Node and as the Hub reads it.
 */
static void checkNoFaultWhileFed(Atams::Bus                 &bus,
                                 AtamsTestHarness::StepLoop &loop,
                                 Atams::Node                &hubNode,
                                 const uint32_t              durationMs)
{
  const AtamsTestHarness::Deadline deadline(durationMs);

  while (!deadline.expired())
  {
    HARNESS_REQUIRE_EQ(runFeedingCycle(bus, loop, hubNode), FAULT_INACTIVE);
    HARNESS_REQUIRE(!Atams::getWatchdogFault());
  }
}

/**
 * @brief Feed the watchdog once, then stop requests and check the fault trips after
 *        watchdogPeriod but within TRIP_MARGIN_MS of it, and the Hub then reads it as active.
 */
static void checkFaultTripsAfterPeriod(Atams::Bus                 &bus,
                                       AtamsTestHarness::StepLoop &loop,
                                       Atams::Node                &hubNode,
                                       const uint32_t              watchdogPeriod)
{
  const uint32_t lastFeedStartMs {AtamsTestHarness::getMillis()};

  HARNESS_REQUIRE_EQ(runFeedingCycle(bus, loop, hubNode), FAULT_INACTIVE);

  const AtamsTestHarness::Deadline deadline(watchdogPeriod + TRIP_MARGIN_MS);

  while (!Atams::getWatchdogFault())
  {
    if (deadline.expired()) HARNESS_FAIL("Watchdog fault did not trip within the period and margin");

    loop.step();
  }

  HARNESS_CHECK((AtamsTestHarness::getMillis() - lastFeedStartMs) > watchdogPeriod);

  HARNESS_CHECK_EQ(runFeedingCycle(bus, loop, hubNode), FAULT_ACTIVE);
}

/**
 * @brief  Run a NodeActions process, already begun, as the GUI does: one update per
 *         completed update cycle, until it is no longer in progress. Cycle errors are left
 *         to the process, which expects missed responses (e.g. during a store).
 *
 * @param[out] error The process error, as the update function reports it.
 *
 * @return The final process state.
 */
static Atams::ProcessState_t runNodeActionsProcess(Atams::Bus                 &bus,
                                                   AtamsTestHarness::StepLoop &loop,
                                                   Atams::Node                &hubNode,
                                                   Atams::NodeActions         &nodeActions,
                                                   const NodeActionsUpdate_t   updateFunction,
                                                   Atams::Error_t             &error)
{
  const AtamsTestHarness::Deadline deadline(HANG_TIMEOUT_MS);

  for (;;)
  {
    const Atams::ProcessState_t state {(nodeActions.*updateFunction)(error)};

    if (state != Atams::PROCESS_IN_PROGRESS)
    {
      startFaultReadStream(hubNode);
      return (state); /* Early Return */
    }

    if (deadline.expired()) HARNESS_FAIL("runNodeActionsProcess() timed out");

    static_cast<void>(runCycle(bus, loop, hubNode));
  }
}

/**
 * @brief Clear the watchdog fault with the NodeActions process, and check the process
 *        completes and the Node's fault is inactive.
 */
static void checkClearWatchdogFault(Atams::Bus                 &bus,
                                    AtamsTestHarness::StepLoop &loop,
                                    Atams::Node                &hubNode,
                                    Atams::NodeActions         &nodeActions)
{
  Atams::Error_t error {Atams::ERROR_NONE};

  nodeActions.beginClearWatchdogFault(hubNode);

  HARNESS_CHECK_EQ(runNodeActionsProcess(bus, loop, hubNode, nodeActions, &Atams::NodeActions::updateClearWatchdogFault, error),
                   Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);

  HARNESS_CHECK(!Atams::getWatchdogFault());
}

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief With a watchdog period of 0, the fault never trips, however long the Node goes
 *        without requests.
 */
void testWatchdogDisabled(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode(WATCHDOG_NODE_ID);
  AtamsTestHarness::StepLoop loop(router, mode);

  addConnectedTestNode(router, loop);

  loop.start();

  setUpWatchdogNode(bus, loop, hubNode, BlockUniversal::DEFAULT_WATCHDOG_PERIOD);

  HARNESS_REQUIRE_EQ(runFeedingCycle(bus, loop, hubNode), FAULT_INACTIVE);

  const AtamsTestHarness::Deadline deadline(DISABLED_WAIT_MS);

  while (!deadline.expired())
  {
    loop.step();
  }

  HARNESS_CHECK(!Atams::getWatchdogFault());
  HARNESS_CHECK_EQ(runFeedingCycle(bus, loop, hubNode), FAULT_INACTIVE);

  loop.stop();
}

/**
 * @brief The fault never trips while update cycles keep feeding the watchdog.
 */
void testWatchdogNoFaultWhileFed(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode(WATCHDOG_NODE_ID);
  AtamsTestHarness::StepLoop loop(router, mode);

  addConnectedTestNode(router, loop);

  loop.start();

  setUpWatchdogNode(bus, loop, hubNode, WATCHDOG_PERIOD_MS);

  checkNoFaultWhileFed(bus, loop, hubNode, FED_DURATION_MS);

  loop.stop();
}

/**
 * @brief Once requests stop, the fault trips after the watchdog period, and the Hub reads it
 *        as active.
 */
void testWatchdogFaultAfterPeriod(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode(WATCHDOG_NODE_ID);
  AtamsTestHarness::StepLoop loop(router, mode);

  addConnectedTestNode(router, loop);

  loop.start();

  setUpWatchdogNode(bus, loop, hubNode, WATCHDOG_PERIOD_MS);

  checkFaultTripsAfterPeriod(bus, loop, hubNode, WATCHDOG_PERIOD_MS);

  loop.stop();
}

/**
 * @brief Requests the Node aborts don't feed the watchdog: with every request aborted, the
 *        fault trips while the Hub keeps sending.
 */
void testWatchdogAbortedRequestsDontFeed(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode(WATCHDOG_NODE_ID);
  AtamsTestHarness::StepLoop loop(router, mode);

  addConnectedTestNode(router, loop);

  loop.start();

  setUpWatchdogNode(bus, loop, hubNode, WATCHDOG_PERIOD_MS);
  setRouterContentFaultInfo(router);

  HARNESS_REQUIRE(router.setForcedFault(AtamsTestHarness::FAULT_BAD_VAR_ID, Atams::MESSAGE_REQUEST));

  const AtamsTestHarness::Deadline deadline(WATCHDOG_PERIOD_MS + TRIP_MARGIN_MS);

  while (!Atams::getWatchdogFault())
  {
    if (deadline.expired()) HARNESS_FAIL("Watchdog fault did not trip while every request aborted");

    HARNESS_REQUIRE_EQ(runCycle(bus, loop, hubNode),                 Atams::ERROR_ABORTED_RESPONSE);
    HARNESS_REQUIRE_EQ(hubNode.getAbortedResponseDetails().error, Atams::ERROR_VAR_ID);
  }

  HARNESS_REQUIRE(router.setForcedFault(AtamsTestHarness::FAULT_NONE, Atams::MESSAGE_UNKNOWN));

  HARNESS_CHECK_EQ(runFeedingCycle(bus, loop, hubNode), FAULT_ACTIVE);

  loop.stop();
}

/**
 * @brief The NodeActions clear process clears an active fault, the fault stays inactive while
 *        the watchdog is fed, and it trips and clears again a second time.
 */
void testWatchdogClear(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode(WATCHDOG_NODE_ID);
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::NodeActions         nodeActions;

  addConnectedTestNode(router, loop);

  loop.start();

  setUpWatchdogNode(bus, loop, hubNode, WATCHDOG_PERIOD_MS);

  for (uint8_t clearIndex {0U}; clearIndex < CLEAR_COUNT; clearIndex++)
  {
    checkFaultTripsAfterPeriod(bus, loop, hubNode, WATCHDOG_PERIOD_MS);

    checkClearWatchdogFault(bus, loop, hubNode, nodeActions);

    checkNoFaultWhileFed(bus, loop, hubNode, FED_DURATION_MS);
  }

  loop.stop();
}

/**
 * @brief The clear process completes with no fault active and leaves the watchdog working:
 *        the fault still trips after the period and clears again.
 */
void testWatchdogClearWhileInactive(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode(WATCHDOG_NODE_ID);
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::NodeActions         nodeActions;

  addConnectedTestNode(router, loop);

  loop.start();

  setUpWatchdogNode(bus, loop, hubNode, WATCHDOG_PERIOD_MS);

  checkClearWatchdogFault(bus, loop, hubNode, nodeActions);

  checkFaultTripsAfterPeriod(bus, loop, hubNode, WATCHDOG_PERIOD_MS);

  checkClearWatchdogFault(bus, loop, hubNode, nodeActions);

  loop.stop();
}

/**
 * @brief A store leaves the Node deaf for longer than the watchdog period, but doesn't trip
 *        the fault, as the watchdog restarts when the Node can hear again.
 */
void testWatchdogStoreDoesNotTrip(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode(WATCHDOG_NODE_ID);
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::NodeActions         nodeActions;
  Atams::Error_t             error {Atams::ERROR_NONE};

  addConnectedTestNode(router, loop);

  loop.start();

  setUpWatchdogNode(bus, loop, hubNode, STORE_WATCHDOG_PERIOD_MS);

  HARNESS_REQUIRE_EQ(runFeedingCycle(bus, loop, hubNode), FAULT_INACTIVE);

  nodeActions.beginStorageProcess(hubNode);

  HARNESS_CHECK_EQ(runNodeActionsProcess(bus, loop, hubNode, nodeActions, &Atams::NodeActions::updateStoreAll, error),
                   Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);

  HARNESS_CHECK(!Atams::getWatchdogFault());
  HARNESS_CHECK_EQ(runFeedingCycle(bus, loop, hubNode), FAULT_INACTIVE);

  loop.stop();
}

} /* End Namespace - AtamsTests */


/**
  * @}End of File
  */
