/**
  ******************************************************************************
  * @file    UpdateCycleTests.cpp
  *
  * @author  D. Baines
  *
  * @brief   Tests of the guards around beginning and running update cycles, with one
  *          Node on the router.
  *
  * @details Covers update cycles refused while another cycle is in progress or for a Node
  *          not on the Bus, and run calls for a process that is not in progress: they must
  *          not disturb the process that is, nor change the result of a cycle that has
  *          completed.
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
#include <vector>

#include "Harness/Assertions.hpp"
#include "Harness/Router.hpp"
#include "Harness/StepLoop.hpp"
#include "Harness/HarnessUtilities.hpp"
#include "Hub/Bus.hpp"
#include "Hub/Node.hpp"
#include "Maps/Hub/MapTest/MapTest.hpp"
#include "Shared/Maps/BlockUniversal.hpp"
#include "TestHelpers.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

/*************************************************************************************/
/* PRIVATE TYPEDEFS                                                                  */
/*************************************************************************************/

/** @brief The Bus processes finishProcess() can progress */
enum BusProcess_t: uint8_t
{
  BUS_PROCESS_BUS_INIT          = 0U,
  BUS_PROCESS_NODE_CONFIG       = 1U,
  BUS_PROCESS_SYNC_CYCLE        = 2U,
  BUS_PROCESS_SINGLE_NODE_CYCLE = 3U
};

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

/* Only stops a hung test. Well above any library timeout */
static constexpr uint32_t HANG_TIMEOUT_MS {10000U};

/* Loop steps after the stray run calls, enough for anything they sent to reach the bus */
static constexpr uint16_t STEPS_AFTER_STRAY_RUNS {20U};

static constexpr Atams::NodeConfig_t s_nodeConfig
{
  /* .currentNodeID  = */ Atams::BlockUniversal::DEFAULT_NODE_ID,
  /* .newNodeID      = */ FIRST_TEST_NODE_ID,
  /* .bitrateOption  = */ static_cast<Atams::BitrateOption_t>(Atams::BlockUniversal::DEFAULT_BITRATE),
  /* .watchdogPeriod = */ Atams::BlockUniversal::DEFAULT_WATCHDOG_PERIOD
};

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

/**
 * @brief Set up a Bus with one Node with setUpOneNodeBus(), start the loop and complete Bus init.
 */
static void setUpInitialisedOneNodeBus(AtamsTestHarness::Router   &router,
                                       AtamsTestHarness::StepLoop &loop,
                                       Atams::Bus                 &bus,
                                       Atams::Node                &hubNode)
{
  Atams::Error_t error {Atams::ERROR_NONE};

  setUpOneNodeBus(router, loop, bus, hubNode, Atams::MapTest::hubMemoryMap);

  loop.start();

  HARNESS_REQUIRE_EQ(runBusInit(bus, loop, error), Atams::PROCESS_COMPLETE);
  HARNESS_REQUIRE_EQ(error, Atams::ERROR_NONE);
}

/**
 * @brief Progress a process that has already begun until it is no longer in progress.
 *
 * @return The process state it ended in.
 */
static Atams::ProcessState_t finishProcess(Atams::Bus                 &bus,
                                           AtamsTestHarness::StepLoop &loop,
                                           const BusProcess_t          process,
                                           Atams::Error_t             &error)
{
  const AtamsTestHarness::Deadline deadline(HANG_TIMEOUT_MS);

  for (;;)
  {
    Atams::ProcessState_t state {Atams::PROCESS_IN_PROGRESS};

    switch (process)
    {
      case BUS_PROCESS_BUS_INIT:          state = bus.updateBusInitProcess(error);       break;
      case BUS_PROCESS_NODE_CONFIG:       state = bus.updateSetNodeConfigProcess(error); break;
      case BUS_PROCESS_SYNC_CYCLE:        state = bus.runUpdateCycleSync(error);         break;
      case BUS_PROCESS_SINGLE_NODE_CYCLE: state = bus.runSingleNodeUpdateCycle(error);   break;

      default:
        HARNESS_FAIL("finishProcess() given an invalid process");
        break;
    }

    if (state != Atams::PROCESS_IN_PROGRESS) return (state); /* Early Return */

    if (deadline.expired()) HARNESS_FAIL("finishProcess() timed out");

    loop.step();
  }
}

/**
 * @brief Call runUpdateCycleSync() for a Bus whose full Bus update cycle is not in progress.
 *        Its result is not checked: only its effect on the process in progress is.
 */
static void callStrayRunUpdateCycleSync(Atams::Bus &bus)
{
  Atams::Error_t strayError {Atams::ERROR_NONE};

  static_cast<void>(bus.runUpdateCycleSync(strayError));
}

static void checkStrayRunResult(const Atams::ProcessState_t state, const Atams::Error_t error)
{
  HARNESS_CHECK_EQ(state, Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);
}

static uint32_t getLastTrafficSequence(const AtamsTestHarness::Router &router)
{
  const std::vector<AtamsTestHarness::TrafficLogEntry> trafficLog {router.getTrafficLog()};

  HARNESS_REQUIRE(trafficLog.empty() == false);

  return (trafficLog.back().sequence);
}

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief While an update cycle is in progress, no other update cycle can begin.
 */
void testUpdateCycleBeginInProgress(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode(Atams::BlockUniversal::DEFAULT_NODE_ID);
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error {Atams::ERROR_NONE};

  setUpInitialisedOneNodeBus(router, loop, bus, hubNode);

  HARNESS_REQUIRE_EQ(bus.beginUpdateCycle(), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(bus.beginUpdateCycle(),                  Atams::ERROR_UPDATE_CYCLE_IN_PROGRESS);
  HARNESS_CHECK_EQ(bus.beginSingleNodeUpdateCycle(hubNode), Atams::ERROR_UPDATE_CYCLE_IN_PROGRESS);

  HARNESS_CHECK_EQ(finishProcess(bus, loop, BUS_PROCESS_SYNC_CYCLE, error), Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);

  HARNESS_REQUIRE_EQ(bus.beginSingleNodeUpdateCycle(hubNode), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(bus.beginUpdateCycle(),                  Atams::ERROR_UPDATE_CYCLE_IN_PROGRESS);
  HARNESS_CHECK_EQ(bus.beginSingleNodeUpdateCycle(hubNode), Atams::ERROR_UPDATE_CYCLE_IN_PROGRESS);

  HARNESS_CHECK_EQ(finishProcess(bus, loop, BUS_PROCESS_SINGLE_NODE_CYCLE, error), Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);

  loop.stop();
}

/**
 * @brief A single Node update cycle cannot begin for a Node that is not on the Bus.
 */
void testUpdateCycleNodeNotOnBus(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode(Atams::BlockUniversal::DEFAULT_NODE_ID);
  Atams::Node                nodeNotOnBus(FIRST_TEST_NODE_ID);
  AtamsTestHarness::StepLoop loop(router, mode);

  setUpInitialisedOneNodeBus(router, loop, bus, hubNode);

  HARNESS_REQUIRE_EQ(nodeNotOnBus.init(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(bus.beginSingleNodeUpdateCycle(nodeNotOnBus), Atams::ERROR_NODE_NOT_ON_BUS);

  loop.stop();
}

/**
 * @brief A runUpdateCycleSync() call while no full Bus update cycle is in progress does not stop
 *        the reception another process relies on: the Node config process, the first and second
 *        Bus init and a single Node update cycle each still complete.
 */
void testUpdateCycleStrayRunDuringProcess(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  std::vector<Atams::Node>   hubNodes(1U);
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error {Atams::ERROR_NONE};

  Atams::Node &hubNode {hubNodes[0U]};

  const TestNodeDevices_t devices {addTestNodes(router, loop, 1U)};

  HARNESS_REQUIRE(router.setConnected(devices[0U], true));

  loop.start();

  HARNESS_REQUIRE_EQ(bus.beginSetNodeConfigProcess(s_nodeConfig), Atams::ERROR_NONE);
  callStrayRunUpdateCycleSync(bus);
  HARNESS_CHECK_EQ(finishProcess(bus, loop, BUS_PROCESS_NODE_CONFIG, error), Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);

  hubNode.setNodeID(FIRST_TEST_NODE_ID);

  HARNESS_REQUIRE_EQ(hubNode.init(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(bus.addNodeToBus(hubNode),                  Atams::ERROR_NONE);

  for (uint8_t busInitCount {0U}; busInitCount < 2U; busInitCount++)
  {
    HARNESS_REQUIRE_EQ(bus.beginBusInitProcess(), Atams::ERROR_NONE);
    callStrayRunUpdateCycleSync(bus);
    HARNESS_CHECK_EQ(finishProcess(bus, loop, BUS_PROCESS_BUS_INIT, error), Atams::PROCESS_COMPLETE);
    HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);
  }

  HARNESS_REQUIRE_EQ(bus.beginSingleNodeUpdateCycle(hubNode), Atams::ERROR_NONE);
  callStrayRunUpdateCycleSync(bus);
  HARNESS_CHECK_EQ(finishProcess(bus, loop, BUS_PROCESS_SINGLE_NODE_CYCLE, error), Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);

  loop.stop();
}

/**
 * @brief Run calls after a cycle has completed, without a new begin, return the completed cycle's
 *        result, send nothing, and leave its responses to be processed.
 */
void testUpdateCycleStrayRunAfterComplete(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode(Atams::BlockUniversal::DEFAULT_NODE_ID);
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error {Atams::ERROR_NONE};

  setUpInitialisedOneNodeBus(router, loop, bus, hubNode);

  HARNESS_REQUIRE_EQ(beginAndFinishUpdateCycle(bus, loop, hubNode, UPDATE_CYCLE_SYNC, error), Atams::PROCESS_COMPLETE);
  HARNESS_REQUIRE_EQ(error, Atams::ERROR_NONE);

  const uint32_t lastSequenceAfterCycle {getLastTrafficSequence(router)};

  checkStrayRunResult(bus.runUpdateCycleSync(error),          error);
  checkStrayRunResult(bus.runUpdateCycleSyncBlocking(error),  error);
  checkStrayRunResult(bus.runUpdateCycleAsync(error),         error);
  checkStrayRunResult(bus.runUpdateCycleAsyncBlocking(error), error);

  for (uint16_t step {0U}; step < STEPS_AFTER_STRAY_RUNS; step++) loop.step();

  HARNESS_CHECK_EQ(getLastTrafficSequence(router), lastSequenceAfterCycle);
  HARNESS_CHECK_EQ(bus.processResponseBuffers(),   Atams::ERROR_NONE);

  HARNESS_REQUIRE_EQ(beginAndFinishUpdateCycle(bus, loop, hubNode, UPDATE_CYCLE_SINGLE_NODE, error), Atams::PROCESS_COMPLETE);
  HARNESS_REQUIRE_EQ(error, Atams::ERROR_NONE);

  const uint32_t lastSequenceAfterSingleNodeCycle {getLastTrafficSequence(router)};

  checkStrayRunResult(bus.runSingleNodeUpdateCycle(error),         error);
  checkStrayRunResult(bus.runSingleNodeUpdateCycleBlocking(error), error);

  for (uint16_t step {0U}; step < STEPS_AFTER_STRAY_RUNS; step++) loop.step();

  HARNESS_CHECK_EQ(getLastTrafficSequence(router), lastSequenceAfterSingleNodeCycle);

  loop.stop();
}

/**
 * @brief An Asynchronous run call in a cycle already run as Synchronous ends the cycle with
 *        ERROR_UPDATE_CYCLE_TYPE.
 */
void testUpdateCycleAsyncRunInSyncCycle(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode(Atams::BlockUniversal::DEFAULT_NODE_ID);
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error {Atams::ERROR_NONE};

  setUpInitialisedOneNodeBus(router, loop, bus, hubNode);

  HARNESS_REQUIRE_EQ(bus.beginUpdateCycle(),        Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(bus.runUpdateCycleSync(error), Atams::PROCESS_IN_PROGRESS);

  HARNESS_CHECK_EQ(bus.runUpdateCycleAsync(error), Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error,                          Atams::ERROR_UPDATE_CYCLE_TYPE);

  loop.stop();
}

/**
 * @brief A Synchronous run call in a cycle already run as Asynchronous ends the cycle with
 *        ERROR_UPDATE_CYCLE_TYPE.
 */
void testUpdateCycleSyncRunInAsyncCycle(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode(Atams::BlockUniversal::DEFAULT_NODE_ID);
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error {Atams::ERROR_NONE};

  setUpInitialisedOneNodeBus(router, loop, bus, hubNode);

  HARNESS_REQUIRE_EQ(bus.beginUpdateCycle(),         Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(bus.runUpdateCycleAsync(error), Atams::PROCESS_IN_PROGRESS);

  HARNESS_CHECK_EQ(bus.runUpdateCycleSync(error), Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error,                         Atams::ERROR_UPDATE_CYCLE_TYPE);

  loop.stop();
}

} /* End Namespace - AtamsTests */

/**
  * @}End of File
  */
