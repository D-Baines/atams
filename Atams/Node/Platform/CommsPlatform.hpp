/**
  ******************************************************************************
  * @file    CommsPlatform.hpp
  *
  * @author  D. Baines
  *
  * @brief   Platform interface declarations for the Atams Node Comms Core.
  *
  * @details Defines the platform abstraction layer (PAL) for the Atams Node
  *          Comms Core. Contains the constants, types, and function
  *          declarations that must be implemented by the user to port the Atams
  *          Node library to a specific hardware platform. The interface covers
  *          communications peripheral management, concurrency primitives,
  *          non-volatile memory access, and system control.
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
#include "SharedPlatform.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams { namespace NodePlatform {

/*************************************************************************************/
/* PUBLIC CONSTANTS                                                                  */
/*************************************************************************************/

/**
 * @brief The maximum packet size across all of the Node's communications peripherals.
 *
 * @details Used to set the size of static request and response buffers.
 *
 */
constexpr uint16_t MAX_BUS_PACKET_SIZE {Atams::MINIMUM_MAXIMUM_BUS_PACKET_SIZE};

/**
 * @brief The circular buffer size used for receiving Atams packets.
 *        Must hold MAX_BUS_PACKET_SIZE plus all bytes that can arrive between two Node updates
 *        (bus bytes per second x longest update gap). A few KB suits most applications.
 */
constexpr uint16_t CIRCULAR_BUFFER_SIZE {1024U};

/**
 * @brief   The size of each NVM write unit in bytes.
 *
 * @details This value defines the size of each write operation to non-volatile memory.
 *          Some platforms can only write to non-volatile memory in fixed size units.
 *          The user should set this to an appropriate value for their platform.
 *          The provided data buffer in @ref NodePlatform::writeToNVM will always be of
 *          size NodePlatform::NVM_UNIT_SIZE.
 */
constexpr uint32_t NVM_UNIT_SIZE {32U};

/**
 * @brief The size of non-volatile memory (NVM) reserved for Atams use.
 *
 * @details Two ways to set this, depending on the platform:
 *
 *          - Exact size: Atams::Map<YourMapName>::REQUIRED_NVM_SIZE + NodePlatform::NVM_UNIT_SIZE,
 *            once a Memory Map has been generated. REQUIRED_NVM_SIZE is the exact minimum for
 *            the Memory Map's NVM-stored variable. NVM_UNIT_SIZE must be added to allow for
 *            write-unit headroom.
 *
 *          - Platform maximum: the full NVM region available on the platform (e.g. a whole
 *            flash erase sector, if that's the platform's allocation granularity). Does not
 *            depend on a specific generated Memory Map, so it can be set before one exists. If
 *            the Memory Map ever needs more space than is available, initSingleCore()/
 *            initCommsCore() will report this safely through their nvmError output parameter
 *            (Atams::ERROR_NVM_PLATFORM_SIZE).
 */
constexpr uint32_t NVM_STORAGE_SIZE {1024U};

/*************************************************************************************/
/* PUBLIC TYPEDEFS                                                                   */
/*************************************************************************************/

/**
 * @brief   Identifiers for the Node devices communication peripherals.
 *
 * @details Used to identify which communication peripheral is being referenced
 *          on multi-peripheral devices. Users should fill in this enum list
 *          if multiple comms peripherals are used, or leave it as is on Nodes
 *          with only one peripheral.
 */
enum CommsPeripheralID_t : uint8_t
{
  COMMS_DEFAULT = 0U,

  NUMBER_OF_COMMS_PERIPHERALS
};

/**
 * @brief   Callback function pointer typedef for received bytes.
 *
 * @param   peripheralID   The ID of the communications peripheral on which data was received.
 *                         Corresponds to the @ref NodePlatform::CommsPeripheralID_t enum.
 *
 * @param   rxBufferPtr    Pointer to the received data buffer.
 *
 * @param   rxBufferLength Length of the received data buffer.
 *
 * @details The user must call this function when new bytes have been received.
 *          Bytes will be copied from rxBufferPtr into an Atams circular buffer.
 *
 */
typedef void (*CommsReceiveCallback_t)(const CommsPeripheralID_t peripheralID,
                                       const uint8_t * const     rxBufferPtr,
                                       const uint16_t            rxBufferLength);

/*************************************************************************************/
/* PUBLIC FUNCTION DECLARATIONS                                                      */
/*************************************************************************************/

uint32_t getMillis(void);

void acquireVarStorageLock(void);

void releaseVarStorageLock(void);

bool startComms(CommsReceiveCallback_t receiveCallback, const Atams::BitrateOption_t bitrateOption);

void stopComms(void);

void update(void);

bool transmitReady(const CommsPeripheralID_t peripheralID);

bool transmitBuffer(const CommsPeripheralID_t peripheralID, const uint8_t nodeID, uint8_t * bufferPtr, const uint16_t length);

void acquireCommsBufferLock(const CommsPeripheralID_t peripheralToLock);

void releaseCommsBufferLock(const CommsPeripheralID_t peripheralToUnlock);

void acquireWaitOnReceiveSempahore(const uint32_t timeoutInMilliseconds);

void releaseWaitOnReceiveSemaphore(void);

bool eraseNVM(void);

bool readFromNVM(const uint32_t readIndex, uint8_t * outputPtr, const uint32_t readLength);

bool writeToNVM(const uint32_t writeIndex, const uint8_t (&nvmUnit)[NodePlatform::NVM_UNIT_SIZE]);

bool enterConfigurationState(void);

void exitConfigurationState(void);

void resetNode(void);


} } /* End Namespace - Atams::NodePlatform */


/**
  * @}End of File
  */
