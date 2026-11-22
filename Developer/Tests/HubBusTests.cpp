/**
  ******************************************************************************
  * @file    HubBusTests.cpp
  *
  * @author  D. Baines
  *
  * @brief   Tests of the Hub Atams::Bus class that need no bus traffic.
  *
  * @details Router::update() is never called and no process is stepped, so nothing is
  *          delivered and a process that has begun stays in progress.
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
#include "Harness/HarnessTypedefs.hpp"
#include "Harness/Router.hpp"
#include "Hub/Bus.hpp"
#include "Hub/Node.hpp"
#include "Maps/Hub/MapTest/MapTest.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

static constexpr Atams::NodeConfig_t s_nodeConfig
{
  /* .currentNodeID  = */ 0U,
  /* .newNodeID      = */ 1U,
  /* .bitrateOption  = */ Atams::BITRATE_OPTION_0,
  /* .watchdogPeriod = */ 0U
};

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

/**
 * @brief Add a device to the router for a Bus to use.
 */
static Atams::HubPlatform::BusPeripheral::UserData_t addHubDevice(AtamsTestHarness::Router &router)
{
  const AtamsTestHarness::DeviceID_t device {router.addDevice("Hub")};

  HARNESS_REQUIRE(device != AtamsTestHarness::ROUTER_DEVICE_ID_NONE);

  return {router, device};
}

static void checkBusInitState(Atams::Bus &bus, const Atams::ProcessState_t expectedState, const Atams::Error_t expectedError)
{
  Atams::Error_t error {Atams::ERROR_NONE};

  HARNESS_CHECK_EQ(bus.getBusInitState(error), expectedState);
  HARNESS_CHECK_EQ(error,                      expectedError);
}

/**
 * @brief Check no update cycle can begin or run on a Bus that has not completed Bus init.
 */
static void checkUpdateCyclesRefused(Atams::Bus &bus, Atams::Node &node)
{
  Atams::Error_t error {Atams::ERROR_NONE};

  HARNESS_CHECK_EQ(bus.beginUpdateCycle(),               Atams::ERROR_INIT_ORDER);
  HARNESS_CHECK_EQ(bus.beginSingleNodeUpdateCycle(node), Atams::ERROR_INIT_ORDER);

  error = Atams::ERROR_NONE;
  HARNESS_CHECK_EQ(bus.runUpdateCycleSync(error), Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error,                         Atams::ERROR_INIT_ORDER);

  error = Atams::ERROR_NONE;
  HARNESS_CHECK_EQ(bus.runUpdateCycleSyncBlocking(error), Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error,                                 Atams::ERROR_INIT_ORDER);

  error = Atams::ERROR_NONE;
  HARNESS_CHECK_EQ(bus.runUpdateCycleAsync(error), Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error,                          Atams::ERROR_INIT_ORDER);

  error = Atams::ERROR_NONE;
  HARNESS_CHECK_EQ(bus.runUpdateCycleAsyncBlocking(error), Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error,                                  Atams::ERROR_INIT_ORDER);

  error = Atams::ERROR_NONE;
  HARNESS_CHECK_EQ(bus.runSingleNodeUpdateCycle(error, node), Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error,                                     Atams::ERROR_INIT_ORDER);

  error = Atams::ERROR_NONE;
  HARNESS_CHECK_EQ(bus.runSingleNodeUpdateCycleBlocking(error, node), Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error,                                             Atams::ERROR_INIT_ORDER);
}

/**
 * @brief Check everything that must wait for the process in progress is refused.
 */
static void checkRefusedWhileInProgress(Atams::Bus &bus, Atams::Node &node)
{
  HARNESS_CHECK_EQ(bus.addNodeToBus(node),                      Atams::ERROR_UPDATE_CYCLE_IN_PROGRESS);
  HARNESS_CHECK_EQ(bus.removeNodeFromBus(node),                 Atams::ERROR_UPDATE_CYCLE_IN_PROGRESS);
  HARNESS_CHECK_EQ(bus.beginBusInitProcess(),                   Atams::ERROR_UPDATE_CYCLE_IN_PROGRESS);
  HARNESS_CHECK_EQ(bus.beginSetNodeConfigProcess(s_nodeConfig), Atams::ERROR_UPDATE_CYCLE_IN_PROGRESS);
}

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief Nodes can be added once each until the Bus is full, and removed if they are on the Bus.
 */
void testHubBusNodeList(const AtamsTestHarness::TestOptions_t &options)
{
  static_cast<void>(options);

  AtamsTestHarness::Router router;
  Atams::Bus               bus(addHubDevice(router));
  Atams::Node              extraNode;

  /* On the heap, as each Node is about 75 KB */
  std::vector<Atams::Node> nodes(Atams::HubPlatform::NUMBER_OF_NODES_PER_BUS);

  HARNESS_CHECK_EQ(bus.removeNodeFromBus(extraNode), Atams::ERROR_NODE_NOT_ON_BUS);

  HARNESS_CHECK_EQ(bus.addNodeToBus(nodes[0U]), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(bus.addNodeToBus(nodes[0U]), Atams::ERROR_NODE_ALREADY_ON_BUS);

  for (uint16_t nodeIndex {1U}; nodeIndex < Atams::HubPlatform::NUMBER_OF_NODES_PER_BUS; nodeIndex++)
  {
    HARNESS_CHECK_EQ(bus.addNodeToBus(nodes[nodeIndex]), Atams::ERROR_NONE);
  }

  HARNESS_CHECK_EQ(bus.addNodeToBus(extraNode), Atams::ERROR_BUS_FULL);

  /* Removing a Node makes room for another, and keeps the Nodes after it on the Bus */
  HARNESS_CHECK_EQ(bus.removeNodeFromBus(nodes[1U]), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(bus.removeNodeFromBus(nodes[1U]), Atams::ERROR_NODE_NOT_ON_BUS);

  HARNESS_CHECK_EQ(bus.addNodeToBus(nodes[2U]), Atams::ERROR_NODE_ALREADY_ON_BUS);
  HARNESS_CHECK_EQ(bus.addNodeToBus(extraNode), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(bus.addNodeToBus(nodes[1U]), Atams::ERROR_BUS_FULL);

  /* A removed Node can be added back */
  HARNESS_CHECK_EQ(bus.removeNodeFromBus(extraNode), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(bus.addNodeToBus(nodes[1U]),      Atams::ERROR_NONE);

  for (Atams::Node &node : nodes)
  {
    HARNESS_CHECK_EQ(bus.removeNodeFromBus(node), Atams::ERROR_NONE);
  }
}

/**
 * @brief Bus init cannot begin without Nodes, or until every Node has a Memory Map.
 */
void testHubBusInitRefused(const AtamsTestHarness::TestOptions_t &options)
{
  static_cast<void>(options);

  AtamsTestHarness::Router router;
  Atams::Bus               bus(addHubDevice(router));
  Atams::Node              node1(1U);
  Atams::Node              node2(2U);

  HARNESS_CHECK_EQ(bus.beginBusInitProcess(), Atams::ERROR_BUS_EMPTY);
  checkBusInitState(bus, Atams::PROCESS_ERROR, Atams::ERROR_INIT_ORDER);

  HARNESS_REQUIRE_EQ(node1.init(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(bus.addNodeToBus(node1), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(bus.addNodeToBus(node2), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(bus.beginBusInitProcess(), Atams::ERROR_MEMORY_MAP);
  checkBusInitState(bus, Atams::PROCESS_ERROR, Atams::ERROR_INIT_ORDER);

  HARNESS_REQUIRE_EQ(node2.init(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(bus.beginBusInitProcess(), Atams::ERROR_NONE);
  checkBusInitState(bus, Atams::PROCESS_IN_PROGRESS, Atams::ERROR_NONE);
}

/**
 * @brief Before Bus init, nothing that relies on an earlier step can run.
 */
void testHubBusBeforeInit(const AtamsTestHarness::TestOptions_t &options)
{
  static_cast<void>(options);

  AtamsTestHarness::Router router;
  Atams::Bus               bus(addHubDevice(router));
  Atams::Node              node(1U);
  Atams::Error_t           error {Atams::ERROR_NONE};

  /* Empty Bus */
  checkUpdateCyclesRefused(bus, node);
  HARNESS_CHECK_EQ(bus.processResponseBuffers(), Atams::ERROR_NONE);

  HARNESS_REQUIRE_EQ(node.init(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(bus.addNodeToBus(node), Atams::ERROR_NONE);

  /* Bus with a Node */
  checkUpdateCyclesRefused(bus, node);
  checkBusInitState(bus, Atams::PROCESS_ERROR, Atams::ERROR_INIT_ORDER);

  HARNESS_CHECK_EQ(bus.updateBusInitProcess(error), Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error,                           Atams::ERROR_INIT_ORDER);

  error = Atams::ERROR_NONE;
  HARNESS_CHECK_EQ(bus.updateSetNodeConfigProcess(error), Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error,                                 Atams::ERROR_INIT_ORDER);

  /* No cycle has run, so the Node has no response to process */
  HARNESS_CHECK_EQ(bus.processResponseBuffers(), Atams::ERROR_NO_RESPONSE);
  HARNESS_CHECK_EQ(node.getBusError(),           Atams::ERROR_NO_RESPONSE);
}

/**
 * @brief While Bus init is in progress, the Node list cannot change and no other process can begin.
 */
void testHubBusInitInProgress(const AtamsTestHarness::TestOptions_t &options)
{
  static_cast<void>(options);

  AtamsTestHarness::Router router;
  Atams::Bus               bus(addHubDevice(router));
  Atams::Node              node(1U);

  HARNESS_REQUIRE_EQ(node.init(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(bus.addNodeToBus(node), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(bus.beginBusInitProcess(), Atams::ERROR_NONE);

  checkRefusedWhileInProgress(bus, node);
  checkUpdateCyclesRefused(bus, node);

  checkBusInitState(bus, Atams::PROCESS_IN_PROGRESS, Atams::ERROR_NONE);
}

/**
 * @brief The Node config process can begin on an empty Bus. While it is in progress, the Node list
 *        cannot change and no other process can begin.
 */
void testHubBusConfigInProgress(const AtamsTestHarness::TestOptions_t &options)
{
  static_cast<void>(options);

  AtamsTestHarness::Router router;
  Atams::Bus               bus(addHubDevice(router));
  Atams::Node              node(1U);

  HARNESS_REQUIRE_EQ(bus.beginSetNodeConfigProcess(s_nodeConfig), Atams::ERROR_NONE);

  checkRefusedWhileInProgress(bus, node);
  checkUpdateCyclesRefused(bus, node);

  checkBusInitState(bus, Atams::PROCESS_ERROR, Atams::ERROR_INIT_ORDER);
}

} /* End Namespace - AtamsTests */

/**
  * @}End of File
  */
