/**
  ******************************************************************************
  * @file    CommsPlatform.hpp
  *
  * @author  D. Baines
  *
  * @brief   Harness Platform layer for the Atams Node Comms Core.
  *
  * @details Connects the Node to an AtamsTestHarness::Router device. Bytes pass through
  *          untouched. NVM is a RAM array that behaves like MCU flash. All state is file
  *          scope, so the test runner calls resetForNextTest() before every test.
  *
  *          Built into each Node library copy, so it ends up in that copy's namespace.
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

/* Pragma to prevent recursive inclusion --------------------------------------------*/
#pragma once

/*************************************************************************************/
/* INCLUDES                                                                          */
/*************************************************************************************/

#include <stdint.h>

#include "Atams/Shared/AtamsTypedefs.hpp"
#include "SharedPlatform.hpp"

#include "Harness/Router.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams { namespace NodePlatform {

/*************************************************************************************/
/* PUBLIC CONSTANTS                                                                  */
/*************************************************************************************/

/* Each renamed Node copy sets its own size from the Tests CMakeLists.txt. The default is the
   plain copy's size, which the test executable also sees when it includes these headers. */
#ifndef ATAMS_TESTS_NODE_MAX_BUS_PACKET_SIZE
/* Between the protocol minimum (64) and the harness Hub's size (128), so tests can tell which limit applies */
#define ATAMS_TESTS_NODE_MAX_BUS_PACKET_SIZE 96U
#endif

/** @brief This Node copy's packet size */
constexpr uint16_t MAX_BUS_PACKET_SIZE {ATAMS_TESTS_NODE_MAX_BUS_PACKET_SIZE};

/** @brief Holds one full Sync cycle of bus traffic, as every Node hears every packet and the test router has no bitrate limit */
constexpr uint16_t CIRCULAR_BUFFER_SIZE {2048U};

/** @brief The size of each NVM write unit in bytes */
constexpr uint32_t NVM_UNIT_SIZE {32U};

/** @brief A platform-maximum size, independent of the test Memory Map (checked in NodeTestMap.cpp) */
constexpr uint32_t NVM_STORAGE_SIZE {1024U};

/** @brief How long eraseNVM() blocks, as a real flash erase does. Longer than the Hub's response timeout, so every store leaves the Node deaf to requests for a while */
constexpr uint32_t NVM_ERASE_DELAY_MS {100U};

/*************************************************************************************/
/* PUBLIC TYPEDEFS                                                                   */
/*************************************************************************************/

/** @brief The harness Node has one communications peripheral */
enum CommsPeripheralID_t : uint8_t
{
  COMMS_DEFAULT = 0U,

  NUMBER_OF_COMMS_PERIPHERALS
};

/** @brief What resetNode() does, so tests can give the Hub each reset outcome */
enum ResetBehaviour_t : uint8_t
{
  RESET_REBOOTS = 0U, /* Resets the hardware, then TestNodeInterface re-initialises the library */
  RESET_IGNORED = 1U, /* Does nothing */
  RESET_HANGS   = 2U  /* Resets the hardware and disconnects from the bus */
};

/** @brief Which NVM operation fails, so tests can give the library each NVM platform fault */
enum NVMFault_t : uint8_t
{
  NVM_FAULT_NONE  = 0U, /* Every NVM operation succeeds */
  NVM_FAULT_ERASE = 1U, /* eraseNVM() returns false and leaves NVM unchanged */
  NVM_FAULT_WRITE = 2U, /* writeToNVM() returns false and leaves NVM unchanged */
  NVM_FAULT_READ  = 3U  /* readFromNVM() returns false and leaves the output unchanged */
};

/** @brief Callback function pointer typedef for received bytes */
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

/*************************************************************************************/
/* HARNESS FUNCTION DECLARATIONS                                                     */
/*************************************************************************************/

void attachToRouter(AtamsTestHarness::Router &router, const AtamsTestHarness::DeviceID_t device);

void setConfigurationAllowed(const bool allowed);

uint32_t getConfigurationEntryCount(void);

uint32_t getConfigurationExitCount(void);

uint32_t getConfigurationEraseCount(void);

Atams::BitrateOption_t getCommsBitrateOption(void);

uint32_t getCommsStartCount(void);

void setResetBehaviour(const ResetBehaviour_t behaviour);

uint32_t getResetCount(void);

bool takeResetRequest(void);

void overwriteNVMByte(const uint32_t nvmIndex, const uint8_t value);

void setNVMFault(const NVMFault_t fault);

void resetForNextTest(void);


} } /* End Namespace - Atams::NodePlatform */


/**
  * @}End of File
  */
