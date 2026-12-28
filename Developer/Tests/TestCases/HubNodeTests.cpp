/**
  ******************************************************************************
  * @file    HubNodeTests.cpp
  *
  * @author  D. Baines
  *
  * @brief   Tests of the Hub Atams::Node class that need no bus traffic.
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
#include "Harness/StepLoop.hpp"
#include "Atams/Hub/Node.hpp"
#include "Maps/Hub/MapTest/MapTest.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

namespace BlockTypes      = Atams::MapTest::BlockTypes;
namespace BlockTypesNvm   = Atams::MapTest::BlockTypesNvm;
namespace BlockPacketFill = Atams::MapTest::BlockPacketFill;

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

static constexpr uint8_t TEST_NODE_ID {1U};

/* The limit used until Bus init collects the Node's own limit */
static constexpr uint16_t PACKET_LIMIT {Atams::MINIMUM_MAXIMUM_BUS_PACKET_SIZE_PRE_FRAMING};

/* A write request datagram and a read response datagram both hold a header and the value */
static constexpr uint16_t UINT32_DATAGRAM_LENGTH {Atams::DATAGRAM_SIZE_HEADER + sizeof(uint32_t)};

/* Number of uint32_t datagrams that fit within the limit */
static constexpr uint16_t UINT32_DATAGRAMS_THAT_FIT {(PACKET_LIMIT - Atams::PACKET_HEADER_SIZE) / UINT32_DATAGRAM_LENGTH};

static constexpr uint16_t NUMBER_OF_UINT32_FILL_VARS {BlockPacketFill::VAR_WRITE_UINT32_20 - BlockPacketFill::VAR_WRITE_UINT32_1 + 1U};

static_assert(UINT32_DATAGRAMS_THAT_FIT < NUMBER_OF_UINT32_FILL_VARS,
              "Test map has too few uint32_t variables to overflow a packet");

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

static Atams::VarID_t getFirstInvalidVarID(void)
{
  return (static_cast<Atams::VarID_t>(Atams::MapTest::hubMemoryMap.sharedMap.genInfo.noOfVars));
}

static Atams::VarID_t getUint32FillVarID(const uint16_t index)
{
  return (static_cast<Atams::VarID_t>(BlockPacketFill::VAR_WRITE_UINT32_1 + index));
}

static bool isRequestActive(Atams::Node &node, const Atams::VarID_t varID)
{
  Atams::Access_t         access  {Atams::ACCESS_NONE};
  Atams::RequestPattern_t pattern {Atams::REQUEST_INACTIVE};

  HARNESS_CHECK_EQ(node.getRequestPattern(varID, access, pattern), Atams::ERROR_NONE);

  return (pattern != Atams::REQUEST_INACTIVE);
}

/**
 * @brief Check the request packet holds no datagrams and no response datagrams are expected.
 */
static void checkNoRequests(Atams::Node &node)
{
  HARNESS_CHECK_EQ(node.getRequestPacketLength(),    Atams::PACKET_HEADER_SIZE);
  HARNESS_CHECK_EQ(node.getExpectedResponseLength(), Atams::PACKET_HEADER_SIZE);
  HARNESS_CHECK_EQ(node.getWriteListLength(),        0U);
}

/**
 * @brief Check every Node function that takes a variable ID returns ERROR_VAR_ID for varID.
 */
static void checkAllFunctionsRefuseVarID(Atams::Node &node, const Atams::VarID_t varID)
{
  uint8_t                 value   {0U};
  uint8_t                 length  {0U};
  bool                    flag    {false};
  Atams::VarType_t        type    {Atams::TYPE_NULL};
  Atams::Access_t         access  {Atams::ACCESS_NONE};
  Atams::RequestPattern_t pattern {Atams::REQUEST_INACTIVE};

  HARNESS_CHECK_EQ(node.setVar(varID, value),                                                    Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(node.getVar(varID, value),                                                    Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(node.getVarLength(varID, length),                                             Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(node.getVarType(varID, type),                                                 Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(node.isVarNVMStored(varID, flag),                                             Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(node.getVarIfDataReady(varID, value),                                         Atams::ERROR_VAR_ID);

  HARNESS_CHECK_EQ(node.setRequestPattern(varID, Atams::ACCESS_READ, Atams::REQUEST_STREAM),     Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(node.getRequestPattern(varID, access, pattern),                               Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(node.clearRequestPatterns(varID, varID),                                      Atams::ERROR_VAR_ID);

  HARNESS_CHECK_EQ(node.setWriteUntilAck(varID, value),                                          Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(node.setReadUntilAck(varID),                                                  Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(node.setWriteStream(varID),                                                   Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(node.setReadStream(varID),                                                    Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(node.stopStream(varID),                                                       Atams::ERROR_VAR_ID);

  HARNESS_CHECK_EQ(node.isDataReady(varID, flag),                                                Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(node.clearDataReady(varID),                                                   Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(node.isWriteAcked(varID, flag),                                               Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(node.clearWriteAck(varID),                                                    Atams::ERROR_VAR_ID);

  HARNESS_CHECK_EQ(node.clearDataReadySetReadStream(varID),                                      Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(node.stopStreamIsDataReady(varID, flag),                                      Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(node.stopStreamGetVarIfDataReady(varID, value),                               Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(node.clearAckSetWriteStream(varID, value),                                    Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(node.stopStreamGetWriteAck(varID, flag),                                      Atams::ERROR_VAR_ID);

  checkNoRequests(node);
}

/**
 * @brief Check every result expected from a Node that has no Memory Map.
 */
static void checkNoMemoryMap(Atams::Node &node)
{
  HARNESS_CHECK(!node.getMemoryMapIsValid());
  HARNESS_CHECK_EQ(node.validateGenInfo(),      Atams::ERROR_MEMORY_MAP);
  HARNESS_CHECK_EQ(node.validateAtamsVersion(), Atams::ERROR_MEMORY_MAP);

  checkAllFunctionsRefuseVarID(node, Atams::BlockUniversal::VAR_ATAMS_VERSION_MAJOR);
}

/**
 * @brief Check validateMemoryMap() and init() refuse sharedMap with expectedError. Only init() changes
 *        a Node that already has a Memory Map, leaving it without one.
 */
static void checkMapRefused(const Atams::HubSharedMemoryMap_t &sharedMap, const Atams::Error_t expectedError)
{
  const Atams::Node::MemoryMap_t badMemoryMap(sharedMap);
  Atams::Node                    node(TEST_NODE_ID);

  HARNESS_CHECK_EQ(node.init(badMemoryMap), expectedError);
  checkNoMemoryMap(node);

  HARNESS_REQUIRE_EQ(node.init(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(node.setReadStream(BlockTypes::VAR_READ_UINT8), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(Atams::Node::validateMemoryMap(badMemoryMap), expectedError);
  HARNESS_CHECK(node.getMemoryMapIsValid());
  HARNESS_CHECK(isRequestActive(node, BlockTypes::VAR_READ_UINT8));

  HARNESS_CHECK_EQ(node.init(badMemoryMap), expectedError);
  checkNoMemoryMap(node);
}

/**
 * @brief Copy the test map's variable info list so a test can alter it.
 */
static std::vector<Atams::HubVarInfo_t> copyVarInfoList(void)
{
  const Atams::HubSharedMemoryMap_t &sharedMap {Atams::MapTest::hubMemoryMap.sharedMap};

  return (std::vector<Atams::HubVarInfo_t>(sharedMap.varInfoList, sharedMap.varInfoList + sharedMap.varInfoListLength));
}

/**
 * @brief Check a copy of the test map that uses varInfoList is refused with expectedError.
 */
static void checkVarInfoListRefused(const std::vector<Atams::HubVarInfo_t> &varInfoList, const Atams::Error_t expectedError)
{
  Atams::HubSharedMemoryMap_t sharedMap(Atams::MapTest::hubMemoryMap.sharedMap);
  sharedMap.varInfoList = varInfoList.data();

  checkMapRefused(sharedMap, expectedError);
}

/**
 * @brief Check setVar<T>() accepts matchingVarID and refuses the writeable variables of every other type.
 */
template <typename T>
static void checkSetVarTypes(Atams::Node &node, const Atams::VarID_t matchingVarID)
{
  for (uint16_t varIndex {BlockTypes::VAR_WRITE_UINT8}; varIndex <= BlockTypes::VAR_WRITE_FLOAT; varIndex++)
  {
    const Atams::VarID_t varID         {static_cast<Atams::VarID_t>(varIndex)};
    const Atams::Error_t expectedError {(varID == matchingVarID) ? Atams::ERROR_NONE : Atams::ERROR_VAR_TYPE};

    HARNESS_CHECK_EQ(node.setVar(varID, static_cast<T>(1)), expectedError);
  }
}

/**
 * @brief Check getVar<T>() returns the 1 stored by checkSetVarTypes<T>() from matchingVarID, and refuses
 *        the writeable variables of every other type without changing the output.
 */
template <typename T>
static void checkGetVarTypes(Atams::Node &node, const Atams::VarID_t matchingVarID)
{
  for (uint16_t varIndex {BlockTypes::VAR_WRITE_UINT8}; varIndex <= BlockTypes::VAR_WRITE_FLOAT; varIndex++)
  {
    const Atams::VarID_t varID         {static_cast<Atams::VarID_t>(varIndex)};
    const bool           typeMatches   {varID == matchingVarID};
    const Atams::Error_t expectedError {typeMatches ? Atams::ERROR_NONE : Atams::ERROR_VAR_TYPE};
    const T              expectedValue {typeMatches ? static_cast<T>(1) : static_cast<T>(0)};

    T value {static_cast<T>(0)};

    HARNESS_CHECK_EQ(node.getVar(varID, value), expectedError);
    HARNESS_CHECK_EQ(value,                     expectedValue);
  }
}

/**
 * @brief Set a stream request on as many uint32_t variables as fit within PACKET_LIMIT.
 */
static void fillPacketWithStreams(Atams::Node &node, const Atams::Access_t access)
{
  for (uint16_t index {0U}; index < UINT32_DATAGRAMS_THAT_FIT; index++)
  {
    HARNESS_REQUIRE_EQ(node.setRequestPattern(getUint32FillVarID(index), access, Atams::REQUEST_STREAM), Atams::ERROR_NONE);
  }
}

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief A Node without a Memory Map refuses every variable, before init() and after deinit().
 */
void testHubNodeNoMemoryMap(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  Atams::Node node(TEST_NODE_ID);

  checkNoMemoryMap(node);

  HARNESS_REQUIRE_EQ(node.init(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(node.setReadStream(BlockTypes::VAR_READ_UINT8), Atams::ERROR_NONE);

  node.deinit();

  checkNoMemoryMap(node);
}

/**
 * @brief validateMemoryMap() and init() accept the test map and refuse maps that have been altered.
 */
void testHubNodeInit(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  const Atams::HubSharedMemoryMap_t &goodSharedMap {Atams::MapTest::hubMemoryMap.sharedMap};

  Atams::Node node(TEST_NODE_ID);

  HARNESS_CHECK_EQ(Atams::Node::validateMemoryMap(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(node.init(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);
  HARNESS_CHECK(node.getMemoryMapIsValid());
  HARNESS_CHECK_EQ(node.getNodeID(), TEST_NODE_ID);
  checkNoRequests(node);

  /* Different Atams versions */
  Atams::HubSharedMemoryMap_t wrongMajorVersion(goodSharedMap);
  wrongMajorVersion.genInfo.atamsVersionMajor++;
  checkMapRefused(wrongMajorVersion, Atams::ERROR_ATAMS_VERSION_MISMATCH);

  Atams::HubSharedMemoryMap_t wrongMinorVersion(goodSharedMap);
  wrongMinorVersion.genInfo.atamsVersionMinor++;
  checkMapRefused(wrongMinorVersion, Atams::ERROR_ATAMS_VERSION_MISMATCH);

  /* No variable info list */
  Atams::HubSharedMemoryMap_t noVarInfoList(goodSharedMap);
  noVarInfoList.varInfoList = nullptr;
  checkMapRefused(noVarInfoList, Atams::ERROR_MEMORY_MAP);

  /* More variables than the variable info list holds, and fewer than the Universal Block */
  Atams::HubSharedMemoryMap_t tooManyVars(goodSharedMap);
  tooManyVars.genInfo.noOfVars++;
  checkMapRefused(tooManyVars, Atams::ERROR_MEMORY_MAP);

  Atams::HubSharedMemoryMap_t tooFewVars(goodSharedMap);
  tooFewVars.genInfo.noOfVars = Atams::BlockUniversal::NUMBER_OF_VARS - 1U;
  checkMapRefused(tooFewVars, Atams::ERROR_MEMORY_MAP);

  /* Checksum does not match the variables */
  Atams::HubSharedMemoryMap_t wrongChecksum(goodSharedMap);
  wrongChecksum.genInfo.genChecksum++;
  checkMapRefused(wrongChecksum, Atams::ERROR_MEMORY_MAP);

  /* Universal Block type, access and NVM storage differ from the library's BlockUniversal */
  std::vector<Atams::HubVarInfo_t> universalTypeChanged {copyVarInfoList()};
  universalTypeChanged[Atams::BlockUniversal::VAR_COBS_ERROR_COUNT].type = Atams::TYPE_UINT8;
  checkVarInfoListRefused(universalTypeChanged, Atams::ERROR_MEMORY_MAP);

  std::vector<Atams::HubVarInfo_t> universalAccessChanged {copyVarInfoList()};
  universalAccessChanged[Atams::BlockUniversal::VAR_NODE_ID].externalAccess = Atams::ACCESS_READ;
  checkVarInfoListRefused(universalAccessChanged, Atams::ERROR_MEMORY_MAP);

  std::vector<Atams::HubVarInfo_t> universalNVMStorageChanged {copyVarInfoList()};
  universalNVMStorageChanged[Atams::BlockUniversal::VAR_NODE_ID].NVMStorage = Atams::ATAMS_FALSE;
  checkVarInfoListRefused(universalNVMStorageChanged, Atams::ERROR_MEMORY_MAP);
}

/**
 * @brief getVarType() and isVarNVMStored() return the type and NVM storage flag from the Memory Map.
 */
void testHubNodeVarInfo(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  Atams::Node node(TEST_NODE_ID);

  HARNESS_REQUIRE_EQ(node.init(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);

  Atams::VarType_t type        {Atams::TYPE_NULL};
  bool             isNVMStored {false};

  HARNESS_CHECK_EQ(node.getVarType(BlockTypesNvm::VAR_READ_INT16, type),            Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(type,                                                            Atams::TYPE_INT16);
  HARNESS_CHECK_EQ(node.isVarNVMStored(BlockTypesNvm::VAR_READ_INT16, isNVMStored), Atams::ERROR_NONE);
  HARNESS_CHECK(isNVMStored);

  HARNESS_CHECK_EQ(node.getVarType(BlockTypes::VAR_WRITE_FLOAT, type),            Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(type,                                                          Atams::TYPE_FLOAT);
  HARNESS_CHECK_EQ(node.isVarNVMStored(BlockTypes::VAR_WRITE_FLOAT, isNVMStored), Atams::ERROR_NONE);
  HARNESS_CHECK(!isNVMStored);
}

/**
 * @brief setVar() and getVar() refuse invalid variable IDs, types and access.
 */
void testHubNodeVarErrors(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  Atams::Node node(TEST_NODE_ID);

  HARNESS_REQUIRE_EQ(node.init(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);

  checkAllFunctionsRefuseVarID(node, getFirstInvalidVarID());
  checkAllFunctionsRefuseVarID(node, Atams::VAR_ID_NULL);

  checkSetVarTypes<uint8_t >(node, BlockTypes::VAR_WRITE_UINT8);
  checkSetVarTypes<int8_t  >(node, BlockTypes::VAR_WRITE_INT8);
  checkSetVarTypes<uint16_t>(node, BlockTypes::VAR_WRITE_UINT16);
  checkSetVarTypes<int16_t >(node, BlockTypes::VAR_WRITE_INT16);
  checkSetVarTypes<uint32_t>(node, BlockTypes::VAR_WRITE_UINT32);
  checkSetVarTypes<int32_t >(node, BlockTypes::VAR_WRITE_INT32);
  checkSetVarTypes<float   >(node, BlockTypes::VAR_WRITE_FLOAT);

  checkGetVarTypes<uint8_t >(node, BlockTypes::VAR_WRITE_UINT8);
  checkGetVarTypes<int8_t  >(node, BlockTypes::VAR_WRITE_INT8);
  checkGetVarTypes<uint16_t>(node, BlockTypes::VAR_WRITE_UINT16);
  checkGetVarTypes<int16_t >(node, BlockTypes::VAR_WRITE_INT16);
  checkGetVarTypes<uint32_t>(node, BlockTypes::VAR_WRITE_UINT32);
  checkGetVarTypes<int32_t >(node, BlockTypes::VAR_WRITE_INT32);
  checkGetVarTypes<float   >(node, BlockTypes::VAR_WRITE_FLOAT);

  /* Read only variables can be read but not set */
  uint8_t value {1U};

  HARNESS_CHECK_EQ(node.setVar(BlockTypes::VAR_READ_UINT8, value), Atams::ERROR_ACCESS_INVALID);
  HARNESS_CHECK_EQ(node.getVar(BlockTypes::VAR_READ_UINT8, value), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(value, 0U);
}

/**
 * @brief setRequestPattern(), and the functions that call it, refuse invalid arguments and leave the
 *        request packet unchanged.
 */
void testHubNodeRequestErrors(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  const Atams::Access_t         invalidAccess  {static_cast<Atams::Access_t>(Atams::ACCESS_WRITE + 1U)};
  const Atams::RequestPattern_t invalidPattern {Atams::NUMBER_OF_REQUEST_PATTERNS};

  const uint8_t  value          {1U};
  const uint16_t wrongTypeValue {1U};

  Atams::Node node(TEST_NODE_ID);

  HARNESS_REQUIRE_EQ(node.init(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);

  /* Invalid access and pattern */
  HARNESS_CHECK_EQ(node.setRequestPattern(BlockTypes::VAR_WRITE_UINT8, invalidAccess,      Atams::REQUEST_STREAM), Atams::ERROR_ACCESS_INVALID);
  HARNESS_CHECK_EQ(node.setRequestPattern(BlockTypes::VAR_WRITE_UINT8, Atams::ACCESS_READ, invalidPattern),        Atams::ERROR_REQUEST_PATTERN_INVALID);

  /* Writes to a read only variable */
  HARNESS_CHECK_EQ(node.setRequestPattern(BlockTypes::VAR_READ_UINT8, Atams::ACCESS_WRITE, Atams::REQUEST_STREAM), Atams::ERROR_ACCESS_INVALID);
  HARNESS_CHECK_EQ(node.setWriteStream(BlockTypes::VAR_READ_UINT8),                                                Atams::ERROR_ACCESS_INVALID);
  HARNESS_CHECK_EQ(node.setWriteUntilAck(BlockTypes::VAR_READ_UINT8, value),                                       Atams::ERROR_ACCESS_INVALID);
  HARNESS_CHECK_EQ(node.clearAckSetWriteStream(BlockTypes::VAR_READ_UINT8, value),                                 Atams::ERROR_ACCESS_INVALID);

  /* Writes of the wrong type */
  HARNESS_CHECK_EQ(node.setWriteUntilAck(BlockTypes::VAR_WRITE_UINT8, wrongTypeValue),                             Atams::ERROR_VAR_TYPE);
  HARNESS_CHECK_EQ(node.clearAckSetWriteStream(BlockTypes::VAR_WRITE_UINT8, wrongTypeValue),                       Atams::ERROR_VAR_TYPE);

  HARNESS_CHECK(!isRequestActive(node, BlockTypes::VAR_READ_UINT8));
  HARNESS_CHECK(!isRequestActive(node, BlockTypes::VAR_WRITE_UINT8));
  checkNoRequests(node);

  /* Valid requests, so the errors above are not from the variables themselves */
  HARNESS_CHECK_EQ(node.setWriteStream(BlockTypes::VAR_WRITE_UINT8), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(node.setReadStream(BlockTypes::VAR_WRITE_UINT8),  Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(node.setReadStream(BlockTypes::VAR_READ_UINT8),   Atams::ERROR_NONE);
}

/**
 * @brief Repeating a request adds nothing to the request packet or the write list, and changing it
 *        replaces the original request.
 */
void testHubNodeRequestRepeat(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  const uint16_t headerLength  {Atams::PACKET_HEADER_SIZE + Atams::DATAGRAM_SIZE_HEADER};
  const uint16_t payloadLength {sizeof(uint8_t)};

  Atams::Node node(TEST_NODE_ID);

  HARNESS_REQUIRE_EQ(node.init(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);

  /* One more repeat than the write list can hold */
  for (uint16_t setCount {0U}; setCount <= Atams::WriteList::LIST_MAX_LENGTH; setCount++)
  {
    HARNESS_REQUIRE_EQ(node.setWriteStream(BlockTypes::VAR_WRITE_UINT8), Atams::ERROR_NONE);
    HARNESS_REQUIRE_EQ(node.getRequestPacketLength(),    headerLength + payloadLength);
    HARNESS_REQUIRE_EQ(node.getExpectedResponseLength(), headerLength);
    HARNESS_REQUIRE_EQ(node.getWriteListLength(),        1U);
  }

  HARNESS_CHECK_EQ(node.setReadStream(BlockTypes::VAR_WRITE_UINT8), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(node.getRequestPacketLength(),    headerLength);
  HARNESS_CHECK_EQ(node.getExpectedResponseLength(), headerLength + payloadLength);
  HARNESS_CHECK_EQ(node.getWriteListLength(),        0U);

  /* Stopping a read, then a write, leaves nothing behind */
  HARNESS_CHECK_EQ(node.stopStream(BlockTypes::VAR_WRITE_UINT8), Atams::ERROR_NONE);
  checkNoRequests(node);

  HARNESS_CHECK_EQ(node.setWriteStream(BlockTypes::VAR_WRITE_UINT8), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(node.stopStream(BlockTypes::VAR_WRITE_UINT8),     Atams::ERROR_NONE);
  checkNoRequests(node);
}

/**
 * @brief Before Bus init, requests are refused once the request packet or the expected response would
 *        exceed the protocol minimum packet size.
 */
void testHubNodePacketLimits(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  const uint16_t       fullLength    {Atams::PACKET_HEADER_SIZE + (UINT32_DATAGRAMS_THAT_FIT * UINT32_DATAGRAM_LENGTH)};
  const Atams::VarID_t overflowVarID {getUint32FillVarID(UINT32_DATAGRAMS_THAT_FIT)};

  Atams::Node node(TEST_NODE_ID);

  HARNESS_REQUIRE_EQ(node.init(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(node.getNodeMaxPacketSize(),    0U);
  HARNESS_CHECK_EQ(node.getEffectivePacketLimit(), PACKET_LIMIT);

  /* Writes fill the request packet */
  fillPacketWithStreams(node, Atams::ACCESS_WRITE);

  HARNESS_CHECK_EQ(node.getRequestPacketLength(), fullLength);
  HARNESS_CHECK_EQ(node.getWriteListLength(),     UINT32_DATAGRAMS_THAT_FIT);

  HARNESS_CHECK_EQ(node.setWriteStream(overflowVarID), Atams::ERROR_REQUEST_BUFFER_LENGTH);

  HARNESS_CHECK(!isRequestActive(node, overflowVarID));
  HARNESS_CHECK_EQ(node.getRequestPacketLength(), fullLength);
  HARNESS_CHECK_EQ(node.getWriteListLength(),     UINT32_DATAGRAMS_THAT_FIT);

  node.clearAllRequestPatterns();
  checkNoRequests(node);

  /* Reads fill the expected response */
  fillPacketWithStreams(node, Atams::ACCESS_READ);

  HARNESS_CHECK_EQ(node.getExpectedResponseLength(), fullLength);

  HARNESS_CHECK_EQ(node.setReadStream(overflowVarID), Atams::ERROR_RESPONSE_BUFFER_LENGTH);

  HARNESS_CHECK(!isRequestActive(node, overflowVarID));
  HARNESS_CHECK_EQ(node.getExpectedResponseLength(), fullLength);

  /* Removing one request makes room for another */
  HARNESS_CHECK_EQ(node.stopStream(getUint32FillVarID(0U)), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(node.setReadStream(overflowVarID),       Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(node.getExpectedResponseLength(),        fullLength);
}

/**
 * @brief clearRequestPatterns() only removes requests inside a valid range, and
 *        clearAllRequestPatterns() removes them all.
 */
void testHubNodeClearRequests(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  const Atams::VarID_t varBefore {BlockPacketFill::VAR_WRITE_UINT32_1};
  const Atams::VarID_t varFirst  {BlockPacketFill::VAR_WRITE_UINT32_2};
  const Atams::VarID_t varLast   {BlockPacketFill::VAR_WRITE_UINT32_3};
  const Atams::VarID_t varAfter  {BlockPacketFill::VAR_WRITE_UINT32_4};

  Atams::Node node(TEST_NODE_ID);

  HARNESS_REQUIRE_EQ(node.init(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);

  HARNESS_REQUIRE_EQ(node.setReadStream(varBefore), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(node.setReadStream(varFirst),  Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(node.setReadStream(varLast),   Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(node.setReadStream(varAfter),  Atams::ERROR_NONE);

  /* Invalid ranges change nothing */
  HARNESS_CHECK_EQ(node.clearRequestPatterns(varAfter, varBefore),               Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(node.clearRequestPatterns(varBefore, getFirstInvalidVarID()), Atams::ERROR_VAR_ID);

  HARNESS_CHECK(isRequestActive(node, varBefore));
  HARNESS_CHECK(isRequestActive(node, varFirst));
  HARNESS_CHECK(isRequestActive(node, varLast));
  HARNESS_CHECK(isRequestActive(node, varAfter));

  /* Only requests inside the range are removed */
  HARNESS_CHECK_EQ(node.clearRequestPatterns(varFirst, varLast), Atams::ERROR_NONE);

  HARNESS_CHECK( isRequestActive(node, varBefore));
  HARNESS_CHECK(!isRequestActive(node, varFirst));
  HARNESS_CHECK(!isRequestActive(node, varLast));
  HARNESS_CHECK( isRequestActive(node, varAfter));

  node.clearAllRequestPatterns();

  HARNESS_CHECK(!isRequestActive(node, varBefore));
  HARNESS_CHECK(!isRequestActive(node, varAfter));
  checkNoRequests(node);
}

/**
 * @brief With no responses received, the data ready and write ack flags are false and no new data
 *        can be read.
 */
void testHubNodeFlags(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  bool     dataReady      {true};
  bool     ackReceived    {true};
  uint8_t  value          {1U};
  uint16_t wrongTypeValue {1U};

  Atams::Node node(TEST_NODE_ID);

  HARNESS_REQUIRE_EQ(node.init(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(node.isDataReady(BlockTypes::VAR_WRITE_UINT8, dataReady), Atams::ERROR_NONE);
  HARNESS_CHECK(!dataReady);

  HARNESS_CHECK_EQ(node.isWriteAcked(BlockTypes::VAR_WRITE_UINT8, ackReceived), Atams::ERROR_NONE);
  HARNESS_CHECK(!ackReceived);

  HARNESS_CHECK_EQ(node.getVarIfDataReady(BlockTypes::VAR_WRITE_UINT8, wrongTypeValue), Atams::ERROR_VAR_TYPE);
  HARNESS_CHECK_EQ(node.getVarIfDataReady(BlockTypes::VAR_WRITE_UINT8, value),          Atams::ERROR_NEW_DATA_NOT_READY);

  /* The output is unchanged on error */
  HARNESS_CHECK_EQ(wrongTypeValue, 1U);
  HARNESS_CHECK_EQ(value,          1U);

  /* The combined functions stop the stream before reading the flag */
  dataReady   = true;
  ackReceived = true;

  HARNESS_REQUIRE_EQ(node.setReadStream(BlockTypes::VAR_WRITE_UINT8), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(node.stopStreamGetVarIfDataReady(BlockTypes::VAR_WRITE_UINT8, value), Atams::ERROR_NEW_DATA_NOT_READY);
  HARNESS_CHECK(!isRequestActive(node, BlockTypes::VAR_WRITE_UINT8));

  HARNESS_REQUIRE_EQ(node.setReadStream(BlockTypes::VAR_WRITE_UINT8), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(node.stopStreamIsDataReady(BlockTypes::VAR_WRITE_UINT8, dataReady), Atams::ERROR_NONE);
  HARNESS_CHECK(!dataReady);
  HARNESS_CHECK(!isRequestActive(node, BlockTypes::VAR_WRITE_UINT8));

  HARNESS_REQUIRE_EQ(node.setWriteStream(BlockTypes::VAR_WRITE_UINT8), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(node.stopStreamGetWriteAck(BlockTypes::VAR_WRITE_UINT8, ackReceived), Atams::ERROR_NONE);
  HARNESS_CHECK(!ackReceived);
  HARNESS_CHECK(!isRequestActive(node, BlockTypes::VAR_WRITE_UINT8));
}

} /* End Namespace - AtamsTests */

/**
  * @}End of File
  */
