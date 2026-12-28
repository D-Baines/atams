/**
  ******************************************************************************
  * @file    BlockNvmTest.hpp
  *
  * @author  D. Baines
  *
  * @brief   Auto-generated file containing typedefs, constants, and function
  *          declarations for an Atams Data Block with name: NvmTest.
  *          The Data Block is part of an Atams Memory Map with name: TestMigrated.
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

#include "Atams/Shared/AtamsTypedefs.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams { namespace MapTestMigrated { namespace BlockNvmTest {

/*************************************************************************************/
/* PUBLIC CONSTANTS                                                                  */
/*************************************************************************************/

/*------------------------ Data Block Info -------------------------*/

inline constexpr uint16_t NUMBER_OF_VARS {3U};

/*-------------------------- Var ID List ---------------------------*/

inline constexpr VarID_t VAR_NVM_VAR_CONSTANT      {28U};
inline constexpr VarID_t VAR_NVM_VAR_NAME_CHANGE_2 {29U};
inline constexpr VarID_t VAR_NVM_VAR_TYPE_CHANGE   {30U};

/*------------------------- Defaults List --------------------------*/

inline constexpr uint8_t  DEFAULT_NVM_VAR_CONSTANT      {4U};
inline constexpr uint16_t DEFAULT_NVM_VAR_NAME_CHANGE_2 {5U};
inline constexpr float    DEFAULT_NVM_VAR_TYPE_CHANGE   {6.0F};


} } } /* End Namespace - Atams::MapTestMigrated::BlockNvmTest */

/**
  * @}End of File
  */
