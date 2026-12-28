/**
  ******************************************************************************
  * @file    MemoryMapTestNvmTooLarge.cpp
  *
  * @author  D. Baines
  *
  * @brief   Auto-generated file containing public function definitions
  *          for an Atams Memory Map with name: TestNvmTooLarge.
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

#include "MapTestNvmTooLarge.hpp"

#include "SharedPlatform.hpp"

#ifdef ATAMS_NODE_APP_CORE
#include "Atams/Node/AppCore/AppCore.hpp"
#else
#include "Atams/Node/CommsCore/CommsCore.hpp"
#endif

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams { namespace MapTestNvmTooLarge {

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
  /* .genSecond         = */ 31U,
  /* .genChecksum       = */ 3152310059U,
  /* .noOfVars          = */ 148U
};

static constexpr uint32_t GEN_NVM_CHECKSUM {1546153300U};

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

  /* [BlockNvmTooLarge::VAR_NVM_VAR_1] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x074AA921U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_2] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x141A5AD5U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_3] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xE671D9D6U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_4] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x32BBBD3DU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_5] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xC0D03E3EU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_6] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xD380CDCAU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_7] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x21EB4EC9U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_8] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x7FF872EDU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_9] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x8D93F1EEU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_10] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xB04F5D94U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_11] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x4224DE97U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_12] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x51742D63U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_13] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xA31FAE60U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_14] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x77D5CA8BU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_15] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x85BE4988U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_16] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x96EEBA7CU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_17] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x6485397FU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_18] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x3A96055BU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_19] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xC8FD8658U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_20] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x84A8F50DU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_21] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x76C3760EU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_22] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x659385FAU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_23] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x97F806F9U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_24] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x43326212U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_25] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xB159E111U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_26] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xA20912E5U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_27] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x506291E6U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_28] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x0E71ADC2U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_29] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xFC1A2EC1U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_30] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x970A6D7AU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_31] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x6561EE79U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_32] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x76311D8DU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_33] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x845A9E8EU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_34] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x5090FA65U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_35] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xA2FB7966U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_36] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xB1AB8A92U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_37] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x43C00991U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_38] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x1DD335B5U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_39] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xEFB8B6B6U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_40] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xED67A43FU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_41] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x1F0C273CU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_42] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x0C5CD4C8U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_43] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xFE3757CBU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_44] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x2AFD3320U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_45] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xD896B023U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_46] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xCBC643D7U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_47] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x39ADC0D4U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_48] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x67BEFCF0U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_49] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x95D57FF3U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_50] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xFEC53C48U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_51] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x0CAEBF4BU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_52] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x1FFE4CBFU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_53] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xED95CFBCU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_54] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x395FAB57U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_55] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xCB342854U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_56] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xD864DBA0U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_57] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x2A0F58A3U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_58] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x741C6487U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_59] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x8677E784U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_60] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xCA2294D1U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_61] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x384917D2U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_62] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x2B19E426U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_63] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xD9726725U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_64] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x0DB803CEU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_65] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xFFD380CDU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_66] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xEC837339U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_67] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x1EE8F03AU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_68] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x40FBCC1EU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_69] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xB2904F1DU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_70] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xD9800CA6U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_71] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x2BEB8FA5U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_72] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x38BB7C51U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_73] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xCAD0FF52U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_74] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x1E1A9BB9U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_75] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xEC7118BAU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_76] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xFF21EB4EU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_77] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x0D4A684DU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_78] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x53595469U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_79] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xA132D76AU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_80] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x3EF9065BU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_81] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xCC928558U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_82] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xDFC276ACU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_83] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x2DA9F5AFU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_84] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xF9639144U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_85] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x0B081247U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_86] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x1858E1B3U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_87] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xEA3362B0U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_88] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xB4205E94U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_89] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x464BDD97U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_90] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x2D5B9E2CU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_91] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xDF301D2FU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_92] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xCC60EEDBU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_93] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x3E0B6DD8U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_94] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xEAC10933U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_95] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x18AA8A30U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_96] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x0BFA79C4U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_97] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xF991FAC7U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_98] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xA782C6E3U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_99] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x55E945E0U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_100] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x371C3EB5U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_101] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xC577BDB6U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_102] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xD6274E42U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_103] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x244CCD41U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_104] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xF086A9AAU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_105] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x02ED2AA9U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_106] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x11BDD95DU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_107] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xE3D65A5EU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_108] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xBDC5667AU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_109] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x4FAEE579U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_110] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x24BEA6C2U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_111] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xD6D525C1U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_112] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xC585D635U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_113] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x37EE5536U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_114] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xE32431DDU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_115] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x114FB2DEU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_116] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x021F412AU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_117] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xF074C229U,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_118] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0xAE67FE0DU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_119] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x5C0C7D0EU,
  },
  /* [BlockNvmTooLarge::VAR_NVM_VAR_120] = */
  {
    /* .type           = */ Atams::TYPE_UINT32,
    /* .externalAccess = */ Atams::ACCESS_WRITE,
    /* .NVMStorage     = */ Atams::ATAMS_TRUE,
    /* .nvmHash        = */ 0x10590E5BU,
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

  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_1, BlockNvmTooLarge::DEFAULT_NVM_VAR_1);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_2, BlockNvmTooLarge::DEFAULT_NVM_VAR_2);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_3, BlockNvmTooLarge::DEFAULT_NVM_VAR_3);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_4, BlockNvmTooLarge::DEFAULT_NVM_VAR_4);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_5, BlockNvmTooLarge::DEFAULT_NVM_VAR_5);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_6, BlockNvmTooLarge::DEFAULT_NVM_VAR_6);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_7, BlockNvmTooLarge::DEFAULT_NVM_VAR_7);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_8, BlockNvmTooLarge::DEFAULT_NVM_VAR_8);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_9, BlockNvmTooLarge::DEFAULT_NVM_VAR_9);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_10, BlockNvmTooLarge::DEFAULT_NVM_VAR_10);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_11, BlockNvmTooLarge::DEFAULT_NVM_VAR_11);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_12, BlockNvmTooLarge::DEFAULT_NVM_VAR_12);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_13, BlockNvmTooLarge::DEFAULT_NVM_VAR_13);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_14, BlockNvmTooLarge::DEFAULT_NVM_VAR_14);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_15, BlockNvmTooLarge::DEFAULT_NVM_VAR_15);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_16, BlockNvmTooLarge::DEFAULT_NVM_VAR_16);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_17, BlockNvmTooLarge::DEFAULT_NVM_VAR_17);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_18, BlockNvmTooLarge::DEFAULT_NVM_VAR_18);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_19, BlockNvmTooLarge::DEFAULT_NVM_VAR_19);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_20, BlockNvmTooLarge::DEFAULT_NVM_VAR_20);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_21, BlockNvmTooLarge::DEFAULT_NVM_VAR_21);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_22, BlockNvmTooLarge::DEFAULT_NVM_VAR_22);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_23, BlockNvmTooLarge::DEFAULT_NVM_VAR_23);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_24, BlockNvmTooLarge::DEFAULT_NVM_VAR_24);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_25, BlockNvmTooLarge::DEFAULT_NVM_VAR_25);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_26, BlockNvmTooLarge::DEFAULT_NVM_VAR_26);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_27, BlockNvmTooLarge::DEFAULT_NVM_VAR_27);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_28, BlockNvmTooLarge::DEFAULT_NVM_VAR_28);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_29, BlockNvmTooLarge::DEFAULT_NVM_VAR_29);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_30, BlockNvmTooLarge::DEFAULT_NVM_VAR_30);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_31, BlockNvmTooLarge::DEFAULT_NVM_VAR_31);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_32, BlockNvmTooLarge::DEFAULT_NVM_VAR_32);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_33, BlockNvmTooLarge::DEFAULT_NVM_VAR_33);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_34, BlockNvmTooLarge::DEFAULT_NVM_VAR_34);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_35, BlockNvmTooLarge::DEFAULT_NVM_VAR_35);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_36, BlockNvmTooLarge::DEFAULT_NVM_VAR_36);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_37, BlockNvmTooLarge::DEFAULT_NVM_VAR_37);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_38, BlockNvmTooLarge::DEFAULT_NVM_VAR_38);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_39, BlockNvmTooLarge::DEFAULT_NVM_VAR_39);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_40, BlockNvmTooLarge::DEFAULT_NVM_VAR_40);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_41, BlockNvmTooLarge::DEFAULT_NVM_VAR_41);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_42, BlockNvmTooLarge::DEFAULT_NVM_VAR_42);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_43, BlockNvmTooLarge::DEFAULT_NVM_VAR_43);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_44, BlockNvmTooLarge::DEFAULT_NVM_VAR_44);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_45, BlockNvmTooLarge::DEFAULT_NVM_VAR_45);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_46, BlockNvmTooLarge::DEFAULT_NVM_VAR_46);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_47, BlockNvmTooLarge::DEFAULT_NVM_VAR_47);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_48, BlockNvmTooLarge::DEFAULT_NVM_VAR_48);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_49, BlockNvmTooLarge::DEFAULT_NVM_VAR_49);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_50, BlockNvmTooLarge::DEFAULT_NVM_VAR_50);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_51, BlockNvmTooLarge::DEFAULT_NVM_VAR_51);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_52, BlockNvmTooLarge::DEFAULT_NVM_VAR_52);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_53, BlockNvmTooLarge::DEFAULT_NVM_VAR_53);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_54, BlockNvmTooLarge::DEFAULT_NVM_VAR_54);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_55, BlockNvmTooLarge::DEFAULT_NVM_VAR_55);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_56, BlockNvmTooLarge::DEFAULT_NVM_VAR_56);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_57, BlockNvmTooLarge::DEFAULT_NVM_VAR_57);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_58, BlockNvmTooLarge::DEFAULT_NVM_VAR_58);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_59, BlockNvmTooLarge::DEFAULT_NVM_VAR_59);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_60, BlockNvmTooLarge::DEFAULT_NVM_VAR_60);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_61, BlockNvmTooLarge::DEFAULT_NVM_VAR_61);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_62, BlockNvmTooLarge::DEFAULT_NVM_VAR_62);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_63, BlockNvmTooLarge::DEFAULT_NVM_VAR_63);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_64, BlockNvmTooLarge::DEFAULT_NVM_VAR_64);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_65, BlockNvmTooLarge::DEFAULT_NVM_VAR_65);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_66, BlockNvmTooLarge::DEFAULT_NVM_VAR_66);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_67, BlockNvmTooLarge::DEFAULT_NVM_VAR_67);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_68, BlockNvmTooLarge::DEFAULT_NVM_VAR_68);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_69, BlockNvmTooLarge::DEFAULT_NVM_VAR_69);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_70, BlockNvmTooLarge::DEFAULT_NVM_VAR_70);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_71, BlockNvmTooLarge::DEFAULT_NVM_VAR_71);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_72, BlockNvmTooLarge::DEFAULT_NVM_VAR_72);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_73, BlockNvmTooLarge::DEFAULT_NVM_VAR_73);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_74, BlockNvmTooLarge::DEFAULT_NVM_VAR_74);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_75, BlockNvmTooLarge::DEFAULT_NVM_VAR_75);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_76, BlockNvmTooLarge::DEFAULT_NVM_VAR_76);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_77, BlockNvmTooLarge::DEFAULT_NVM_VAR_77);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_78, BlockNvmTooLarge::DEFAULT_NVM_VAR_78);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_79, BlockNvmTooLarge::DEFAULT_NVM_VAR_79);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_80, BlockNvmTooLarge::DEFAULT_NVM_VAR_80);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_81, BlockNvmTooLarge::DEFAULT_NVM_VAR_81);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_82, BlockNvmTooLarge::DEFAULT_NVM_VAR_82);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_83, BlockNvmTooLarge::DEFAULT_NVM_VAR_83);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_84, BlockNvmTooLarge::DEFAULT_NVM_VAR_84);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_85, BlockNvmTooLarge::DEFAULT_NVM_VAR_85);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_86, BlockNvmTooLarge::DEFAULT_NVM_VAR_86);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_87, BlockNvmTooLarge::DEFAULT_NVM_VAR_87);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_88, BlockNvmTooLarge::DEFAULT_NVM_VAR_88);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_89, BlockNvmTooLarge::DEFAULT_NVM_VAR_89);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_90, BlockNvmTooLarge::DEFAULT_NVM_VAR_90);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_91, BlockNvmTooLarge::DEFAULT_NVM_VAR_91);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_92, BlockNvmTooLarge::DEFAULT_NVM_VAR_92);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_93, BlockNvmTooLarge::DEFAULT_NVM_VAR_93);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_94, BlockNvmTooLarge::DEFAULT_NVM_VAR_94);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_95, BlockNvmTooLarge::DEFAULT_NVM_VAR_95);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_96, BlockNvmTooLarge::DEFAULT_NVM_VAR_96);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_97, BlockNvmTooLarge::DEFAULT_NVM_VAR_97);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_98, BlockNvmTooLarge::DEFAULT_NVM_VAR_98);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_99, BlockNvmTooLarge::DEFAULT_NVM_VAR_99);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_100, BlockNvmTooLarge::DEFAULT_NVM_VAR_100);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_101, BlockNvmTooLarge::DEFAULT_NVM_VAR_101);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_102, BlockNvmTooLarge::DEFAULT_NVM_VAR_102);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_103, BlockNvmTooLarge::DEFAULT_NVM_VAR_103);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_104, BlockNvmTooLarge::DEFAULT_NVM_VAR_104);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_105, BlockNvmTooLarge::DEFAULT_NVM_VAR_105);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_106, BlockNvmTooLarge::DEFAULT_NVM_VAR_106);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_107, BlockNvmTooLarge::DEFAULT_NVM_VAR_107);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_108, BlockNvmTooLarge::DEFAULT_NVM_VAR_108);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_109, BlockNvmTooLarge::DEFAULT_NVM_VAR_109);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_110, BlockNvmTooLarge::DEFAULT_NVM_VAR_110);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_111, BlockNvmTooLarge::DEFAULT_NVM_VAR_111);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_112, BlockNvmTooLarge::DEFAULT_NVM_VAR_112);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_113, BlockNvmTooLarge::DEFAULT_NVM_VAR_113);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_114, BlockNvmTooLarge::DEFAULT_NVM_VAR_114);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_115, BlockNvmTooLarge::DEFAULT_NVM_VAR_115);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_116, BlockNvmTooLarge::DEFAULT_NVM_VAR_116);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_117, BlockNvmTooLarge::DEFAULT_NVM_VAR_117);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_118, BlockNvmTooLarge::DEFAULT_NVM_VAR_118);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_119, BlockNvmTooLarge::DEFAULT_NVM_VAR_119);
  if (!error) error = Atams::setVar(BlockNvmTooLarge::VAR_NVM_VAR_120, BlockNvmTooLarge::DEFAULT_NVM_VAR_120);  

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
    /* .genInfo     = */ MapTestNvmTooLarge::s_genInfo,
    /* .varInfoList = */ MapTestNvmTooLarge::s_varInfoList
  },
  /* genNvmChecksum   = */ MapTestNvmTooLarge::GEN_NVM_CHECKSUM,
  /* initGenInfo      = */ MapTestNvmTooLarge::initGenInfo,
  /* initUserDefaults = */ MapTestNvmTooLarge::initUserDefaults,
};

static_assert(nodeMemoryMap.sharedMap.varInfoListLength == nodeMemoryMap.sharedMap.genInfo.noOfVars,
              "Var info list length does not match genInfo.noOfVars - regenerate this map");
static_assert(nodeMemoryMap.sharedMap.varInfoListLength <= NodePlatform::NODE_NUMBER_OF_VARS,
              "Memory Map exceeds NodePlatform::NODE_NUMBER_OF_VARS var storage");

} } /* End Namespace - Atams::MapTestNvmTooLarge */

/**
  * @}End of File
  */
