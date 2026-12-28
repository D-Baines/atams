/**
  ******************************************************************************
  * @file    TestHelpers.cpp
  *
  * @author  D. Baines
  *
  * @brief   Helpers shared by test files to set up the Hub and Node libraries and
  *          run Hub processes.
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

#include "TestHelpers.hpp"

#include <stdint.h>
#include <cstring>

#include "Harness/Assertions.hpp"
#include "Harness/HarnessUtilities.hpp"
#include "Atams/Node/CommsCore/CommsCore.hpp"
#include "CommsPlatform.hpp"
#include "Maps/Hub/MapTest/MapTest.hpp"
#include "NodeTestMap.hpp"
#include "Atams/Shared/Maps/BlockUniversal.hpp"
#include "TestNodeList.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

/* Only stops a hung test. Well above any library timeout, including a Bus init
 * NVM store (HubPlatform::NVM_STORAGE_TIMEOUT). */
static constexpr uint32_t HANG_TIMEOUT_MS {10000U};

/* Flipped in the first byte of a var's value, so the value differs from the Node's real one */
static constexpr uint8_t VALUE_CHANGE_MASK {0x01U};

static_assert(AtamsTestHarness::StepLoop::MAX_NODES >= Atams::HubPlatform::NUMBER_OF_NODES_PER_BUS,
              "StepLoop::MAX_NODES must hold a full Bus of Nodes");

/* The router keeps the name pointer, so the names must outlive every router */
static constexpr const char *TEST_NODE_DEVICE_NAMES[NUMBER_OF_TEST_NODES] {"Node0", "Node1", "Node2", "Node3"};

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief  Add a device to the router for a Bus to use.
 *
 * @return The user data to construct the Bus with.
 */
Atams::HubPlatform::BusPeripheral::UserData_t addHubDevice(AtamsTestHarness::Router &router)
{
  const AtamsTestHarness::DeviceID_t device {router.addDevice("Hub")};

  HARNESS_REQUIRE(device != AtamsTestHarness::ROUTER_DEVICE_ID_NONE);

  return {router, device};
}

/**
 * @brief  Add a Node device to the router and attach the Node Platform to it.
 *
 * @return The Node's router device.
 */
AtamsTestHarness::DeviceID_t attachNode(AtamsTestHarness::Router &router)
{
  const AtamsTestHarness::DeviceID_t device {router.addDevice("Node")};

  HARNESS_REQUIRE(device != AtamsTestHarness::ROUTER_DEVICE_ID_NONE);

  Atams::NodePlatform::attachToRouter(router, device);

  return (device);
}

/**
 * @brief  Attach the Node Platform to the router and initialise the Node library with the
 *         test map. The NVM result is not checked, as NVM is erased before each test.
 *
 * @return The Node's router device.
 */
AtamsTestHarness::DeviceID_t attachAndInitNode(AtamsTestHarness::Router &router)
{
  Atams::Error_t nvmError {Atams::ERROR_NONE};

  const AtamsTestHarness::DeviceID_t device {attachNode(router)};

  HARNESS_REQUIRE_EQ(Atams::initSingleCore(getNodeTestMap(), nvmError), Atams::ERROR_NONE);

  return (device);
}

/**
 * @brief  Add one Node to the Bus, with its Hub Node using hubMemoryMap and the Node library
 *         initialised with the test map, then add the Node library to the loop.
 *
 * @return The Node's router device.
 */
AtamsTestHarness::DeviceID_t setUpOneNodeBus(AtamsTestHarness::Router         &router,
                                             AtamsTestHarness::StepLoop       &loop,
                                             Atams::Bus                       &bus,
                                             Atams::Node                      &hubNode,
                                             const Atams::Node::MemoryMap_t   &hubMemoryMap)
{
  const AtamsTestHarness::DeviceID_t device {attachAndInitNode(router)};

  HARNESS_REQUIRE_EQ(hubNode.init(hubMemoryMap),  Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(bus.addNodeToBus(hubNode),   Atams::ERROR_NONE);

  loop.addNode(Atams::updateCommsPolling, Atams::updateCommsBlocking);

  return (device);
}

/**
 * @brief Power cycle the plain Node library copy: reset its hardware with
 *        NodePlatform::resetNode(), which stops any transmission part way, then
 *        re-initialise the library, which restores the kept NVM. Polling mode only, as a
 *        Node thread could be inside the library. Takes the reset request, so the Node's
 *        next update does not re-initialise the library again.
 *
 * @return The init's NVM error, which depends on whether anything was stored before.
 */
Atams::Error_t powerCycleNode(void)
{
  Atams::Error_t nvmError {Atams::ERROR_NONE};

  Atams::NodePlatform::resetNode();

  static_cast<void>(Atams::NodePlatform::takeResetRequest());

  HARNESS_REQUIRE_EQ(Atams::initSingleCore(getNodeTestMap(), nvmError), Atams::ERROR_NONE);

  return (nvmError);
}

/**
 * @brief  Add the first nodeCount Node library copies to the router and the loop. Each copy
 *         is attached to its own device and initialised, and its device is left disconnected
 *         for configureTestNodes(). Call before StepLoop::start().
 *
 * @return Each Node's router device, by Node index.
 */
TestNodeDevices_t addTestNodes(AtamsTestHarness::Router   &router,
                               AtamsTestHarness::StepLoop &loop,
                               const uint16_t              nodeCount)
{
  HARNESS_REQUIRE((nodeCount > 0U) && (nodeCount <= NUMBER_OF_TEST_NODES));

  TestNodeDevices_t devices;

  for (uint16_t nodeIndex {0U}; nodeIndex < nodeCount; nodeIndex++)
  {
    const TestNodeInterface_t          &testNode {*getTestNodes()[nodeIndex]};
    const AtamsTestHarness::DeviceID_t  device   {router.addDevice(TEST_NODE_DEVICE_NAMES[nodeIndex])};

    HARNESS_REQUIRE(device != AtamsTestHarness::ROUTER_DEVICE_ID_NONE);

    testNode.attach(router, device);

    HARNESS_REQUIRE_EQ(static_cast<Atams::Error_t>(testNode.init()), Atams::ERROR_NONE);
    HARNESS_REQUIRE(router.setConnected(device, false));

    loop.addNode(testNode.pollingUpdate, testNode.blockingUpdate);

    devices.push_back(device);
  }

  return (devices);
}

/**
 * @brief  Add the plain Node library copy to the router and the loop, connected and at the
 *         default Node ID. Call before StepLoop::start().
 *
 * @return The Node's router device.
 */
AtamsTestHarness::DeviceID_t addConnectedTestNode(AtamsTestHarness::Router &router, AtamsTestHarness::StepLoop &loop)
{
  const TestNodeDevices_t devices {addTestNodes(router, loop, 1U)};

  HARNESS_REQUIRE(router.setConnected(devices[0U], true));

  return (devices[0U]);
}

/**
 * @brief Give each Node added by addTestNodes() its own Node ID with the Hub's config
 *        process, then add it to the Bus.
 *
 * @details Node i is connected on its own while still at the default ID, changed to ID
 *          FIRST_TEST_NODE_ID + i and stays connected; configured Nodes ignore the next
 *          Node's config traffic, as when adding Nodes one at a time on real hardware.
 *          hubNodes[i] is then given the same ID, initialised with hubMemoryMap and added to the Bus.
 *          The loop must be started. Bus init is left to the test.
 */
void configureTestNodes(AtamsTestHarness::Router       &router,
                        AtamsTestHarness::StepLoop     &loop,
                        Atams::Bus                     &bus,
                        const TestNodeDevices_t        &devices,
                        std::vector<Atams::Node>       &hubNodes,
                        const Atams::Node::MemoryMap_t &hubMemoryMap)
{
  HARNESS_REQUIRE_EQ(hubNodes.size(), devices.size());

  for (uint16_t nodeIndex {0U}; nodeIndex < devices.size(); nodeIndex++)
  {
    const uint8_t  nodeID {static_cast<uint8_t>(FIRST_TEST_NODE_ID + nodeIndex)};
    Atams::Error_t error  {Atams::ERROR_NONE};

    const Atams::NodeConfig_t config
    {
      Atams::BlockUniversal::DEFAULT_NODE_ID,
      nodeID,
      static_cast<Atams::BitrateOption_t>(Atams::BlockUniversal::DEFAULT_BITRATE),
      Atams::BlockUniversal::DEFAULT_WATCHDOG_PERIOD
    };

    HARNESS_REQUIRE(router.setConnected(devices[nodeIndex], true));

    HARNESS_REQUIRE_EQ(runNodeConfig(bus, loop, config, error), Atams::PROCESS_COMPLETE);
    HARNESS_REQUIRE_EQ(error, Atams::ERROR_NONE);

    Atams::Node &hubNode {hubNodes[nodeIndex]};

    hubNode.setNodeID(nodeID);

    HARNESS_REQUIRE_EQ(hubNode.init(hubMemoryMap), Atams::ERROR_NONE);
    HARNESS_REQUIRE_EQ(bus.addNodeToBus(hubNode),  Atams::ERROR_NONE);
  }
}

/**
 * @brief  Give the router the test Memory Map and the packet limits of the test Nodes at
 *         the IDs configureTestNodes() gives them, for content faults and read value
 *         overrides.
 */
void setRouterContentFaultInfo(AtamsTestHarness::Router &router)
{
  const auto                        &sharedMap {Atams::MapTest::hubMemoryMap.sharedMap};
  AtamsTestHarness::ContentFaultInfo  info;

  for (uint16_t varIndex {0U}; varIndex < sharedMap.varInfoListLength; varIndex++)
  {
    const Atams::HubVarInfo_t &varInfo {sharedMap.varInfoList[varIndex]};

    info.vars.push_back({Atams::TYPE_LENGTHS[varInfo.type], static_cast<uint8_t>(varInfo.externalAccess)});
  }

  info.hubPacketLimit = Atams::HubPlatform::MAX_BUS_PACKET_SIZE_PRE_FRAMING;

  for (uint16_t nodeIndex {0U}; nodeIndex < NUMBER_OF_TEST_NODES; nodeIndex++)
  {
    info.nodePacketLimits.push_back({static_cast<uint8_t>(FIRST_TEST_NODE_ID + nodeIndex),
                                     getTestNodes()[nodeIndex]->maxBusPacketSizePreFraming});
  }

  HARNESS_REQUIRE(router.setContentFaultInfo(info));
}

/**
 * @brief  Flip the lowest bit of the value's first byte, so the value always changes
 *         whatever the var's length.
 *
 * @param  varBits A value in the layout Router::setReadValueOverride() takes.
 *
 * @return The flipped value, in the same layout.
 */
uint32_t flipFirstValueBit(const uint32_t varBits)
{
  uint8_t  valueBytes[sizeof(varBits)] {};
  uint32_t changedVarBits {0U};

  std::memcpy(valueBytes, &varBits, sizeof(varBits));
  valueBytes[0U] ^= VALUE_CHANGE_MASK;
  std::memcpy(&changedVarBits, valueBytes, sizeof(changedVarBits));

  return (changedVarBits);
}

/**
 * @brief  Begin the Bus init process and run it until it is no longer in progress.
 *
 * @param[out] error The process error, as Bus::updateBusInitProcess() reports it.
 *
 * @return The final process state.
 */
Atams::ProcessState_t runBusInit(Atams::Bus &bus, AtamsTestHarness::StepLoop &loop, Atams::Error_t &error)
{
  const AtamsTestHarness::Deadline deadline(HANG_TIMEOUT_MS);

  HARNESS_REQUIRE_EQ(bus.beginBusInitProcess(), Atams::ERROR_NONE);

  for (;;)
  {
    const Atams::ProcessState_t state {bus.updateBusInitProcess(error)};

    if (state != Atams::PROCESS_IN_PROGRESS) return (state); /* Early Return */

    if (deadline.expired()) HARNESS_FAIL("runBusInit() timed out");

    loop.step();
  }
}

/**
 * @brief  Begin the Node config process and run it until it is no longer in progress.
 *
 * @param[out] error The process error, as Bus::updateSetNodeConfigProcess() reports it.
 *
 * @return The final process state.
 */
Atams::ProcessState_t runNodeConfig(Atams::Bus                 &bus,
                                    AtamsTestHarness::StepLoop &loop,
                                    const Atams::NodeConfig_t  &config,
                                    Atams::Error_t             &error)
{
  const AtamsTestHarness::Deadline deadline(HANG_TIMEOUT_MS);

  HARNESS_REQUIRE_EQ(bus.beginSetNodeConfigProcess(config), Atams::ERROR_NONE);

  for (;;)
  {
    const Atams::ProcessState_t state {bus.updateSetNodeConfigProcess(error)};

    if (state != Atams::PROCESS_IN_PROGRESS) return (state); /* Early Return */

    if (deadline.expired()) HARNESS_FAIL("runNodeConfig() timed out");

    loop.step();
  }
}

/**
 * @brief  Begin an update cycle with the chosen cycle function and run it until it is no
 *         longer in progress. Response buffers are not processed: call
 *         Bus::processResponseBuffers() after the cycle.
 *
 * @param hubNode       The Node a single-Node cycle runs on. Unused by the other functions.
 * @param cycleFunction Which update cycle to run. Blocking functions need threaded mode.
 * @param[out] error    The cycle error, as the run function reports it.
 *
 * @return The final process state.
 */
Atams::ProcessState_t beginAndFinishUpdateCycle(Atams::Bus                  &bus,
                                                AtamsTestHarness::StepLoop  &loop,
                                                Atams::Node                 &hubNode,
                                                const UpdateCycleFunction_t  cycleFunction,
                                                Atams::Error_t              &error)
{
  const AtamsTestHarness::Deadline deadline(HANG_TIMEOUT_MS);

  const bool blocking {(cycleFunction == UPDATE_CYCLE_SYNC_BLOCKING)  ||
                       (cycleFunction == UPDATE_CYCLE_ASYNC_BLOCKING) ||
                       (cycleFunction == UPDATE_CYCLE_SINGLE_NODE_BLOCKING)};

  if (blocking && (loop.isThreaded() == false))
  {
    HARNESS_FAIL("beginAndFinishUpdateCycle() given a blocking cycle function in polling mode");
  }

  if ((cycleFunction == UPDATE_CYCLE_SINGLE_NODE) || (cycleFunction == UPDATE_CYCLE_SINGLE_NODE_BLOCKING))
  {
    HARNESS_REQUIRE_EQ(bus.beginSingleNodeUpdateCycle(hubNode), Atams::ERROR_NONE);
  }
  else
  {
    HARNESS_REQUIRE_EQ(bus.beginUpdateCycle(), Atams::ERROR_NONE);
  }

  for (;;)
  {
    Atams::ProcessState_t state {Atams::PROCESS_IN_PROGRESS};

    switch (cycleFunction)
    {
      case UPDATE_CYCLE_SYNC:                 state = bus.runUpdateCycleSync(error);               break;
      case UPDATE_CYCLE_SYNC_BLOCKING:        state = bus.runUpdateCycleSyncBlocking(error);       break;
      case UPDATE_CYCLE_ASYNC:                state = bus.runUpdateCycleAsync(error);              break;
      case UPDATE_CYCLE_ASYNC_BLOCKING:       state = bus.runUpdateCycleAsyncBlocking(error);      break;
      case UPDATE_CYCLE_SINGLE_NODE:          state = bus.runSingleNodeUpdateCycle(error);         break;
      case UPDATE_CYCLE_SINGLE_NODE_BLOCKING: state = bus.runSingleNodeUpdateCycleBlocking(error); break;

      default:
        HARNESS_FAIL("beginAndFinishUpdateCycle() given an invalid cycle function");
    }

    if (state != Atams::PROCESS_IN_PROGRESS) return (state); /* Early Return */

    if (deadline.expired()) HARNESS_FAIL("beginAndFinishUpdateCycle() timed out");

    loop.step();
  }
}

/**
 * @brief  Run a NodeActions process, already begun, as the GUI does: one update per
 *         completed update cycle, until it is no longer in progress. Cycle errors are left
 *         to the process, which expects missed responses (e.g. during a store). The process
 *         clears the Hub Node's Universal var requests when it ends.
 *
 * @param[out] error The process error, as the update function reports it.
 *
 * @return The final process state.
 */
Atams::ProcessState_t runNodeActionsProcess(Atams::Bus                 &bus,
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

    if (state != Atams::PROCESS_IN_PROGRESS) return (state); /* Early Return */

    if (deadline.expired()) HARNESS_FAIL("runNodeActionsProcess() timed out");

    Atams::Error_t cycleError {Atams::ERROR_NONE};

    HARNESS_REQUIRE_EQ(beginAndFinishUpdateCycle(bus, loop, hubNode, UPDATE_CYCLE_ASYNC, cycleError), Atams::PROCESS_COMPLETE);

    static_cast<void>(bus.processResponseBuffers());
  }
}

/**
 * @brief Name of an update cycle function, for failure messages.
 */
const char * getUpdateCycleFunctionName(const UpdateCycleFunction_t cycleFunction)
{
  switch (cycleFunction)
  {
    case UPDATE_CYCLE_SYNC:                 return ("Sync");
    case UPDATE_CYCLE_SYNC_BLOCKING:        return ("SyncBlocking");
    case UPDATE_CYCLE_ASYNC:                return ("Async");
    case UPDATE_CYCLE_ASYNC_BLOCKING:       return ("AsyncBlocking");
    case UPDATE_CYCLE_SINGLE_NODE:          return ("SingleNode");
    case UPDATE_CYCLE_SINGLE_NODE_BLOCKING: return ("SingleNodeBlocking");
    default:                                return ("Invalid");
  }
}

} /* End Namespace - AtamsTests */


/**
  * @}End of File
  */
