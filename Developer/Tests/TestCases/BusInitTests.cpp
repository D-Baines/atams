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
#include "Atams/Hub/Bus.hpp"
#include "Atams/Hub/Node.hpp"
#include "Maps/Hub/MapTest/MapTest.hpp"
#include "Atams/Node/Developer/FramingConstants.hpp"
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

  const AtamsTestHarness::DeviceID_t nodeDevice {setUpOneNodeBus(router, loop, bus, hubNode, Atams::MapTest::hubMemoryMap)};

  setRouterContentFaultInfo(router);

  HARNESS_REQUIRE_EQ(Atams::TestNodeInterface::get().getAllVarBits(nodeVarBits), Atams::ERROR_NONE);

  loop.start();

  for (const GenInfoMismatch_t &genInfoMismatch : GEN_INFO_MISMATCHES)
  {
    HARNESS_REQUIRE(router.setReadValueOverride(nodeDevice, genInfoMismatch.varID, flipFirstValueBit(nodeVarBits[genInfoMismatch.varID])));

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

  const AtamsTestHarness::DeviceID_t nodeDevice {setUpOneNodeBus(router, loop, bus, hubNode, Atams::MapTest::hubMemoryMap)};

  setRouterContentFaultInfo(router);

  HARNESS_REQUIRE(router.setReadValueOverride(nodeDevice, Atams::BlockUniversal::VAR_MAX_BUS_PACKET_SIZE, getVarBits(TOO_SMALL_PACKET_LIMIT)));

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

/**
 * @brief Bus init checks the genInfo of every Node on the Bus: with NUMBER_OF_TEST_NODES
 *        Nodes on the Bus, it fails with ERROR_MEMORY_MAP_MISMATCH when only the last Node
 *        reports a different map checksum, and only that Hub Node holds the bus error.
 *        Bus init completes once that Node reports its real checksum again.
 */
void testBusInitGenInfoMismatchLastNode(const AtamsTestHarness::Mode_t mode)
{
  static constexpr uint16_t LAST_NODE_INDEX {NUMBER_OF_TEST_NODES - 1U};

  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  std::vector<Atams::Node>   hubNodes(NUMBER_OF_TEST_NODES);
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error {Atams::ERROR_NONE};
  std::vector<uint32_t>      lastNodeVarBits;

  const TestNodeDevices_t devices {addTestNodes(router, loop, NUMBER_OF_TEST_NODES)};

  setRouterContentFaultInfo(router);

  HARNESS_REQUIRE_EQ(static_cast<Atams::Error_t>(getTestNodes()[LAST_NODE_INDEX]->getAllVarBits(lastNodeVarBits)), Atams::ERROR_NONE);

  loop.start();

  configureTestNodes(router, loop, bus, devices, hubNodes, Atams::MapTest::hubMemoryMap);

  HARNESS_REQUIRE(router.setReadValueOverride(devices[LAST_NODE_INDEX],
                                              Atams::BlockUniversal::VAR_MAP_CHECKSUM,
                                              flipFirstValueBit(lastNodeVarBits[Atams::BlockUniversal::VAR_MAP_CHECKSUM])));

  checkBusInitFails(bus, loop, Atams::ERROR_MEMORY_MAP_MISMATCH);

  for (uint16_t nodeIndex {0U}; nodeIndex < NUMBER_OF_TEST_NODES; nodeIndex++)
  {
    const Atams::Error_t expectedBusError {(nodeIndex == LAST_NODE_INDEX) ? Atams::ERROR_MEMORY_MAP_MISMATCH : Atams::ERROR_NONE};

    HARNESS_CHECK_EQ(hubNodes[nodeIndex].getBusError(), expectedBusError);
  }

  router.clearReadValueOverrides();

  HARNESS_CHECK_EQ(runBusInit(bus, loop, error), Atams::PROCESS_COMPLETE);
  HARNESS_CHECK_EQ(error, Atams::ERROR_NONE);

  loop.stop();
}

} /* End Namespace - AtamsTests */


/**
  * @}End of File
  */
