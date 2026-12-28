/**
  ******************************************************************************
  * @file    NVMUnitHandler.cpp
  *
  * @author  D. Baines
  *
  * @brief   Implementation of the NVMUnitHandler fixed-unit NVM access handler.
  *
  * @details Implements the NVMUnitHandler class. Buffers sequential byte writes into
  *          fixed-size units and flushes them to non-volatile memory via the platform
  *          writeToNVM function. A rolling CRC is maintained over all written bytes
  *          to enable write integrity verification.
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

#include "NVMUnitHandler.hpp"

#include "../../Shared/Utilities/AtamsUtilities.hpp"

#ifndef ATAMS_NODE_APP_CORE

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams {

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

Atams::Error_t NVMUnitHandler::eraseNVM(void)
{
  unitStartIndex_ = 0U;
  unitIndex_      = 0U;

  Atams::beginRollingCRC(nvmChecksum_);

  return (NodePlatform::eraseNVM() ? Atams::ERROR_NONE : Atams::ERROR_PLATFORM);
}

Atams::Error_t NVMUnitHandler::writeToNVM(const uint32_t writeIndex, const uint8_t * const inputPtr, const uint32_t length)
{
  if (writeIndex != (unitStartIndex_ + unitIndex_))
  {
    return (Atams::ERROR_NVM_WRITE_ORDER); /* Early Return */
  }

  for (uint32_t byteIndex {0U}; byteIndex < length; byteIndex++)
  {
    unitBuffer_[unitIndex_] = inputPtr[byteIndex];

    Atams::updateRollingCRC(nvmChecksum_, inputPtr[byteIndex]);

    unitIndex_++;

    if (unitIndex_ >= NodePlatform::NVM_UNIT_SIZE)
    {

      if (NodePlatform::writeToNVM(unitStartIndex_, unitBuffer_) == false)
      {
        return (Atams::ERROR_PLATFORM); /* Early Return */
      }

      unitStartIndex_ += NodePlatform::NVM_UNIT_SIZE;
      unitIndex_ = 0U;
    }
  }

  return (Atams::ERROR_NONE);
}

Atams::Error_t NVMUnitHandler::readFromNVM(const uint32_t readIndex, uint8_t * const outputPtr, const uint32_t length)
{
  return (NodePlatform::readFromNVM(readIndex, outputPtr, length) ? Atams::ERROR_NONE : Atams::ERROR_PLATFORM);
}

Atams::Error_t NVMUnitHandler::flushPendingUnit(void)
{
  if (unitIndex_ == 0U)
  {
    return (Atams::ERROR_NONE); /* Early Return */
  }

  while (unitIndex_ < NodePlatform::NVM_UNIT_SIZE)
  {
    unitBuffer_[unitIndex_] = 0U;
    unitIndex_++;
  }

  if (NodePlatform::writeToNVM(unitStartIndex_, unitBuffer_) == false)
  {
    return (Atams::ERROR_PLATFORM); /* Early Return */
  }

  unitStartIndex_ += NodePlatform::NVM_UNIT_SIZE;
  unitIndex_ = 0U;

  return (Atams::ERROR_NONE);
}

uint32_t NVMUnitHandler::getNVMChecksum(void) const
{
  return (Atams::getRollingCRC(nvmChecksum_));
}


} /* End Namespace - Atams */

#endif /* ATAMS_NODE_APP_CORE */


/**
  * @}End of File
  */
