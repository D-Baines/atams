/**
  ******************************************************************************
  * @file    NodeNVMTests.cpp
  *
  * @author  D. Baines
  *
  * @brief   Tests of the Node's NVM store, load, restore and migration.
  *
  * @details Every test stores an image with the plain Node library copy, changes the
  *          harness NVM or sets an NVM fault, then power cycles the Node and checks the
  *          load result. The library is called directly on the test thread with no bus
  *          traffic, so every test is polling only.
  *
  *          Migration stores under the Node MapTest Memory Map and loads under
  *          MapTestMigrated, generated from Maps/TestMapMigrated.yaml. Its NvmTest block keeps
  *          VAR_NVM_VAR_CONSTANT, renames VAR_NVM_VAR_NAME_CHANGE_1 to _2, and changes
  *          VAR_NVM_VAR_TYPE_CHANGE from uint32_t to float.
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
#include "Maps/Hub/MapTest/MapTest.hpp"
#include "Maps/Node/MapTestMigrated/MapTestMigrated.hpp"
#include "Maps/Node/MapTestNvmTooLarge/MapTestNvmTooLarge.hpp"
#include "Atams/Node/CommsCore/CommsCore.hpp"
#include "Atams/Node/Developer/NodeTypedefs.hpp"
#include "Atams/Shared/Utilities/AtamsUtilities.hpp"
#include "TestHelpers.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

namespace BlockTypesNvm        = Atams::MapTest::BlockTypesNvm;
namespace BlockNvmTest         = Atams::MapTest::BlockNvmTest;
namespace BlockNvmTestMigrated = Atams::MapTestMigrated::BlockNvmTest;

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

static constexpr uint8_t  TEST_NODE_ID               {42U};
static constexpr uint32_t TEST_WRITE_UINT32          {0x12345678U};

static constexpr uint8_t  TEST_NVM_CONSTANT_VALUE    {99U};
static constexpr uint16_t TEST_NVM_NAME_CHANGE_VALUE {999U};

/* Bit pattern of 100.0f, stored under MapTest's uint32_t type. If a retype were ever incorrectly
 * reinterpreted instead of defaulted, this would read back as 100.0f under MapTestMigrated's float
 * type - clearly distinct from its DEFAULT_NVM_VAR_TYPE_CHANGE (6.0f). */
static constexpr uint32_t TEST_NVM_TYPE_CHANGE_VALUE {0x42C80000U};

static constexpr uint8_t  NVM_BYTE_FLIP_MASK         {0xFFU};

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

static uint8_t readNVMByte(const uint32_t nvmIndex)
{
  uint8_t value {0U};

  HARNESS_REQUIRE(Atams::NodePlatform::readFromNVM(nvmIndex, &value, 1U));

  return (value);
}

static void overwriteNVMBytes(const uint32_t nvmIndex, const uint8_t * const bytesPtr, const uint32_t length)
{
  for (uint32_t byteIndex {0U}; byteIndex < length; byteIndex++)
  {
    Atams::NodePlatform::overwriteNVMByte(nvmIndex + byteIndex, bytesPtr[byteIndex]);
  }
}

static void flipNVMByte(const uint32_t nvmIndex)
{
  Atams::NodePlatform::overwriteNVMByte(nvmIndex, static_cast<uint8_t>(readNVMByte(nvmIndex) ^ NVM_BYTE_FLIP_MASK));
}

static uint32_t readStoredNVMLengthFromHeader(void)
{
  uint8_t lengthBuffer[Atams::NVM_HEADER_FIELD_SIZE_LENGTH] {};

  HARNESS_REQUIRE(Atams::NodePlatform::readFromNVM(Atams::NVM_HEADER_INDEX_LENGTH, lengthBuffer, Atams::NVM_HEADER_FIELD_SIZE_LENGTH));

  return (Atams::bufferToUint32(lengthBuffer));
}

static void writeStoredNVMLengthToHeader(const uint32_t length)
{
  uint8_t lengthBuffer[Atams::NVM_HEADER_FIELD_SIZE_LENGTH] {};

  Atams::uint32ToBuffer(length, lengthBuffer);

  overwriteNVMBytes(Atams::NVM_HEADER_INDEX_LENGTH, lengthBuffer, Atams::NVM_HEADER_FIELD_SIZE_LENGTH);
}

/**
 * @brief Write a new stored NVM length to the header, then a valid footer at the end of that
 *        length with the checksum of every byte before it, so a changed image still passes
 *        the checksum.
 */
static void rewriteNVMLengthAndFooter(const uint32_t length)
{
  writeStoredNVMLengthToHeader(length);

  const uint32_t footerIndex {length - Atams::NVM_FOOTER_SIZE};

  uint32_t rollingCRC {0U};

  Atams::beginRollingCRC(rollingCRC);

  for (uint32_t nvmIndex {0U}; nvmIndex < footerIndex; nvmIndex++)
  {
    Atams::updateRollingCRC(rollingCRC, readNVMByte(nvmIndex));
  }

  uint8_t footerBuffer[Atams::NVM_FOOTER_SIZE] {};

  Atams::uint32ToBuffer(Atams::NVM_HEADER_IDENTIFIER_VALID, &footerBuffer[Atams::NVM_FOOTER_INDEX_IDENTIFIER]);
  Atams::uint32ToBuffer(Atams::getRollingCRC(rollingCRC),   &footerBuffer[Atams::NVM_FOOTER_INDEX_CHECKSUM]);

  overwriteNVMBytes(footerIndex, footerBuffer, Atams::NVM_FOOTER_SIZE);
}

/**
 * @brief Walk the stored var entries and return the NVM index of the last one. Every entry
 *        before it, including the Universal Block's, is loaded before the last entry is read.
 */
static uint32_t findLastNVMEntryIndex(void)
{
  const uint32_t entriesEnd {readStoredNVMLengthFromHeader() - Atams::NVM_FOOTER_SIZE};

  uint32_t entryIndex     {Atams::NVM_HEADER_SIZE};
  uint32_t lastEntryIndex {Atams::NVM_HEADER_SIZE};

  while (entryIndex < entriesEnd)
  {
    lastEntryIndex = entryIndex;

    const uint8_t type {readNVMByte(entryIndex + Atams::NVM_VAR_ENTRY_INDEX_TYPE)};

    HARNESS_REQUIRE(type < Atams::NUMBER_OF_VAR_TYPES);

    entryIndex += Atams::NVM_VAR_ENTRY_HEADER_SIZE + Atams::TYPE_LENGTHS[type];
  }

  return (lastEntryIndex);
}

/**
 * @brief Initialise the test map, set one Universal Block and one user NVM var away from
 *        their defaults, and store them.
 */
static void storeTestImage(void)
{
  static_cast<void>(powerCycleNode());

  HARNESS_REQUIRE_EQ(Atams::setVar(Atams::BlockUniversal::VAR_NODE_ID, TEST_NODE_ID),      Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(Atams::setVar(BlockTypesNvm::VAR_WRITE_UINT32,    TEST_WRITE_UINT32), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(Atams::storeAll(), Atams::ERROR_NONE);
}

/**
 * @brief Initialise the test map, set the NvmTest block's vars away from their defaults, and
 *        store them.
 */
static void storeMigrationImage(void)
{
  static_cast<void>(powerCycleNode());

  HARNESS_REQUIRE_EQ(Atams::setVar(BlockNvmTest::VAR_NVM_VAR_CONSTANT,      TEST_NVM_CONSTANT_VALUE),    Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(Atams::setVar(BlockNvmTest::VAR_NVM_VAR_NAME_CHANGE_1, TEST_NVM_NAME_CHANGE_VALUE), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(Atams::setVar(BlockNvmTest::VAR_NVM_VAR_TYPE_CHANGE,   TEST_NVM_TYPE_CHANGE_VALUE), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(Atams::storeAll(), Atams::ERROR_NONE);
}

/**
 * @brief Re-initialise the library with MapTestMigrated, as a reflash with a changed map would.
 *
 * @return The init's NVM error.
 */
static Atams::Error_t initMigratedMap(void)
{
  Atams::Error_t nvmError {Atams::ERROR_NONE};

  HARNESS_REQUIRE_EQ(Atams::initSingleCore(Atams::MapTestMigrated::nodeMemoryMap, nvmError), Atams::ERROR_NONE);

  return (nvmError);
}

/**
 * @brief Re-initialise the library with MapTestNvmTooLarge, whose NVM vars need more space
 *        than the harness NVM_STORAGE_SIZE.
 *
 * @return The init's NVM error.
 */
static Atams::Error_t initTooLargeMap(void)
{
  Atams::Error_t nvmError {Atams::ERROR_NONE};

  HARNESS_REQUIRE_EQ(Atams::initSingleCore(Atams::MapTestNvmTooLarge::nodeMemoryMap, nvmError), Atams::ERROR_NONE);

  return (nvmError);
}

static void checkStorageStatus(const Atams::Error_t expectedError)
{
  uint8_t storageStatus {Atams::ERROR_STORAGE_PROCESS_FAILED};

  HARNESS_CHECK_EQ(Atams::getVar(Atams::BlockUniversal::VAR_STORAGE_STATUS, storageStatus), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(storageStatus, static_cast<uint8_t>(expectedError));
}

static void checkTestVars(const uint8_t expectedNodeID, const uint32_t expectedWriteUint32)
{
  uint8_t  nodeID      {0U};
  uint32_t writeUint32 {0U};

  HARNESS_CHECK_EQ(Atams::getVar(Atams::BlockUniversal::VAR_NODE_ID, nodeID),      Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(Atams::getVar(BlockTypesNvm::VAR_WRITE_UINT32,    writeUint32), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(nodeID,      expectedNodeID);
  HARNESS_CHECK_EQ(writeUint32, expectedWriteUint32);
}

static void checkMigratedVars(const uint8_t expectedConstant)
{
  uint8_t  constantValue   {0U};
  uint16_t nameChangeValue {0U};
  float    typeChangeValue {0.0F};

  HARNESS_CHECK_EQ(Atams::getVar(BlockNvmTestMigrated::VAR_NVM_VAR_CONSTANT,      constantValue),   Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(Atams::getVar(BlockNvmTestMigrated::VAR_NVM_VAR_NAME_CHANGE_2, nameChangeValue), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(Atams::getVar(BlockNvmTestMigrated::VAR_NVM_VAR_TYPE_CHANGE,   typeChangeValue), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(constantValue,   expectedConstant);
  HARNESS_CHECK_EQ(nameChangeValue, BlockNvmTestMigrated::DEFAULT_NVM_VAR_NAME_CHANGE_2);
  HARNESS_CHECK_EQ(typeChangeValue, BlockNvmTestMigrated::DEFAULT_NVM_VAR_TYPE_CHANGE);
}

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief Stored values load after a power cycle. restoreUser() then stores the user defaults
 *        and keeps the Universal Block values, and restoreAll() stores every default.
 */
void testNVMStoreLoadRestore(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;

  attachNode(router);

  storeTestImage();

  HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NONE);
  checkStorageStatus(Atams::ERROR_NONE);
  checkTestVars(TEST_NODE_ID, TEST_WRITE_UINT32);

  HARNESS_REQUIRE_EQ(Atams::restoreUser(), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NONE);
  checkStorageStatus(Atams::ERROR_NONE);
  checkTestVars(TEST_NODE_ID, BlockTypesNvm::DEFAULT_WRITE_UINT32);

  storeTestImage();

  HARNESS_REQUIRE_EQ(Atams::restoreAll(), Atams::ERROR_NONE);

  HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NONE);
  checkStorageStatus(Atams::ERROR_NONE);
  checkTestVars(Atams::BlockUniversal::DEFAULT_NODE_ID, BlockTypesNvm::DEFAULT_WRITE_UINT32);
}

/**
 * @brief A corrupt header identifier is refused.
 */
void testNVMHeaderIdentifierCorrupt(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;

  attachNode(router);

  storeTestImage();

  flipNVMByte(Atams::NVM_HEADER_INDEX_IDENTIFIER);

  HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NVM_HEADER_VALIDITY);
  checkStorageStatus(Atams::ERROR_NVM_HEADER_VALIDITY);
  checkTestVars(Atams::BlockUniversal::DEFAULT_NODE_ID, BlockTypesNvm::DEFAULT_WRITE_UINT32);
}

/**
 * @brief An image written by a different NVM format version is refused.
 */
void testNVMFormatVersionMismatch(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;

  attachNode(router);

  storeTestImage();

  Atams::NodePlatform::overwriteNVMByte(Atams::NVM_HEADER_INDEX_FORMAT_VERSION, static_cast<uint8_t>(Atams::NVM_FORMAT_VERSION + 1U));

  HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NVM_FORMAT_VERSION_MISMATCH);
  checkStorageStatus(Atams::ERROR_NVM_FORMAT_VERSION_MISMATCH);
  checkTestVars(Atams::BlockUniversal::DEFAULT_NODE_ID, BlockTypesNvm::DEFAULT_WRITE_UINT32);
}

/**
 * @brief A stored NVM length larger than the platform NVM is refused.
 */
void testNVMLengthAboveStorage(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;

  attachNode(router);

  storeTestImage();

  writeStoredNVMLengthToHeader(Atams::NodePlatform::NVM_STORAGE_SIZE + 1U);

  HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NVM_HEADER_LENGTH);
  checkStorageStatus(Atams::ERROR_NVM_HEADER_LENGTH);
  checkTestVars(Atams::BlockUniversal::DEFAULT_NODE_ID, BlockTypesNvm::DEFAULT_WRITE_UINT32);
}

/**
 * @brief A stored NVM length shorter than the footer is refused before the footer index is
 *        calculated from it.
 */
void testNVMLengthBelowFooter(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;

  attachNode(router);

  storeTestImage();

  writeStoredNVMLengthToHeader(Atams::NVM_FOOTER_SIZE - 1U);

  HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NVM_HEADER_LENGTH);
  checkStorageStatus(Atams::ERROR_NVM_HEADER_LENGTH);
  checkTestVars(Atams::BlockUniversal::DEFAULT_NODE_ID, BlockTypesNvm::DEFAULT_WRITE_UINT32);
}

/**
 * @brief A stored NVM length too short to hold the header and footer is refused.
 */
void testNVMLengthBelowHeaderAndFooter(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;

  attachNode(router);

  storeTestImage();

  writeStoredNVMLengthToHeader(Atams::NVM_HEADER_SIZE + Atams::NVM_FOOTER_SIZE - 1U);

  HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NVM_HEADER_LENGTH);
  checkStorageStatus(Atams::ERROR_NVM_HEADER_LENGTH);
  checkTestVars(Atams::BlockUniversal::DEFAULT_NODE_ID, BlockTypesNvm::DEFAULT_WRITE_UINT32);
}

/**
 * @brief A corrupt footer identifier is refused, as a store stopped before the footer leaves.
 */
void testNVMFooterIdentifierCorrupt(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;

  attachNode(router);

  storeTestImage();

  flipNVMByte(readStoredNVMLengthFromHeader() - Atams::NVM_FOOTER_SIZE + Atams::NVM_FOOTER_INDEX_IDENTIFIER);

  HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NVM_HEADER_VALIDITY);
  checkStorageStatus(Atams::ERROR_NVM_HEADER_VALIDITY);
  checkTestVars(Atams::BlockUniversal::DEFAULT_NODE_ID, BlockTypesNvm::DEFAULT_WRITE_UINT32);
}

/**
 * @brief A corrupt stored value fails the checksum.
 */
void testNVMChecksumMismatch(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;

  attachNode(router);

  storeTestImage();

  flipNVMByte(findLastNVMEntryIndex() + Atams::NVM_VAR_ENTRY_HEADER_SIZE);

  HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NVM_CHECKSUM);
  checkStorageStatus(Atams::ERROR_NVM_CHECKSUM);
  checkTestVars(Atams::BlockUniversal::DEFAULT_NODE_ID, BlockTypesNvm::DEFAULT_WRITE_UINT32);
}

/**
 * @brief An invalid entry type that passes the checksum is refused, and the vars loaded
 *        before it are returned to their defaults.
 */
void testNVMEntryTypeInvalid(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;

  attachNode(router);

  storeTestImage();

  Atams::NodePlatform::overwriteNVMByte(findLastNVMEntryIndex() + Atams::NVM_VAR_ENTRY_INDEX_TYPE, static_cast<uint8_t>(Atams::NUMBER_OF_VAR_TYPES));
  rewriteNVMLengthAndFooter(readStoredNVMLengthFromHeader());

  HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NVM_ENTRY_CORRUPT);
  checkStorageStatus(Atams::ERROR_NVM_ENTRY_CORRUPT);
  checkTestVars(Atams::BlockUniversal::DEFAULT_NODE_ID, BlockTypesNvm::DEFAULT_WRITE_UINT32);
}

/**
 * @brief An image that ends part way through an entry header, and passes the checksum, is
 *        refused, and the vars loaded before it are returned to their defaults.
 */
void testNVMEntryHeaderTruncated(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;

  attachNode(router);

  storeTestImage();

  rewriteNVMLengthAndFooter(findLastNVMEntryIndex() + Atams::NVM_VAR_ENTRY_HEADER_SIZE - 1U + Atams::NVM_FOOTER_SIZE);

  HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NVM_ENTRY_CORRUPT);
  checkStorageStatus(Atams::ERROR_NVM_ENTRY_CORRUPT);
  checkTestVars(Atams::BlockUniversal::DEFAULT_NODE_ID, BlockTypesNvm::DEFAULT_WRITE_UINT32);
}

/**
 * @brief An image that ends part way through an entry's value, and passes the checksum, is
 *        refused, and the vars loaded before it are returned to their defaults.
 */
void testNVMEntryValueTruncated(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;

  attachNode(router);

  storeTestImage();

  rewriteNVMLengthAndFooter(readStoredNVMLengthFromHeader() - 1U);

  HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NVM_ENTRY_CORRUPT);
  checkStorageStatus(Atams::ERROR_NVM_ENTRY_CORRUPT);
  checkTestVars(Atams::BlockUniversal::DEFAULT_NODE_ID, BlockTypesNvm::DEFAULT_WRITE_UINT32);
}

/**
 * @brief Loading under a changed map keeps unchanged vars, defaults renamed and retyped vars,
 *        and rewrites NVM for the new map, so the next load needs no migration.
 */
void testNVMMigration(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;

  attachNode(router);

  storeMigrationImage();

  HARNESS_CHECK_EQ(initMigratedMap(), Atams::ERROR_NONE);
  checkStorageStatus(Atams::ERROR_NONE);
  checkMigratedVars(TEST_NVM_CONSTANT_VALUE);

  HARNESS_CHECK_EQ(readStoredNVMLengthFromHeader(), Atams::MapTestMigrated::REQUIRED_NVM_SIZE);

  HARNESS_CHECK_EQ(initMigratedMap(), Atams::ERROR_NONE);
  checkMigratedVars(TEST_NVM_CONSTANT_VALUE);
}

/**
 * @brief A failed rewrite after migration is reported and loads the defaults. The failed
 *        store has already erased NVM, so the next load finds no image.
 */
void testNVMMigrationStoreFails(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;

  attachNode(router);

  storeMigrationImage();

  Atams::NodePlatform::setNVMFault(Atams::NodePlatform::NVM_FAULT_WRITE);

  HARNESS_CHECK_EQ(initMigratedMap(), Atams::ERROR_PLATFORM);
  checkStorageStatus(Atams::ERROR_PLATFORM);
  checkMigratedVars(BlockNvmTestMigrated::DEFAULT_NVM_VAR_CONSTANT);

  Atams::NodePlatform::setNVMFault(Atams::NodePlatform::NVM_FAULT_NONE);

  HARNESS_CHECK_EQ(initMigratedMap(), Atams::ERROR_NVM_HEADER_VALIDITY);
}

/**
 * @brief A map needing more NVM than the platform has is reported at init, even with no
 *        stored image, and storeAll() refuses it without erasing the stored image.
 */
void testNVMMapTooLarge(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;

  attachNode(router);

  HARNESS_CHECK_EQ(initTooLargeMap(), Atams::ERROR_NVM_PLATFORM_SIZE);
  checkStorageStatus(Atams::ERROR_NVM_PLATFORM_SIZE);

  storeTestImage();

  HARNESS_CHECK_EQ(initTooLargeMap(), Atams::ERROR_NVM_PLATFORM_SIZE);
  HARNESS_CHECK_EQ(Atams::storeAll(), Atams::ERROR_NVM_PLATFORM_SIZE);

  HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NONE);
  checkStorageStatus(Atams::ERROR_NONE);
  checkTestVars(TEST_NODE_ID, TEST_WRITE_UINT32);
}

/**
 * @brief NVM platform faults are reported. A failed read loads the defaults, a failed erase
 *        leaves the stored image, and a failed write after the erase leaves no image.
 */
void testNVMPlatformFaults(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;

  attachNode(router);

  storeTestImage();

  Atams::NodePlatform::setNVMFault(Atams::NodePlatform::NVM_FAULT_READ);
  HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_PLATFORM);
  checkStorageStatus(Atams::ERROR_PLATFORM);
  checkTestVars(Atams::BlockUniversal::DEFAULT_NODE_ID, BlockTypesNvm::DEFAULT_WRITE_UINT32);

  Atams::NodePlatform::setNVMFault(Atams::NodePlatform::NVM_FAULT_ERASE);
  HARNESS_CHECK_EQ(Atams::storeAll(), Atams::ERROR_PLATFORM);

  Atams::NodePlatform::setNVMFault(Atams::NodePlatform::NVM_FAULT_NONE);
  HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NONE);
  checkStorageStatus(Atams::ERROR_NONE);
  checkTestVars(TEST_NODE_ID, TEST_WRITE_UINT32);

  Atams::NodePlatform::setNVMFault(Atams::NodePlatform::NVM_FAULT_WRITE);
  HARNESS_CHECK_EQ(Atams::storeAll(), Atams::ERROR_PLATFORM);

  Atams::NodePlatform::setNVMFault(Atams::NodePlatform::NVM_FAULT_NONE);
  HARNESS_CHECK_EQ(powerCycleNode(), Atams::ERROR_NVM_HEADER_VALIDITY);
  checkStorageStatus(Atams::ERROR_NVM_HEADER_VALIDITY);
  checkTestVars(Atams::BlockUniversal::DEFAULT_NODE_ID, BlockTypesNvm::DEFAULT_WRITE_UINT32);
}

} /* End Namespace - AtamsTests */


/**
  * @}End of File
  */
