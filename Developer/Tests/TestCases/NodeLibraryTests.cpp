/**
  ******************************************************************************
  * @file    NodeLibraryTests.cpp
  *
  * @author  D. Baines
  *
  * @brief   Tests of the Node library interface that need no bus traffic.
  *
  * @details Router::update() is never called, so nothing is delivered to the Node. The
  *          Node library keeps its state between tests, so every test starts with its
  *          own initSingleCore() call rather than assuming the Node has no Memory Map.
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
#include "Maps/Hub/MapTest/MapTest.hpp"
#include "Atams/Node/CommsCore/CommsCore.hpp"
#include "Atams/Shared/Utilities/AtamsUtilities.hpp"
#include "NodeTestMap.hpp"
#include "TestHelpers.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

namespace BlockTypes = Atams::MapTest::BlockTypes;

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

static Atams::VarID_t getFirstInvalidVarID(void)
{
  return (static_cast<Atams::VarID_t>(getNodeTestMap().sharedMap.genInfo.noOfVars));
}

/**
 * @brief Stands in for a generated init function that finds the map does not match its variables.
 */
static Atams::Error_t failInit(void)
{
  return (Atams::ERROR_MEMORY_MAP);
}

/**
 * @brief Copy the test map's variable info list so a test can alter it.
 */
static std::vector<Atams::NodeVarInfo_t> copyVarInfoList(void)
{
  const Atams::NodeSharedMemoryMap_t &sharedMap {getNodeTestMap().sharedMap};

  return (std::vector<Atams::NodeVarInfo_t>(sharedMap.varInfoList, sharedMap.varInfoList + sharedMap.varInfoListLength));
}

/**
 * @brief Build a Memory Map from sharedMap and the test map's other fields.
 */
static Atams::MemoryMap_t makeMemoryMap(const Atams::NodeSharedMemoryMap_t &sharedMap)
{
  const Atams::MemoryMap_t &goodMap {getNodeTestMap()};

  return (Atams::MemoryMap_t(sharedMap, goodMap.genNvmChecksum, goodMap.genInfoInitFn, goodMap.userDefaultsInitFn));
}

/**
 * @brief Calculate the genNvmChecksum that MapEditor would generate for varInfoList.
 */
static uint32_t calculateNvmChecksum(const std::vector<Atams::NodeVarInfo_t> &varInfoList)
{
  uint32_t rollingCRC;

  Atams::beginRollingCRC(rollingCRC);

  for (uint16_t varID {Atams::BlockUniversal::NUMBER_OF_VARS}; varID < varInfoList.size(); varID++)
  {
    const Atams::NodeVarInfo_t &varInfo {varInfoList[varID]};
    uint8_t                     nvmHashBytes[sizeof(varInfo.nvmHash)];

    Atams::uint32ToBuffer(varInfo.nvmHash, nvmHashBytes);

    Atams::updateRollingCRC(rollingCRC, varInfo.NVMStorage);

    for (const uint8_t nvmHashByte : nvmHashBytes)
    {
      Atams::updateRollingCRC(rollingCRC, nvmHashByte);
    }
  }

  return (Atams::getRollingCRC(rollingCRC));
}

/**
 * @brief Build a copy of the test map that uses varInfoList, with a genNvmChecksum that matches it.
 */
static Atams::MemoryMap_t makeMemoryMapWithNvmChecksum(const std::vector<Atams::NodeVarInfo_t> &varInfoList)
{
  const Atams::MemoryMap_t     &goodMap {getNodeTestMap()};
  Atams::NodeSharedMemoryMap_t  sharedMap(goodMap.sharedMap);

  sharedMap.varInfoList = varInfoList.data();

  return (Atams::MemoryMap_t(sharedMap, calculateNvmChecksum(varInfoList), goodMap.genInfoInitFn, goodMap.userDefaultsInitFn));
}

/**
 * @brief Check every result expected from a Node that has no Memory Map.
 */
static void checkNoMemoryMap(void)
{
  uint8_t value {0U};

  HARNESS_CHECK_EQ(Atams::setVar(Atams::BlockUniversal::VAR_ATAMS_VERSION_MAJOR, value), Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(Atams::getVar(Atams::BlockUniversal::VAR_ATAMS_VERSION_MAJOR, value), Atams::ERROR_VAR_ID);

  HARNESS_CHECK_EQ(Atams::storeAll(),    Atams::ERROR_MEMORY_MAP);
  HARNESS_CHECK_EQ(Atams::restoreAll(),  Atams::ERROR_MEMORY_MAP);
  HARNESS_CHECK_EQ(Atams::restoreUser(), Atams::ERROR_MEMORY_MAP);
}

/**
 * @brief Check initSingleCore() refuses badMemoryMap with expectedError, and leaves a Node that had
 *        the test map without a Memory Map. nvmError starts with a stale error, which must not
 *        change the result.
 */
static void checkMapRefused(const Atams::MemoryMap_t &badMemoryMap, const Atams::Error_t expectedError)
{
  Atams::Error_t nvmError {Atams::ERROR_NONE};

  HARNESS_REQUIRE_EQ(Atams::initSingleCore(getNodeTestMap(), nvmError),          Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(Atams::setVar(BlockTypes::VAR_WRITE_UINT8, uint8_t {1U}),    Atams::ERROR_NONE);

  nvmError = Atams::ERROR_NVM_HEADER_VALIDITY;

  HARNESS_CHECK_EQ(Atams::initSingleCore(badMemoryMap, nvmError), expectedError);
  checkNoMemoryMap();
}

/**
 * @brief Check a copy of the test map that uses varInfoList is refused with expectedError.
 */
static void checkVarInfoListRefused(const std::vector<Atams::NodeVarInfo_t> &varInfoList, const Atams::Error_t expectedError)
{
  Atams::NodeSharedMemoryMap_t sharedMap(getNodeTestMap().sharedMap);
  sharedMap.varInfoList = varInfoList.data();

  checkMapRefused(makeMemoryMap(sharedMap), expectedError);
}

/**
 * @brief Check setVar<T>() accepts matchingVarID and refuses the writeable variables of every other type.
 */
template <typename T>
static void checkSetVarTypes(const Atams::VarID_t matchingVarID)
{
  for (uint16_t varIndex {BlockTypes::VAR_WRITE_UINT8}; varIndex <= BlockTypes::VAR_WRITE_FLOAT; varIndex++)
  {
    const Atams::VarID_t varID         {static_cast<Atams::VarID_t>(varIndex)};
    const Atams::Error_t expectedError {(varID == matchingVarID) ? Atams::ERROR_NONE : Atams::ERROR_VAR_TYPE};

    HARNESS_CHECK_EQ(Atams::setVar(varID, static_cast<T>(1)), expectedError);
  }
}

/**
 * @brief Check getVar<T>() returns the 1 stored by checkSetVarTypes<T>() from matchingVarID, and refuses
 *        the writeable variables of every other type without changing the output.
 */
template <typename T>
static void checkGetVarTypes(const Atams::VarID_t matchingVarID)
{
  for (uint16_t varIndex {BlockTypes::VAR_WRITE_UINT8}; varIndex <= BlockTypes::VAR_WRITE_FLOAT; varIndex++)
  {
    const Atams::VarID_t varID         {static_cast<Atams::VarID_t>(varIndex)};
    const bool           typeMatches   {varID == matchingVarID};
    const Atams::Error_t expectedError {typeMatches ? Atams::ERROR_NONE : Atams::ERROR_VAR_TYPE};
    const T              expectedValue {typeMatches ? static_cast<T>(1) : static_cast<T>(0)};

    T value {static_cast<T>(0)};

    HARNESS_CHECK_EQ(Atams::getVar(varID, value), expectedError);
    HARNESS_CHECK_EQ(value,                       expectedValue);
  }
}

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief initSingleCore() accepts the test map and refuses maps that have been altered.
 */
void testNodeInit(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  const Atams::NodeSharedMemoryMap_t &goodSharedMap {getNodeTestMap().sharedMap};

  AtamsTestHarness::Router router;
  Atams::Error_t           nvmError {Atams::ERROR_NONE};
  uint8_t                  value    {0U};

  attachNode(router);

  /* The runner erases NVM before each test, so there is no stored data to load */
  HARNESS_CHECK_EQ(Atams::initSingleCore(getNodeTestMap(), nvmError), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(nvmError, Atams::ERROR_NVM_HEADER_VALIDITY);
  HARNESS_CHECK_EQ(Atams::getVar(Atams::BlockUniversal::VAR_ATAMS_VERSION_MAJOR, value), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(value, Atams::ATAMS_VERSION_MAJOR);

  /* Different Atams versions */
  Atams::NodeSharedMemoryMap_t wrongMajorVersion(goodSharedMap);
  wrongMajorVersion.genInfo.atamsVersionMajor++;
  checkMapRefused(makeMemoryMap(wrongMajorVersion), Atams::ERROR_ATAMS_VERSION_MISMATCH);

  Atams::NodeSharedMemoryMap_t wrongMinorVersion(goodSharedMap);
  wrongMinorVersion.genInfo.atamsVersionMinor++;
  checkMapRefused(makeMemoryMap(wrongMinorVersion), Atams::ERROR_ATAMS_VERSION_MISMATCH);

  /* No variable info list */
  Atams::NodeSharedMemoryMap_t noVarInfoList(goodSharedMap);
  noVarInfoList.varInfoList = nullptr;
  checkMapRefused(makeMemoryMap(noVarInfoList), Atams::ERROR_MEMORY_MAP);

  /* More variables than the variable info list holds, and fewer than the Universal Block */
  Atams::NodeSharedMemoryMap_t tooManyVars(goodSharedMap);
  tooManyVars.genInfo.noOfVars++;
  checkMapRefused(makeMemoryMap(tooManyVars), Atams::ERROR_MEMORY_MAP);

  Atams::NodeSharedMemoryMap_t tooFewVars(goodSharedMap);
  tooFewVars.genInfo.noOfVars = Atams::BlockUniversal::NUMBER_OF_VARS - 1U;
  checkMapRefused(makeMemoryMap(tooFewVars), Atams::ERROR_MEMORY_MAP);

  /* Checksum does not match the variables' types and access */
  Atams::NodeSharedMemoryMap_t wrongChecksum(goodSharedMap);
  wrongChecksum.genInfo.genChecksum++;
  checkMapRefused(makeMemoryMap(wrongChecksum), Atams::ERROR_MEMORY_MAP);

  /* Universal Block type and access differ from the library's BlockUniversal. Init never sets
   * VAR_COBS_ERROR_COUNT, so a failed setVar() type check cannot refuse the map instead. */
  std::vector<Atams::NodeVarInfo_t> universalTypeChanged {copyVarInfoList()};
  universalTypeChanged[Atams::BlockUniversal::VAR_COBS_ERROR_COUNT].type = Atams::TYPE_UINT8;
  checkVarInfoListRefused(universalTypeChanged, Atams::ERROR_MEMORY_MAP);

  std::vector<Atams::NodeVarInfo_t> universalAccessChanged {copyVarInfoList()};
  universalAccessChanged[Atams::BlockUniversal::VAR_NODE_ID].externalAccess = Atams::ACCESS_READ;
  checkVarInfoListRefused(universalAccessChanged, Atams::ERROR_MEMORY_MAP);

  /* Universal Block NVM fields differ from the library's BlockUniversal, which only the Node checks */
  std::vector<Atams::NodeVarInfo_t> universalNVMStorageChanged {copyVarInfoList()};
  universalNVMStorageChanged[Atams::BlockUniversal::VAR_NODE_ID].NVMStorage = Atams::ATAMS_FALSE;
  checkVarInfoListRefused(universalNVMStorageChanged, Atams::ERROR_MEMORY_MAP);

  std::vector<Atams::NodeVarInfo_t> universalHashChanged {copyVarInfoList()};
  universalHashChanged[Atams::BlockUniversal::VAR_NODE_ID].nvmHash++;
  checkVarInfoListRefused(universalHashChanged, Atams::ERROR_MEMORY_MAP);

  /* NVM checksum does not match the user variables' NVM hashes or storage */
  std::vector<Atams::NodeVarInfo_t> userHashChanged {copyVarInfoList()};
  userHashChanged[BlockTypes::VAR_WRITE_UINT8].nvmHash++;
  checkVarInfoListRefused(userHashChanged, Atams::ERROR_MEMORY_MAP);

  const Atams::MemoryMap_t &goodMap {getNodeTestMap()};
  const Atams::MemoryMap_t  wrongNVMChecksum(goodSharedMap, goodMap.genNvmChecksum + 1U, goodMap.genInfoInitFn, goodMap.userDefaultsInitFn);
  checkMapRefused(wrongNVMChecksum, Atams::ERROR_MEMORY_MAP);

  /* A user variable has the same NVM hash as VAR_NODE_ID. The map is only refused if the user variable is
   * stored in NVM. The NVM checksum matches both maps, so it cannot refuse them instead. */
  const uint32_t nodeIDHash {goodSharedMap.varInfoList[Atams::BlockUniversal::VAR_NODE_ID].nvmHash};

  std::vector<Atams::NodeVarInfo_t> unstoredHashRepeated {copyVarInfoList()};
  unstoredHashRepeated[BlockTypes::VAR_WRITE_UINT8].nvmHash = nodeIDHash;
  const Atams::MemoryMap_t unstoredHashRepeatedMap {makeMemoryMapWithNvmChecksum(unstoredHashRepeated)};
  HARNESS_CHECK_EQ(Atams::initSingleCore(unstoredHashRepeatedMap, nvmError), Atams::ERROR_NONE);

  std::vector<Atams::NodeVarInfo_t> storedHashRepeated {copyVarInfoList()};
  storedHashRepeated[Atams::MapTest::BlockNvmTest::VAR_NVM_VAR_CONSTANT].nvmHash = nodeIDHash;
  checkMapRefused(makeMemoryMapWithNvmChecksum(storedHashRepeated), Atams::ERROR_MEMORY_MAP);
}

/**
 * @brief initSingleCore() refuses a map whose generated init functions fail.
 */
void testNodeInitFunctions(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  const Atams::MemoryMap_t &goodMap {getNodeTestMap()};

  AtamsTestHarness::Router router;

  attachNode(router);

  const Atams::MemoryMap_t genInfoFails(goodMap.sharedMap, goodMap.genNvmChecksum, failInit, goodMap.userDefaultsInitFn);
  checkMapRefused(genInfoFails, Atams::ERROR_MEMORY_MAP);

  const Atams::MemoryMap_t userDefaultsFail(goodMap.sharedMap, goodMap.genNvmChecksum, goodMap.genInfoInitFn, failInit);
  checkMapRefused(userDefaultsFail, Atams::ERROR_MEMORY_MAP);
}

/**
 * @brief initSingleCore() returns ERROR_PLATFORM and leaves no Memory Map when reception cannot start.
 */
void testNodeInitPlatform(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;
  Atams::Error_t           nvmError {Atams::ERROR_NONE};

  /* The harness Platform cannot begin receiving until it is attached to a router */
  HARNESS_CHECK_EQ(Atams::initSingleCore(getNodeTestMap(), nvmError), Atams::ERROR_PLATFORM);
  checkNoMemoryMap();

  attachNode(router);

  HARNESS_CHECK_EQ(Atams::initSingleCore(getNodeTestMap(), nvmError), Atams::ERROR_NONE);
}

/**
 * @brief setVar() and getVar() refuse invalid variable IDs and types.
 */
void testNodeVarErrors(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;
  Atams::Error_t           nvmError {Atams::ERROR_NONE};

  attachNode(router);

  HARNESS_REQUIRE_EQ(Atams::initSingleCore(getNodeTestMap(), nvmError), Atams::ERROR_NONE);

  /* Invalid variable IDs leave the output unchanged */
  uint8_t value {1U};

  HARNESS_CHECK_EQ(Atams::setVar(getFirstInvalidVarID(), value), Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(Atams::getVar(getFirstInvalidVarID(), value), Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(Atams::setVar(Atams::VAR_ID_NULL,     value), Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(Atams::getVar(Atams::VAR_ID_NULL,     value), Atams::ERROR_VAR_ID);
  HARNESS_CHECK_EQ(value, 1U);

  checkSetVarTypes<uint8_t >(BlockTypes::VAR_WRITE_UINT8);
  checkSetVarTypes<int8_t  >(BlockTypes::VAR_WRITE_INT8);
  checkSetVarTypes<uint16_t>(BlockTypes::VAR_WRITE_UINT16);
  checkSetVarTypes<int16_t >(BlockTypes::VAR_WRITE_INT16);
  checkSetVarTypes<uint32_t>(BlockTypes::VAR_WRITE_UINT32);
  checkSetVarTypes<int32_t >(BlockTypes::VAR_WRITE_INT32);
  checkSetVarTypes<float   >(BlockTypes::VAR_WRITE_FLOAT);

  checkGetVarTypes<uint8_t >(BlockTypes::VAR_WRITE_UINT8);
  checkGetVarTypes<int8_t  >(BlockTypes::VAR_WRITE_INT8);
  checkGetVarTypes<uint16_t>(BlockTypes::VAR_WRITE_UINT16);
  checkGetVarTypes<int16_t >(BlockTypes::VAR_WRITE_INT16);
  checkGetVarTypes<uint32_t>(BlockTypes::VAR_WRITE_UINT32);
  checkGetVarTypes<int32_t >(BlockTypes::VAR_WRITE_INT32);
  checkGetVarTypes<float   >(BlockTypes::VAR_WRITE_FLOAT);

  /* External access only limits the Hub, so the Node application can set its read only variables */
  const uint8_t notDefaultValue {static_cast<uint8_t>(BlockTypes::DEFAULT_READ_UINT8 + 1U)};
  uint8_t       readValue       {BlockTypes::DEFAULT_READ_UINT8};

  HARNESS_CHECK_EQ(Atams::setVar(BlockTypes::VAR_READ_UINT8, notDefaultValue), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(Atams::getVar(BlockTypes::VAR_READ_UINT8, readValue),       Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(readValue, notDefaultValue);
}

} /* End Namespace - AtamsTests */


/**
  * @}End of File
  */
