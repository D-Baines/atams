/**
  ******************************************************************************
  * @file    CommsPlatform.cpp
  *
  * @author  D. Baines
  *
  * @brief   Platform implementation for the Atams Node Communications Core.
  *
  * @details Implements the platform abstraction layer (PAL) for the Atams Node
  *          Communications Core. Provides all required platform functions covering
  *          system time, variable storage locking, comms peripheral management,
  *          circular buffer locking, non-volatile memory access, and system control.
  *          Function definitions are left empty for the user to populate with their
  *          platform-specific implementation.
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
/* LIBRARY INCLUDES                                                                  */
/*************************************************************************************/

#include "CommsPlatform.hpp"

/*************************************************************************************/
/* USER INCLUDES                                                                     */
/*************************************************************************************/

#ifndef ATAMS_NODE_APP_CORE

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams { namespace NodePlatform {

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/


/*************************************************************************************/
/* PRIVATE TYPEDEFS                                                                  */
/*************************************************************************************/


/*************************************************************************************/
/* PRIVATE VARIABLES                                                                 */
/*************************************************************************************/


/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/


/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief  Get system time in milliseconds since startup.
 *
 * @return System time in milliseconds since startup.
 *
 * @note   ATAMS PLATFORM REQUIREMENT - ALL
 */
uint32_t getMillis(void)
{
  return (0U);
}

/**
 * @brief   Acquire the lock protecting the Node variable storage from invalid concurrent access.
 *
 * @details This function will be called before Node variable storage access. The variable storage
 *          may be accessed from multiple threads or cores depending on the user's platform. The user
 *          must ensure that the lock is held until NodePlatform::releaseVarStorageLock() is called.
 *
 *          For multi-threaded platforms, the user should use a mutex or similar mechanism. For dual-core
 *          platforms, the user should use a hardware semaphore or similar mechanism. A combination of both
 *          may be required for multi-threaded, dual-core platforms.
 *
 *          The lock need not be recursive, as the library never acquires it twice. Implementations that
 *          disable or mask interrupts must save the previous mask state on acquire and restore it on release,
 *          rather than unconditionally re-enabling. The saved state can be stored in a static variable.
 *
 * @return  None
 *
 * @note    ATAMS PLATFORM REQUIREMENT - MULTI-THREADED
 *          ATAMS PLATFORM REQUIREMENT - DUAL-CORE
 */
void acquireVarStorageLock(void)
{

}

/**
 * @brief   Release the lock protecting the Node variable storage from invalid concurrent access.
 *
 * @details This function will be called after Node variable storage access. The user must
 *          release or unlock the mechanism locked in NodePlatform::acquireVarStorageLock().
 *
 * @return  None
 *
 * @note    ATAMS PLATFORM REQUIREMENT - MULTI-THREADED
 *          ATAMS PLATFORM REQUIREMENT - DUAL-CORE
 */
void releaseVarStorageLock(void)
{

}

/**
 * @brief   Start communications on all peripherals and register the receive callback function.
 *
 * @details Event driven comms start reception here, while polling comms may receive in
 *          @c NodePlatform::update() instead, passing bytes to the registered callback.
 *          Nothing needs to be started for transmission: each transmit is started by
 *          @c NodePlatform::transmitBuffer().
 *
 * @return  Communications start status.
 *          true:  Peripheral communications started successfully.
 *          false: Peripheral fault occurred when attempting to start communications.
 *
 * @param   receiveCallback Function pointer to the function to be called when new bytes
 *                          are ready to be passed to Atams.
 * @param   bitrateOption   User defined bitrate option to start all peripherals with. Every option must
 *                          give a valid bitrate, so unused options should use the same bitrate as
 *                          @c BITRATE_OPTION_0, the default. A new option set by a Hub is only passed
 *                          here once the Node is next initialised.
 *
 * @see     CommsPlatform.hpp -> PUBLIC TYPEDEFS -> CommsReceiveCallback_t
 *
 * @note    ATAMS PLATFORM REQUIREMENT - ALL
 */
bool startComms(CommsReceiveCallback_t receiveCallback, const Atams::BitrateOption_t bitrateOption)
{
  static_cast<void>(receiveCallback);
  static_cast<void>(bitrateOption);

  return (false);
}

/**
 * @brief  Stop communications on all peripherals.
 *
 * @details Also called at the start of Node initialisation, before communications have been
 *          started, so it must be safe to call when communications are not active.
 *
 * @return None
 *
 * @note   ATAMS PLATFORM REQUIREMENT - EVENT DRIVEN COMMS
 */
void stopComms(void)
{

}

/**
 * @brief   User update function called at regular intervals from Atams::updateCommsPolling()
 *          and Atams::updateCommsBlocking() once the Node is initialised.
 *
 * @details Users can use this function to poll communications peripherals, check for
 *          peripheral errors, and/or restart peripheral reception if required.
 *          A transmission that never completes must be recovered here, so that
 *          @c transmitReady() returns true again.
 *
 * @return  None
 *
 * @note    ATAMS PLATFORM REQUIREMENT - ALL
 */
void update(void)
{

}

/**
 * @brief  Check if the specified communications peripheral is ready to transmit new bytes.
 *
 * @details Atams only writes to the buffer passed to the last NodePlatform::transmitBuffer() call
 *          once this function returns true, so it must return false until that buffer is no longer
 *          in use by the peripheral. Atams drops a response rather than waiting while this is false.
 *          A peripheral that never becomes ready must be recovered in @c update().
 *
 * @param  peripheralID The ID of the communications peripheral to check.
 *
 * @return Transmission readiness.
 *         true:  Peripheral ready to accept new bytes for transmission.
 *         false: Peripheral not ready to accept new bytes for transmission.
 *
 * @note   ATAMS PLATFORM REQUIREMENT - ALL
 */
bool transmitReady(const CommsPeripheralID_t peripheralID)
{
  static_cast<void>(peripheralID);

  return (false);
}

/**
 * @brief   Transmit a buffer of bytes via the specified communications peripheral.
 *
 * @details Users can choose to implement this function as a blocking or non-blocking.
 *          If implemented as non-blocking for event-driven comms, the function must ensure that
 *          the transmission is started before returning true. If implemented as blocking for polling
 *          comms, the function must ensure that all bytes are transmitted before returning true.
 *
 * @param   peripheralID The ID of the communications peripheral to use for transmission.
 * @param   nodeID       This Node's ID. It is recommended to use this as the CAN ID when using CAN FD or
 *                       CAN XL. Other hardware can ignore it, as the packet already contains the Node ID.
 * @param   buffer       Pointer to the buffer holding the bytes to be transmitted.
 * @param   length       Number of bytes to be transmitted.
 *
 * @return  Transmission status.
 *          true:  Transmission successfully started or all bytes successfully transmitted.
 *          false: Transmission error occurred.
 *
 * @note    ATAMS PLATFORM REQUIREMENT - ALL
 */
bool transmitBuffer(const CommsPeripheralID_t peripheralID, const uint8_t nodeID, uint8_t * buffer, const uint16_t length)
{
  static_cast<void>(peripheralID);
  static_cast<void>(nodeID);
  static_cast<void>(buffer);
  static_cast<void>(length);

  return (false);
}

/**
 * @brief   Acquire the lock protecting the circular buffer from concurrent access.
 *
 * @details This function will be called before Atams circular buffer access. The circular buffers
 *          are accessed from the Atams comms update functions and from the CommsReceiveCallback_t function
 *          passed to NodePlatform::startComms. The user must ensure that the lock is held until
 *          NodePlatform::releaseCommsBufferLock() is called. If the CommsReceiveCallback_t function is called
 *          from an interrupt, the user should disable the interrupt associated with the provided
 *          comms peripheral ID in this function.
 *
 *          The lock need not be recursive, as the library never acquires it twice. Implementations that
 *          disable or mask interrupts must save the previous mask state on acquire and restore it on release,
 *          rather than unconditionally re-enabling. The saved state can be stored in a static variable for
 *          each comms peripheral ID.
 *
 * @param   peripheralToLock The ID of the communications peripheral to lock.
 *
 * @return  None
 *
 * @note    ATAMS PLATFORM REQUIREMENT - EVENT DRIVEN COMMS
 */
void acquireCommsBufferLock(const CommsPeripheralID_t peripheralToLock)
{
  static_cast<void>(peripheralToLock);
}

/**
 * @brief   Release the lock protecting the circular buffer from concurrent access.
 *
 * @details This function will be called after Atams circular buffer access. The circular buffers
 *          are accessed from the Atams comms update functions and from the CommsReceiveCallback_t function
 *          passed to NodePlatform::startComms. If an interrupt was disabled in
 *          NodePlatform::acquireCommsBufferLock(), the user should re-enable the same interrupt here.
 *
 * @param   peripheralToUnlock The ID of the communications peripheral to unlock.
 *
 * @return  None
 *
 * @note    ATAMS PLATFORM REQUIREMENT - EVENT DRIVEN COMMS
 */
void releaseCommsBufferLock(const CommsPeripheralID_t peripheralToUnlock)
{
  static_cast<void>(peripheralToUnlock);
}

/**
 * @brief   Block the calling thread using a semaphore or similar mechanism.
 *
 * @details If Atams::updateCommsBlocking() is used, this function will be called to
 *          block the update thread while waiting to receive new bytes. A timeout is required
 *          to ensure that the Atams communications watchdog can safely detect a communications
 *          dropout.
 *
 * @param   timeoutInMilliseconds Maximum time to wait while attempting to acquire.
 *
 * @return  None
 *
 * @note    ATAMS PLATFORM REQUIREMENT - MULTI-THREAD + EVENT DRIVEN COMMS
 */
void acquireWaitOnReceiveSempahore(const uint32_t timeoutInMilliseconds)
{
  static_cast<void>(timeoutInMilliseconds);
}

/**
 * @brief   Wake up the thread blocked in NodePlatform::acquireWaitOnReceiveSempahore().
 *
 * @details If Atams::updateCommsBlocking() is used, this function will be called to
 *          wake up the thread on reception of new bytes.
 *
 * @return  None
 *
 * @note    ATAMS PLATFORM REQUIREMENT - MULTI-THREAD + EVENT DRIVEN COMMS
 */
void releaseWaitOnReceiveSemaphore(void)
{

}

/**
 * @brief   Erase the full non-volatile memory space dedicated to Atams.
 *
 * @details Must erase at least the number of bytes equal to NodePlatform::NVM_STORAGE_SIZE.
 *
 * @see     CommsPlatform.hpp -> PUBLIC CONSTANTS -> NVM_STORAGE_SIZE
 *
 * @return  Erase completion status.
 *          true:  Erase completed successfully.
 *          false: Erase failure.
 *
 * @note    ATAMS PLATFORM REQUIREMENT - ALL
 */
bool eraseNVM(void)
{
  return (false);
}

/**
 * @brief  Copy bytes from non-volatile memory into a provided buffer.
 *
 * @param  readIndex  The index into the non-volatile memory from which to start reading.
 * @param  outputPtr  Pointer to the buffer the bytes will be copied into.
 * @param  readLength Number of bytes to copy to the buffer from non-volatile memory.
 *
 * @return Read status.
 *         true:  Read completed successfully.
 *         false: Read failure.
 *
 * @note   ATAMS PLATFORM REQUIREMENT - ALL
 */
bool readFromNVM(const uint32_t readIndex, uint8_t * outputPtr, const uint32_t readLength)
{
  static_cast<void>(readIndex);
  static_cast<void>(outputPtr);
  static_cast<void>(readLength);

  return (false);
}

/**
 *  @brief   Write a unit of data to non-volatile memory.
 *
 *  @details Some platforms can only write to non-volatile memory in fixed size units.
 *           The size of a unit is defined by NodePlatform::NVM_UNIT_SIZE. The user should set
 *           this to an appropriate value for their platform. The provided data buffer will
 *           always be of size NodePlatform::NVM_UNIT_SIZE.
 *
 *  @param  writeIndex Index into non-volatile memory at which to write the provided data.
 *  @param  nvmUnit    Reference to an array of size NodePlatform::NVM_UNIT_SIZE holding the data to write.
 *
 *  @return Write status.
 *          true:  Write completed successfully.
 *          false: Write failure.
 *
 *  @see    CommsPlatform.hpp -> PUBLIC CONSTANTS -> NVM_UNIT_SIZE
 *
 *  @note   ATAMS PLATFORM REQUIREMENT - ALL
 */
bool writeToNVM(const uint32_t writeIndex, const uint8_t (&nvmUnit)[NodePlatform::NVM_UNIT_SIZE])
{
  static_cast<void>(writeIndex);
  static_cast<void>(nvmUnit);

  return (false);
}

/**
 * @brief   Accept or reject entry to the Node configuration state.
 *
 * @details In the configuration state, the Hub can trigger blocking storage processes or trigger resets
 *          on the Node device. If the Node application code is not in a safe state to accept blocking
 *          processes, the function should return false. If the Node application state is in a safe state,
 *          the function should return true. The Node application should remain in a safe state until
 *          exitConfigurationState is called.
 *
 * @return  Configuration entry decision.
 *          true:  Configuration entry accepted - safe to call blocking storage functions or reset system.
 *          false: Configuration entry declined - not safe to call blocking storage functions or reset system.
 *
 * @warning Do not allow configuration entry if it is not safe to call blocking functions or it is not safe
 *          to reset the system. Flash writes in storage functions may block the CPU completely.
 *
 * @warning Ensure the safe state is maintained until exitConfigurationState has been called.
 *
 * @note    ATAMS PLATFORM REQUIREMENT - ALL
 */
bool enterConfigurationState(void)
{
  return (false);
}

/**
 * @brief   Notifies the user that the configuration state has been exited.
 *
 * @details In the configuration state, the Hub can trigger blocking storage processes or trigger resets
 *          on the Node device. Once this function is called, Atams will not trigger any of these processes
 *          again without calling enterConfigurationState().
 *
 * @return  None
 *
 * @note    ATAMS PLATFORM REQUIREMENT - ALL
 */
void exitConfigurationState(void)
{

}

/**
 * @brief   Reset the system.
 *
 * @details Function will be called when an Atams Hub device requests a node reset.
 *          The system must restart immediately, as at power-on, and this function must
 *          not return. A Node that must not be reset should refuse configuration state
 *          entry instead. If this function returns, the Node stays in configuration state
 *          and the Hub's reset process ends with Atams::ERROR_NODE_RESET_FAILED.
 *
 * @note    ATAMS PLATFORM REQUIREMENT - ALL
 */
void resetNode(void)
{

}

} } /* End Namespace - Atams::NodePlatform */

#endif /* ATAMS_NODE_APP_CORE */


/**
  * @}End of File
  */
