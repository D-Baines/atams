/**
  ******************************************************************************
  * @file    BusInitTests.cpp
  *
  * @author  D. Baines
  *
  * @brief   Tests of the Hub Bus init process over the router.
  *
  * @details Bus init checks that each Node device runs the same Memory Map as its Hub
  *          Node, and collects the Node's packet size limit.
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
#include <algorithm>
#include <cstring>
#include <vector>

#include "Harness/Assertions.hpp"
#include "Harness/Router.hpp"
#include "Harness/StepLoop.hpp"
#include "Hub/Bus.hpp"
#include "Hub/Node.hpp"
#include "Maps/Hub/MapTest/MapTest.hpp"
#include "Node/CommsCore/CommsCore.hpp"
#include "Node/Developer/FramingConstants.hpp"
#include "TestHelpers.hpp"
#include "TestNodeInterface.hpp"
#include "TestNodeList.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

/* The Node library's default ID, so a one-Node Bus needs no config process first */
static constexpr uint8_t TEST_NODE_ID {Atams::BlockUniversal::DEFAULT_NODE_ID};

static constexpr uint16_t NODE_PACKET_LIMIT {Atams::NodePlatform::MAX_BUS_PACKET_SIZE_PRE_FRAMING};

/* The collected limit can only be seen if it differs from the Hub's limit and the limit used before Bus init */
static_assert(NODE_PACKET_LIMIT < Atams::HubPlatform::MAX_BUS_PACKET_SIZE_PRE_FRAMING,
              "The harness Node packet limit must be below the Hub's");
static_assert(NODE_PACKET_LIMIT != Atams::MINIMUM_MAXIMUM_BUS_PACKET_SIZE_PRE_FRAMING,
              "The harness Node packet limit must differ from the limit used before Bus init");

/* Flipped in the first byte of a var's value, so the value differs from the Node's real one */
static constexpr uint8_t VALUE_CHANGE_MASK {0x01U};

/*************************************************************************************/
/* PRIVATE TYPEDEFS                                                                  */
/*************************************************************************************/

/** @brief A genInfo var, and the error Bus init must end with when the Node reports a different value for it */
struct GenInfoMismatch_t
{
  Atams::VarID_t varID;
  Atams::Error_t expectedError;
};

/*************************************************************************************/
/* PRIVATE VARIABLES                                                                 */
/*************************************************************************************/

/* The Atams version is checked first, by its own step, so it has its own error */
static constexpr GenInfoMismatch_t GEN_INFO_MISMATCHES[]
{
  {Atams::BlockUniversal::VAR_ATAMS_VERSION_MAJOR, Atams::ERROR_ATAMS_VERSION_MISMATCH},
  {Atams::BlockUniversal::VAR_ATAMS_VERSION_MINOR, Atams::ERROR_ATAMS_VERSION_MISMATCH},
  {Atams::BlockUniversal::VAR_MAP_GEN_DAY,         Atams::ERROR_MEMORY_MAP_MISMATCH   },
  {Atams::BlockUniversal::VAR_MAP_GEN_MONTH,       Atams::ERROR_MEMORY_MAP_MISMATCH   },
  {Atams::BlockUniversal::VAR_MAP_GEN_YEAR,        Atams::ERROR_MEMORY_MAP_MISMATCH   },
  {Atams::BlockUniversal::VAR_MAP_GEN_HOUR,        Atams::ERROR_MEMORY_MAP_MISMATCH   },
  {Atams::BlockUniversal::VAR_MAP_GEN_MINUTE,      Atams::ERROR_MEMORY_MAP_MISMATCH   },
  {Atams::BlockUniversal::VAR_MAP_GEN_SECOND,      Atams::ERROR_MEMORY_MAP_MISMATCH   },
  {Atams::BlockUniversal::VAR_MAP_CHECKSUM,        Atams::ERROR_MEMORY_MAP_MISMATCH   },
  {Atams::BlockUniversal::VAR_MAP_NUMBER_OF_VARS,  Atams::ERROR_MEMORY_MAP_MISMATCH   },
};

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

/**
 * @brief Add one Node to the Bus, with its Hub Node using hubMemoryMap and the Node library
 *        initialised with the test map, then add the Node library to the loop.
 */
static void setUpOneNodeBus(AtamsTestHarness::Router         &router,
                            AtamsTestHarness::StepLoop       &loop,
                            Atams::Bus                       &bus,
                            Atams::Node                      &hubNode,
                            const Atams::Node::MemoryMap_t   &hubMemoryMap)
{
  attachAndInitNode(router);

  HARNESS_REQUIRE_EQ(hubNode.init(hubMemoryMap),  Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(bus.addNodeToBus(hubNode),   Atams::ERROR_NONE);

  loop.addNode(Atams::updateCommsPolling, Atams::updateCommsBlocking);
}

/**
 * @brief Check Bus init completes and leaves the Hub Node with the Node's packet limit.
 */
static void checkBusInitCompletes(Atams::Bus &bus, AtamsTestHarness::StepLoop &loop, Atams::Node &hubNode)
{
  Atams::Error_t error {Atams::ERROR_NONE};

  HARNESS_CHECK_EQ(runBusInit(bus, loop, error), Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(bus.getBusInitState(error), Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(hubNode.validateGenInfo(),         Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(hubNode.getNodeMaxPacketSize(),    NODE_PACKET_LIMIT);
  HARNESS_CHECK_EQ(hubNode.getEffectivePacketLimit(), NODE_PACKET_LIMIT);
}

/**
 * @brief Check the Hub Node no longer holds a collected packet limit, so it uses the protocol minimum until the next Bus init.
 */
static void checkPacketLimitCleared(Atams::Node &hubNode)
{
  HARNESS_CHECK_EQ(hubNode.getNodeMaxPacketSize(),    0U);
  HARNESS_CHECK_EQ(hubNode.getEffectivePacketLimit(), Atams::MINIMUM_MAXIMUM_BUS_PACKET_SIZE_PRE_FRAMING);
}

/**
 * @brief Check Bus init fails with expectedError.
 */
static void checkBusInitFails(Atams::Bus &bus, AtamsTestHarness::StepLoop &loop, const Atams::Error_t expectedError)
{
  Atams::Error_t error {Atams::ERROR_NONE};

  HARNESS_CHECK_EQ(runBusInit(bus, loop, error), Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error, expectedError);

  HARNESS_CHECK_EQ(bus.getBusInitState(error), Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error, expectedError);
}

/**
 * @brief  Flip the lowest bit of the value's first byte, so the value always changes
 *         whatever the var's length.
 *
 * @param  varBits A value in the layout Router::setReadValueOverride() takes.
 *
 * @return The flipped value, in the same layout.
 */
static uint32_t flipFirstValueBit(const uint32_t varBits)
{
  uint8_t  valueBytes[sizeof(varBits)] {};
  uint32_t changedVarBits {0U};

  std::memcpy(valueBytes, &varBits, sizeof(varBits));
  valueBytes[0U] ^= VALUE_CHANGE_MASK;
  std::memcpy(&changedVarBits, valueBytes, sizeof(changedVarBits));

  return (changedVarBits);
}

/**
 * @return value in the layout Router::setReadValueOverride() takes.
 */
static uint32_t getVarBits(const uint16_t value)
{
  uint32_t varBits {0U};

  std::memcpy(&varBits, &value, sizeof(value));

  return (varBits);
}

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief Bus init completes when the Node runs the Hub Node's Memory Map, and completes
 *        again when repeated. Hub Node init and deinit clear the collected packet limit,
 *        and the next Bus init collects it again.
 */
void testBusInitComplete(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode(TEST_NODE_ID);
  AtamsTestHarness::StepLoop loop(router, mode);

  setUpOneNodeBus(router, loop, bus, hubNode, Atams::MapTest::hubMemoryMap);

  loop.start();

  checkBusInitCompletes(bus, loop, hubNode);
  checkBusInitCompletes(bus, loop, hubNode);

  HARNESS_REQUIRE_EQ(hubNode.init(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);
  checkPacketLimitCleared(hubNode);
  checkBusInitCompletes(bus, loop, hubNode);

  hubNode.deinit();
  checkPacketLimitCleared(hubNode);

  loop.stop();
}

/**
 * @brief Bus init fails when the Node reports a different value for any one genInfo var:
 *        ERROR_ATAMS_VERSION_MISMATCH for the Atams version, ERROR_MEMORY_MAP_MISMATCH for
 *        the rest. Bus init completes once the Node reports its real values again.
 */
void testBusInitGenInfoMismatch(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode(TEST_NODE_ID);
  AtamsTestHarness::StepLoop loop(router, mode);
  std::vector<uint32_t>      nodeVarBits;

  setUpOneNodeBus(router, loop, bus, hubNode, Atams::MapTest::hubMemoryMap);
  setRouterContentFaultInfo(router);

  HARNESS_REQUIRE_EQ(Atams::TestNodeInterface::get().getAllVarBits(nodeVarBits), Atams::ERROR_NONE);

  loop.start();

  for (const GenInfoMismatch_t &genInfoMismatch : GEN_INFO_MISMATCHES)
  {
    HARNESS_REQUIRE(router.setReadValueOverride(genInfoMismatch.varID, flipFirstValueBit(nodeVarBits[genInfoMismatch.varID])));

    checkBusInitFails(bus, loop, genInfoMismatch.expectedError);

    router.clearReadValueOverrides();
  }

  checkBusInitCompletes(bus, loop, hubNode);

  loop.stop();
}

/**
 * @brief Bus init fails with ERROR_NODE_PACKET_SIZE when the Node reports a packet limit
 *        below the protocol minimum, and the Hub Node keeps no collected limit. Bus init
 *        completes once the Node reports its real limit again.
 */
void testBusInitNodePacketSizeTooSmall(const AtamsTestHarness::Mode_t mode)
{
  static constexpr uint16_t TOO_SMALL_PACKET_LIMIT {Atams::MINIMUM_MAXIMUM_BUS_PACKET_SIZE_PRE_FRAMING - 1U};

  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode(TEST_NODE_ID);
  AtamsTestHarness::StepLoop loop(router, mode);

  setUpOneNodeBus(router, loop, bus, hubNode, Atams::MapTest::hubMemoryMap);
  setRouterContentFaultInfo(router);

  HARNESS_REQUIRE(router.setReadValueOverride(Atams::BlockUniversal::VAR_MAX_BUS_PACKET_SIZE, getVarBits(TOO_SMALL_PACKET_LIMIT)));

  loop.start();

  checkBusInitFails(bus, loop, Atams::ERROR_NODE_PACKET_SIZE);
  checkPacketLimitCleared(hubNode);

  router.clearReadValueOverrides();

  checkBusInitCompletes(bus, loop, hubNode);

  loop.stop();
}

/**
 * @brief Bus init fails with ERROR_RESPONSE_TIMEOUT when no Node answers at the Hub Node's ID.
 */
void testBusInitNoNodeAtID(const AtamsTestHarness::Mode_t mode)
{
  /* The Node stays at TEST_NODE_ID, so nothing answers at this ID */
  static constexpr uint8_t UNUSED_NODE_ID {7U};
  static_assert(UNUSED_NODE_ID != TEST_NODE_ID, "UNUSED_NODE_ID must differ from the Node's ID");

  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode(UNUSED_NODE_ID);
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error {Atams::ERROR_NONE};

  setUpOneNodeBus(router, loop, bus, hubNode, Atams::MapTest::hubMemoryMap);

  loop.start();

  HARNESS_CHECK_EQ(runBusInit(bus, loop, error), Atams::PROCESS_ERROR);
  HARNESS_CHECK_EQ(error, Atams::ERROR_RESPONSE_TIMEOUT);

  loop.stop();
}

/**
 * @brief Every Node library copy gets its own Node ID through the config process, then Bus
 *        init completes with each Hub Node holding its Node's packet limit, capped at the
 *        Hub's own limit.
 */
void testBusInitAllTestNodes(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  std::vector<Atams::Node>   hubNodes(NUMBER_OF_TEST_NODES);
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error {Atams::ERROR_NONE};

  const TestNodeDevices_t devices {addTestNodes(router, loop, NUMBER_OF_TEST_NODES)};

  loop.start();

  configureTestNodes(router, loop, bus, devices, hubNodes, Atams::MapTest::hubMemoryMap);

  HARNESS_CHECK_EQ(runBusInit(bus, loop, error), Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);

  for (uint16_t nodeIndex {0U}; nodeIndex < NUMBER_OF_TEST_NODES; nodeIndex++)
  {
    const uint16_t nodeLimit {getTestNodes()[nodeIndex]->maxBusPacketSizePreFraming};
    const uint16_t hubLimit  {Atams::HubPlatform::MAX_BUS_PACKET_SIZE_PRE_FRAMING};

    HARNESS_CHECK_EQ(hubNodes[nodeIndex].getNodeMaxPacketSize(),    nodeLimit);
    HARNESS_CHECK_EQ(hubNodes[nodeIndex].getEffectivePacketLimit(), std::min(nodeLimit, hubLimit));
  }

  loop.stop();
}

} /* End Namespace - AtamsTests */


/**
  * @}End of File
  */
