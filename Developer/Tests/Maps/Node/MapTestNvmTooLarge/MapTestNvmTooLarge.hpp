/**
  ******************************************************************************
  * @file    MemoryMapTestNvmTooLarge.hpp
  *
  * @author  D. Baines
  *
  * @brief   Auto-generated file containing typedefs, constants, and function
  *          declarations for an Atams Memory Map with name: TestNvmTooLarge.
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

/* Pragma to prevent recursive inclusion --------------------------------------------*/
#pragma once

/*************************************************************************************/
/* INCLUDES                                                                          */
/*************************************************************************************/

#include <stdint.h>

#include "Atams/Node/Developer/NodeTypedefs.hpp"
#include "Atams/Shared/Maps/BlockUniversal.hpp"
#include "BlockNvmTooLarge.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams { namespace MapTestNvmTooLarge {

/*************************************************************************************/
/* PUBLIC CONSTANTS                                                                  */
/*************************************************************************************/

/* Bytes of NVM data this map stores. NodePlatform::NVM_STORAGE_SIZE must be at least
   REQUIRED_NVM_SIZE + NodePlatform::NVM_UNIT_SIZE (the last NVM unit is padded). */
inline constexpr uint32_t REQUIRED_NVM_SIZE {1118U};

/* Autogen's own mirrored size constants (used to compute REQUIRED_NVM_SIZE above) must match
 * the Atams library this map is being compiled against - if these fail, regenerate this map
 * against the current Atams library. */
static_assert(9U == Atams::NVM_HEADER_SIZE,           "Autogen NVM_HEADER_SIZE mirror out of sync with Atams::NVM_HEADER_SIZE");
static_assert(8U == Atams::NVM_FOOTER_SIZE,           "Autogen NVM_FOOTER_SIZE mirror out of sync with Atams::NVM_FOOTER_SIZE");
static_assert(5U == Atams::NVM_VAR_ENTRY_HEADER_SIZE, "Autogen NVM_VAR_ENTRY_HEADER_SIZE mirror out of sync with Atams::NVM_VAR_ENTRY_HEADER_SIZE");

/*************************************************************************************/
/* CONST EXTERNS                                                                     */
/*************************************************************************************/

extern const MemoryMap_t nodeMemoryMap;


} } /* End Namespace - Atams::MapTestNvmTooLarge */

/**
  * @}End of File
  */
