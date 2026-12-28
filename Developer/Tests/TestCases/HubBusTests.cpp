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
#include "Harness/Router.hpp"
#include "Harness/StepLoop.hpp"
#include "Atams/Hub/Bus.hpp"
#include "Atams/Hub/Node.hpp"
#include "Atams/Hub/NodeActions.hpp"
#include "Maps/Hub/MapTest/MapTest.hpp"
#include "TestHelpers.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

static constexpr Atams::NodeConfig_t s_nodeConfig
{
  /* .currentNodeID  = */ Atams::NODE_ID_UNCONFIGURED,
  /* .newNodeID      = */ 1U,
  /* .bitrateOption  = */ Atams::BITRATE_OPTION_0,
  /* .watchdogPeriod = */ 0U
};

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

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
  HARNESS_CHECK_EQ(bus.runSingleNodeUpdateCycle(error), Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error,                               Atams::ERROR_INIT_ORDER);

  error = Atams::ERROR_NONE;
  HARNESS_CHECK_EQ(bus.runSingleNodeUpdateCycleBlocking(error), Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error,                                       Atams::ERROR_INIT_ORDER);
}

/**
 * @brief Check everything that must wait for the process in progress is refused.
 */
static void checkRefusedWhileInProgress(Atams::Bus &bus, Atams::Node &node)
{
  HARNESS_CHECK_EQ(bus.addNodeToBus(node),                      Atams::ERROR_PROCESS_IN_PROGRESS);
  HARNESS_CHECK_EQ(bus.removeNodeFromBus(node),                 Atams::ERROR_PROCESS_IN_PROGRESS);
  HARNESS_CHECK_EQ(bus.beginBusInitProcess(),                   Atams::ERROR_PROCESS_IN_PROGRESS);
  HARNESS_CHECK_EQ(bus.beginSetNodeConfigProcess(s_nodeConfig), Atams::ERROR_PROCESS_IN_PROGRESS);
}

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief Nodes can be added once each until the Bus is full, and removed if they are on the Bus.
 */
void testHubBusNodeList(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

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
void testHubBusInitRefused(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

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
void testHubBusBeforeInit(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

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
void testHubBusInitInProgress(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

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
void testHubBusConfigInProgress(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;
  Atams::Bus               bus(addHubDevice(router));
  Atams::Node              node(1U);

  HARNESS_REQUIRE_EQ(bus.beginSetNodeConfigProcess(s_nodeConfig), Atams::ERROR_NONE);

  checkRefusedWhileInProgress(bus, node);
  checkUpdateCyclesRefused(bus, node);

  checkBusInitState(bus, Atams::PROCESS_ERROR, Atams::ERROR_INIT_ORDER);
}

/**
 * @brief The Node config process refuses the Hub's ID as the current or new Node ID, and can
 *        still begin afterwards. NODE_ID_UNCONFIGURED is accepted as both.
 */
void testHubBusConfigHubID(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;
  Atams::Bus               bus(addHubDevice(router));

  Atams::NodeConfig_t config {s_nodeConfig};

  config.currentNodeID = Atams::NODE_ID_HUB;
  HARNESS_CHECK_EQ(bus.beginSetNodeConfigProcess(config), Atams::ERROR_NODE_ID_INVALID);

  config               = s_nodeConfig;
  config.newNodeID     = Atams::NODE_ID_HUB;
  HARNESS_CHECK_EQ(bus.beginSetNodeConfigProcess(config), Atams::ERROR_NODE_ID_INVALID);

  config.newNodeID     = Atams::NODE_ID_UNCONFIGURED;
  HARNESS_CHECK_EQ(bus.beginSetNodeConfigProcess(config), Atams::ERROR_NONE);
}

/**
 * @brief NodeActions refuses to set the Hub's ID, and the update function then reports the
 *        same error rather than the previous process's result. A valid ID can still be set
 *        afterwards, and a second begin is refused while that process is in progress.
 */
void testHubNodeActionsHubID(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  Atams::NodeActions  nodeActions;
  Atams::Node         node(1U);
  Atams::NodeConfig_t config {s_nodeConfig};
  Atams::Error_t      error  {Atams::ERROR_NONE};

  HARNESS_REQUIRE_EQ(node.init(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(nodeActions.beginSetNodeID(node, Atams::NODE_ID_HUB), Atams::ERROR_NODE_ID_INVALID);
  HARNESS_CHECK_EQ(nodeActions.updateSetNodeID(error),                   Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error,                                                Atams::ERROR_NODE_ID_INVALID);

  HARNESS_CHECK_EQ(nodeActions.beginSetNodeID(node, Atams::NODE_ID_UNCONFIGURED), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(nodeActions.updateSetNodeID(error),                            Atams::PROCESS_IN_PROGRESS);
  HARNESS_CHECK_EQ(nodeActions.beginSetNodeID(node, Atams::NODE_ID_HUB),          Atams::ERROR_PROCESS_IN_PROGRESS);
  HARNESS_CHECK_EQ(nodeActions.updateSetNodeID(error),                            Atams::PROCESS_IN_PROGRESS);

  nodeActions.abort(Atams::ERROR_PLATFORM);

  config.newNodeID = Atams::NODE_ID_HUB;
  HARNESS_CHECK_EQ(nodeActions.beginSetNodeConfig(node, config), Atams::ERROR_NODE_ID_INVALID);
  HARNESS_CHECK_EQ(nodeActions.updateSetNodeConfig(error),       Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error,                                        Atams::ERROR_NODE_ID_INVALID);

  config.newNodeID = Atams::NODE_ID_UNCONFIGURED;
  HARNESS_CHECK_EQ(nodeActions.beginSetNodeConfig(node, config), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(nodeActions.updateSetNodeConfig(error),       Atams::PROCESS_IN_PROGRESS);
  HARNESS_CHECK_EQ(nodeActions.beginSetNodeConfig(node, config), Atams::ERROR_PROCESS_IN_PROGRESS);
}

/**
 * @brief The Node config process and NodeActions refuse a bitrate option above the highest,
 *        and the NodeActions update functions then report the same error. The highest option
 *        can still be set afterwards.
 */
void testHubInvalidBitrate(const AtamsTestHarness::Mode_t mode)
{
  static constexpr Atams::BitrateOption_t invalidOption {static_cast<Atams::BitrateOption_t>(Atams::BITRATE_OPTION_9 + 1U)};

  static_cast<void>(mode);

  AtamsTestHarness::Router router;
  Atams::Bus               bus(addHubDevice(router));
  Atams::NodeActions       nodeActions;
  Atams::Node              node(1U);
  Atams::NodeConfig_t      config {s_nodeConfig};
  Atams::Error_t           error  {Atams::ERROR_NONE};

  HARNESS_REQUIRE_EQ(node.init(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);

  config.bitrateOption = invalidOption;
  HARNESS_CHECK_EQ(bus.beginSetNodeConfigProcess(config), Atams::ERROR_BITRATE_OPTION_INVALID);

  HARNESS_CHECK_EQ(nodeActions.beginSetNodeConfig(node, config), Atams::ERROR_BITRATE_OPTION_INVALID);
  HARNESS_CHECK_EQ(nodeActions.updateSetNodeConfig(error),       Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error,                                        Atams::ERROR_BITRATE_OPTION_INVALID);

  HARNESS_CHECK_EQ(nodeActions.beginSetBitrate(node, invalidOption), Atams::ERROR_BITRATE_OPTION_INVALID);
  HARNESS_CHECK_EQ(nodeActions.updateSetBitrate(error),              Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error,                                            Atams::ERROR_BITRATE_OPTION_INVALID);

  HARNESS_CHECK_EQ(nodeActions.beginSetBitrate(node, Atams::BITRATE_OPTION_9), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(nodeActions.beginSetBitrate(node, Atams::BITRATE_OPTION_9), Atams::ERROR_PROCESS_IN_PROGRESS);

  nodeActions.abort(Atams::ERROR_PLATFORM);

  config.bitrateOption = Atams::BITRATE_OPTION_9;
  HARNESS_CHECK_EQ(nodeActions.beginSetNodeConfig(node, config), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(bus.beginSetNodeConfigProcess(config),        Atams::ERROR_NONE);
}

} /* End Namespace - AtamsTests */

/**
  * @}End of File
  */
