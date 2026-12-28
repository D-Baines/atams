/**
  ******************************************************************************
  * @file    HubPlatform.cpp
  *
  * @author  D. Baines
  *
  * @brief   Platform abstraction layer (PAL) implementation for the Atams Hub.
  *
  * @details Provides empty implementations of the PAL functions required by the
  *          Atams Hub. Users must complete these functions with their own
  *          platform-specific code to provide serial communications and locking
  *          for their target environment. Refer to the @note tags on each
  *          function for platform requirement classifications.
  *
  *          The 'BusPeripheral - USER PRIVATE FUNCTION DEFINITIONS' section
  *          can be used to define implementations for any user declared
  *          BusPeripheral functions.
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

#include "HubPlatform.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams { namespace HubPlatform {

/*************************************************************************************/
/* BusPeripheral - REQUIRED PUBLIC FUNCTION DEFINITIONS                              */
/*************************************************************************************/

/** @brief Constructor. */
BusPeripheral::BusPeripheral(UserData_t userData) :
userData_(userData)
{
  static_cast<void>(userData_);
}

/** @brief   Start communications on the user comms peripheral.
 *
 *  @details This function is called from the Atams::Bus class at the start of every Bus process: bus init,
 *           config update, and each update cycle (all-node and single-node). Reception should continue,
 *           delivering received bytes via @c rxCallback(), until @c stopComms() is called.
 *           Event driven comms start reception here, while polling comms may receive in @c update()
 *           instead. Nothing needs to be started for transmission: each transmit is started by @c transmit().
 *
 *           Atams will not call this function again until @c stopComms() has been called.
 *
 *  @return  True if communications were started successfully, false otherwise.
 *
 *  @note    ATAMS PLATFORM REQUIREMENT - EVENT DRIVEN COMMS
 */
bool BusPeripheral::startComms(void)
{
  return (false);
}

/** @brief   Stop communications on the user comms peripheral.
 *
 *  @details This function is called from the Atams::Bus class when a Bus process ends, or fails to begin
 *           after communications were started. It must stop reception and any transmission in progress,
 *           so that @c transmitReady() returns true.
 *
 *           This function may be called while communications are already stopped. The user implementation
 *           must handle this case and do nothing.
 *
 *  @note    ATAMS PLATFORM REQUIREMENT - EVENT DRIVEN COMMS
 */
void BusPeripheral::stopComms(void)
{

}

/** @brief   Transmit bytes using the user comms peripheral.
 *
 *  @details This function is called from the Atams::Bus class during a bus update cycle.
 *           Regardless of whether the implementation is synchronous (blocking) or
 *           asynchronous (interrupt / DMA / async), @c txCallback() must be called exactly
 *           once when the transmission completes. For a blocking implementation, call
 *           @c txCallback() at the end of this function before returning. For an
 *           asynchronous implementation, call @c txCallback() from the transmit-complete
 *           interrupt, DMA callback, or async handler.
 *
 *           Atams only calls this function when @c transmitReady() returns true, so it need not
 *           check for a transmission in progress. This function must make @c transmitReady()
 *           return false until the peripheral has finished with @p buffer.
 *
 *  @param   buffer Pointer to the data buffer to transmit.
 *
 *  @param   length Length of the data buffer to transmit.
 *
 *  @return  Transmission status.
 *           true:  Transmission successfully started or all bytes successfully transmitted.
 *           false: Transmission error occurred. @c txCallback() must NOT be called on failure,
 *                  and @c transmitReady() must return true.
 *
 *  @note    ATAMS PLATFORM REQUIREMENT - ALL
 */
bool BusPeripheral::transmit(uint8_t *buffer, const uint16_t length)
{
  static_cast<void>(buffer);
  static_cast<void>(length);

  return (false);
}

/** @brief   Check whether the user comms peripheral can accept a new transmission.
 *
 *  @details Return false from the start of each @c transmit() call until the transmission
 *           completes, fails, or is cancelled. Atams waits for transmitReady to return
 *           true before sending the next packet, for up to @c BUS_TRANSMIT_TIMEOUT, then 
 *           ends the update cycle with @c Atams::ERROR_PLATFORM.
 *
 *  @return  Transmission readiness.
 *           true:  Peripheral ready to accept new bytes for transmission.
 *           false: Peripheral not ready to accept new bytes for transmission.
 *
 *  @note    ATAMS PLATFORM REQUIREMENT - ALL
 */
bool BusPeripheral::transmitReady(void)
{
  return (false);
}

/**
 * @brief   User update function called at regular intervals during every Bus process
 *
 * @details Users can use this function to poll communications peripherals, check for
 *          peripheral errors, and/or restart peripheral reception if required.
 *
 *  @note    ATAMS PLATFORM REQUIREMENT - POLLING COMMS
 */
void BusPeripheral::update(void)
{

}

/*************************************************************************************/
/* BusPeripheral - USER PRIVATE FUNCTION DEFINITIONS                                 */
/*************************************************************************************/



/*************************************************************************************/
/* MemoryLock - REQUIRED PUBLIC FUNCTION DEFINITIONS                                 */
/*************************************************************************************/

/**
 *  @brief Acquire the memory lock.
 *
 *  @note  ATAMS PLATFORM REQUIREMENT - MULTI-THREADED
 */
void MemoryLock::acquireLock(void)
{

}

/**
 *  @brief Release the memory lock.
 *
 *  @note  ATAMS PLATFORM REQUIREMENT - MULTI-THREADED
 */
void MemoryLock::releaseLock(void)
{

}

/*************************************************************************************/
/* CommsLock - REQUIRED PUBLIC FUNCTION DEFINITIONS                                  */
/*************************************************************************************/

/**
 *  @brief Acquire the comms lock.
 *
 *  @note  ATAMS PLATFORM REQUIREMENT - EVENT DRIVEN COMMS
 */
void CommsLock::acquireLock(void)
{

}

/**
 *  @brief Release the comms lock.
 *
 *  @note  ATAMS PLATFORM REQUIREMENT - EVENT DRIVEN COMMS
 */
void CommsLock::releaseLock(void)
{

}

/*************************************************************************************/
/* BinarySemaphore - REQUIRED PUBLIC FUNCTION DEFINITIONS                            */
/*************************************************************************************/

/**
 * @brief Block the calling thread until the semaphore is released or the timeout expires.
 *
 * @note  ATAMS PLATFORM REQUIREMENT - BLOCKING COMMS
 */
void BinarySemaphore::waitWithTimeout(uint32_t timeoutMilliseconds)
{
  static_cast<void>(timeoutMilliseconds);
}

/**
 * @brief Release the semaphore, unblocking any thread waiting in wait or waitWithTimeout.
 *
 * @note  ATAMS PLATFORM REQUIREMENT - BLOCKING COMMS
 */
void BinarySemaphore::release(void)
{

}

} } /* End Namespace - Atams::HubPlatform */

/**
  * @}End of File
  */
