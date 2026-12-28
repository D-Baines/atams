/**
  ******************************************************************************
  * @file    MemoryMapTestMigrated.cpp
  *
  * @author  D. Baines
  *
  * @brief   Auto-generated file containing public function definitions
  *          for an Atams Memory Map with name: TestMigrated.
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
  * Exception: this file is not subject to that license. You may use, modify and
  * distribute it, including in proprietary projects, without publishing it.
  *
  ******************************************************************************
  */

/*************************************************************************************/
/* INCLUDES                                                                          */
/*************************************************************************************/

#include "MapTestMigrated.hpp"

#include "SharedPlatform.hpp"

#ifdef ATAMS_NODE_APP_CORE
#include "Atams/Node/AppCore/AppCore.hpp"
#else
#include "Atams/Node/CommsCore/CommsCore.hpp"
#endif

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams { namespace MapTestMigrated {

/*************************************************************************************/
/* STATIC CONSTANTS                                                                  */
/*************************************************************************************/

static constexpr GenInfo_t s_genInfo
{
  /* .atamsVersionMajor = */ 0U,
  /* .atamsVersionMinor = */ 1U,
  /* .genDay            = */ 28U,
  /* .genMonth          = */ 12U,
  /* .genYear           = */ 2026U,
  /* .genHour           = */ 10U,
  /* .genMinute         = */ 55U,
  /* .genSecond         = */ 30U,
  /* .genChecksum       = */ 2376401363U,
  /* .noOfVars          = */ 31U
};

static constexpr uint32_t GEN_NVM_CHECKSUM {1649759452U};

static_assert(0U == Atams::ATAMS_VERSION_MAJOR, "Autogen VERSION_MAJOR out of sync with Atams::ATAMS_VERSION_MAJOR");
static_assert(1U == Atams::ATAMS_VERSION_MINOR, "Autogen VERSION_MINOR out of sync with Atams::ATAMS_VERSION_MINOR");

static constexpr NodeVarInfo_t s_varInfoList[]
{
  /*------------------------ Universal Var Info -------------------------*/
  
  BlockUniversal::varInfoList[BlockUniversal::VAR_ATAMS_VERSION_MAJOR],
  BlockUniversal::varInfoList[BlockUniversal::VAR_ATAMS_VERSION_MINOR],
  BlockUniversal::varInfoList[BlockUniversal::VAR_ATAMS_VERSION_PATCH],
  BlockUniversal::varInfoList[BlockUniversal::VAR_MAP_GEN_DAY],
  BlockUniversal::varInfoList[BlockUniversal::VAR_MAP_GEN_MONTH],
  BlockUniversal::varInfoList[BlockUniversal::VAR_MAP_GEN_YEAR],
  BlockUniversal::varInfoList[BlockUniversal::VAR_MAP_GEN_HOUR],
  BlockUniversal::varInfoList[BlockUniversal::VAR_MAP_GEN_MINUTE],
  BlockUniversal::varInfoList[BlockUniversal::VAR_MAP_GEN_SECOND],
  BlockUniversal::varInfoList[BlockUniversal::VAR_MAP_CHECKSUM],
  BlockUniversal::varInfoList[BlockUniversal::VAR_MAP_NUMBER_OF_VARS],
  BlockUniversal::varInfoList[BlockUniversal::VAR_MAX_BUS_PACKET_SIZE],
  BlockUniversal::varInfoList[BlockUniversal::VAR_CONFIGURATION_PASSKEY],
  BlockUniversal::varInfoList[BlockUniversal::VAR_CONFIGURATION_STATUS],
  BlockUniversal::varInfoList[BlockUniversal::VAR_NODE_ID],
  BlockUniversal::varInfoList[BlockUniversal::VAR_BITRATE],
  BlockUniversal::varInfoList[BlockUniversal::VAR_WATCHDOG_PERIOD],
  BlockUniversal::varInfoList[BlockUniversal::VAR_STORE_ALL],
  BlockUniversal::varInfoList[BlockUniversal::VAR_RESTORE_USER_BLOCKS],
  BlockUniversal::varInfoList[BlockUniversal::VAR_RESTORE_ALL],
  BlockUniversal::varInfoList[BlockUniversal::VAR_RESET_NODE],
  BlockUniversal::varInfoList[BlockUniversal::VAR_STORAGE_STATUS],
  BlockUniversal::varInfoList[BlockUniversal::VAR_STORAGE_PROCESS_COMPLETE],
  BlockUniversal::varInfoList[BlockUniversal::VAR_WATCHDOG_FAULT_ACTIVE],
  BlockUniversal::varInfoList[BlockUniversal::VAR_WATCHDOG_RESET],
  BlockUniversal::varInfoList[BlockUniversal::VAR_CRC_ERROR_COUNT],
  BlockUniversal::varInfoList[BlockUniversal::VAR_COBS_ERROR_COUNT],
  BlockUniversal::varInfoList[BlockUniversal::VAR_RX_OVERFLOW_COUNT],

  /*--------------------------- User Var Info ---------------------------*/

  /* [BlockNvmTest::VAR_NVM_VAR_CONSTANT] = */
  {
    /* .type           = */ Atams::TYPE_UINT8,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xA7D2C943U,
  },
  /* [BlockNvmTest::VAR_NVM_VAR_NAME_CHANGE_2] = */
  {
    /* .type           = */ Atams::TYPE_UINT16,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xBC0F55B9U,
  },
  /* [BlockNvmTest::VAR_NVM_VAR_TYPE_CHANGE] = */
  {
    /* .type           = */ Atams::TYPE_FLOAT,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x9B4CF335U,
  }
};

/*************************************************************************************/
/* INIT FUNCTION DEFINITIONS                                                         */
/*************************************************************************************/
                                        
Atams::Error_t initGenInfo(void)
{
  Atams::Error_t error {Atams::ERROR_NONE};

  if (!error) error = Atams::setVar(BlockUniversal::VAR_ATAMS_VERSION_MAJOR, s_genInfo.atamsVersionMajor);
  if (!error) error = Atams::setVar(BlockUniversal::VAR_ATAMS_VERSION_MINOR, s_genInfo.atamsVersionMinor);
  if (!error) error = Atams::setVar(BlockUniversal::VAR_MAP_GEN_DAY, s_genInfo.genDay);
  if (!error) error = Atams::setVar(BlockUniversal::VAR_MAP_GEN_MONTH, s_genInfo.genMonth);
  if (!error) error = Atams::setVar(BlockUniversal::VAR_MAP_GEN_YEAR, s_genInfo.genYear);
  if (!error) error = Atams::setVar(BlockUniversal::VAR_MAP_GEN_HOUR, s_genInfo.genHour);
  if (!error) error = Atams::setVar(BlockUniversal::VAR_MAP_GEN_MINUTE, s_genInfo.genMinute);
  if (!error) error = Atams::setVar(BlockUniversal::VAR_MAP_GEN_SECOND, s_genInfo.genSecond);
  if (!error) error = Atams::setVar(BlockUniversal::VAR_MAP_CHECKSUM, s_genInfo.genChecksum);
  if (!error) error = Atams::setVar(BlockUniversal::VAR_MAP_NUMBER_OF_VARS, s_genInfo.noOfVars);  

  return (error == Atams::ERROR_NONE ?
          Atams::ERROR_NONE          :
          Atams::ERROR_MEMORY_MAP    );
}

Atams::Error_t initUserDefaults(void)
{
  Atams::Error_t error {Atams::ERROR_NONE};

  if (!error) error = Atams::setVar(BlockNvmTest::VAR_NVM_VAR_CONSTANT, BlockNvmTest::DEFAULT_NVM_VAR_CONSTANT);
  if (!error) error = Atams::setVar(BlockNvmTest::VAR_NVM_VAR_NAME_CHANGE_2, BlockNvmTest::DEFAULT_NVM_VAR_NAME_CHANGE_2);
  if (!error) error = Atams::setVar(BlockNvmTest::VAR_NVM_VAR_TYPE_CHANGE, BlockNvmTest::DEFAULT_NVM_VAR_TYPE_CHANGE);  

  return (error == Atams::ERROR_NONE ?
          Atams::ERROR_NONE          :
          Atams::ERROR_MEMORY_MAP    );
}

/*************************************************************************************/
/* EXTERN CONSTANTS                                                                  */
/*************************************************************************************/

constexpr MemoryMap_t nodeMemoryMap
{
  /* .sharedMap */
  {
    /* .genInfo     = */ MapTestMigrated::s_genInfo,
    /* .varInfoList = */ MapTestMigrated::s_varInfoList
  },
  /* genNvmChecksum   = */ MapTestMigrated::GEN_NVM_CHECKSUM,
  /* initGenInfo      = */ MapTestMigrated::initGenInfo,
  /* initUserDefaults = */ MapTestMigrated::initUserDefaults,
};

static_assert(nodeMemoryMap.sharedMap.varInfoListLength == nodeMemoryMap.sharedMap.genInfo.noOfVars,
              "Var info list length does not match genInfo.noOfVars - regenerate this map");
static_assert(nodeMemoryMap.sharedMap.varInfoListLength <= NodePlatform::NODE_NUMBER_OF_VARS,
              "Memory Map exceeds NodePlatform::NODE_NUMBER_OF_VARS var storage");

} } /* End Namespace - Atams::MapTestMigrated */

/**
  * @}End of File
  */
