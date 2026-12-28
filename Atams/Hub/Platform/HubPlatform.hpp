/**
  ******************************************************************************
  * @file    HubPlatform.hpp
  *
  * @author  D. Baines
  *
  * @brief   Platform interface declarations for the Atams Hub.
  *
  * @details Defines the platform abstraction layer (PAL) for the Atams Hub. Provides
  *          the BusPeripheral, MemoryLock, and CommsLock classes that the user must
  *          implement to port the library to a specific hardware platform. Also exposes
  *          platform-specific constants and the inline getMillis() time function.
  *
  *          This file and HubPlatform.cpp are templates. Copy both into the application
  *          project, complete them for the target platform, and point
  *          ATAMS_HUB_PLATFORM_DIR at the folder holding them (see Hub/CMakeLists.txt).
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
/* ATAMS INCLUDES                                                                    */
/*************************************************************************************/

#include <stdint.h>

#include "Atams/Shared/AtamsTypedefs.hpp"

/*************************************************************************************/
/* USER INCLUDES                                                                     */
/*************************************************************************************/


/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams { namespace HubPlatform {

/*************************************************************************************/
/* PUBLIC CONSTANTS                                                                  */
/*************************************************************************************/

/** @brief The maximum number of Nodes that can be added to any of the application's Atams::Bus objects */
constexpr uint16_t NUMBER_OF_NODES_PER_BUS {Atams::MAX_NUMBER_OF_NODES_PER_BUS};

/** @brief The maximum number of Atams vars used by any of the application's Atams::Node objects */
constexpr uint16_t NODE_NUMBER_OF_VARS {Atams::MAX_NUMBER_OF_VARS};

/** @brief The maximum packet size compatible with the applications communications peripheral */
constexpr uint16_t MAX_BUS_PACKET_SIZE {Atams::MINIMUM_MAXIMUM_BUS_PACKET_SIZE};

/**
*  @brief The circular buffer size used for receiving Atams packets.
*         Must hold MAX_BUS_PACKET_SIZE plus all bytes that can arrive between two Bus update calls
*         (bus bytes per second x longest update gap). A Synchronous Update Cycle's responses arrive
*         back to back, so more than (NUMBER_OF_NODES_PER_BUS + 1) x MAX_BUS_PACKET_SIZE is never needed.
*         A few KB suits most applications.
*/
constexpr uint16_t CIRCULAR_BUFFER_SIZE {1024U};

/**
*   @brief The maximum time period for an Atams::Bus object to wait without a response
*          from an Atams::Node device during a Bus update cycle in milliseconds.
*/
constexpr uint32_t BUS_RESPONSE_TIMEOUT {100U};

/**
*   @brief The maximum time period for an Atams::Bus object to wait for the communications
*          peripheral to complete a packet transmission in milliseconds. Should be set to
*          accommodate the largest possible packet at the lowest supported baud rate, with margin.
*          If @c transmitReady does not return true within this period, the Bus update cycle will
*          terminate with @c Atams::ERROR_PLATFORM.
*/
constexpr uint32_t BUS_TRANSMIT_TIMEOUT {100U};

/**
*   @brief The maximum time period for an Atams::Bus object to wait without response while an
*          Atams::Node device completes a non-volatile memory storage task in milliseconds.
*/
constexpr uint64_t NVM_STORAGE_TIMEOUT {5000U};

/**
*   @brief The maximum time period for an Atams::Bus object to wait for an Atams::Node device
*          to restart and respond after a Node reset is requested, in milliseconds.
*/
constexpr uint32_t NODE_RESET_TIMEOUT {5000U};

/*************************************************************************************/
/* PUBLIC CLASSES                                                                    */
/*************************************************************************************/

/**
 * @brief Platform comms peripheral class for the transmit and receive of raw byte buffers.
 *        BusPeripheral is inherited and used by the Atams::Bus class. A single
 *        BusPeripheral object is constructed for each Atams::Bus object.
 *
 * @note  ATAMS PLATFORM REQUIREMENT - ALL
 */
class BusPeripheral
{
  /*-- Public -----------------------------------------------------------------------*/

  public:

  /*-- Required Public Typedefs -----------------------------------------------------*/

  /**
   * @brief   User data structure for the BusPeripheral class.
   *
   * @details The user should populate this structure with any data required for
   *          the platform comms peripheral to operate, such as references to
   *          peripheral objects owned by the application. This structure is passed
   *          to the Atams::Bus constructor.
   *
   * @note    ATAMS PLATFORM REQUIREMENT - OPTIONAL
   */
  struct UserData_t
  {

  };

  /*-- Required Public Function Declarations ----------------------------------------*/

  explicit BusPeripheral(UserData_t userData);

  bool startComms(void);

  void stopComms(void);

  bool transmit(uint8_t *buffer, const uint16_t length);

  bool transmitReady(void);

  void update(void);

  private:

  /*-- Required Private Variables ---------------------------------------------------*/

  /** @brief User data object initialised in the bus constructor */
  const UserData_t userData_;

  /*-- User Private Variables -------------------------------------------------------*/


  /*-- Required Private Function Declarations ---------------------------------------*/

  /**
   * @brief   Callback function for received bytes.
   *
   * @param   rxBufferPtr    Pointer to the received data buffer.
   * @param   rxBufferLength Length of the received data buffer.
   *
   * @details The user must call this function when new bytes have been received.
   *          This function is overridden by the Atams::Bus class. Bytes will be copied
   *          from rxBufferPtr into an Atams::Bus circular buffer in the overridden function.
   *
   * @note    ATAMS PLATFORM REQUIREMENT - ALL
   */
  virtual void rxCallback(      uint8_t  *rxBufferPtr,
                          const uint16_t  rxBufferLength) = 0;

  /**
   * @brief   Callback function for transmit completion.
   *
   * @details The user must call this function when a transmit operation has completed.
   *          For blocking transmit implementations, call at the end of @c transmit().
   *          For event-driven implementations, call from the transmit-complete interrupt or signal.
   *          @c transmitReady() must already return true when this function is called.
   *          This function is overridden by the Atams::Bus class, which uses it to release
   *          the transmit semaphore for blocking update cycles.
   *
   * @note    ATAMS PLATFORM REQUIREMENT - ALL
   */
  virtual void txCallback(void) = 0;

  /*-- User Private Function Declarations -------------------------------------------*/


};

/**
 *  @brief   Memory lock class for multi-threaded applications.
 *
 *  @details This class provides a lock mechanism for protecting access to
 *           variable storage resources in a multi-threaded environment.
 *
 *           Lock implementations need not be recursive, as the library never acquires
 *           the same lock twice. Each MemoryLock instance must have its own underlying
 *           lock - for example, give each instance its own mutex rather than having
 *           every instance use one shared global mutex. Implementations that
 *           disable or mask interrupts must save the previous mask state on acquire and
 *           restore it on release, rather than unconditionally re-enabling. The saved
 *           state can be stored in the lock object.
 *
 *  @note    ATAMS PLATFORM REQUIREMENT - MULTI-THREADED
 */
class MemoryLock
{
  /*-- Public -----------------------------------------------------------------------*/

  public:

  /*-- Required Public Function Declarations ----------------------------------------*/

  void acquireLock(void);

  void releaseLock(void);

  private:

  /*-- User Private Variables -------------------------------------------------------*/


};

/**
 *  @brief   Comms lock class for event-driven comms.
 *
 *  @details This class provides a lock mechanism for protecting access to
 *           communications resources in an event-driven comms environment.
 *
 *  @note    ATAMS PLATFORM REQUIREMENT - EVENT DRIVEN COMMS
 */
class CommsLock
{
  /*-- Public -----------------------------------------------------------------------*/

  public:

  /*-- Required Public Function Declarations ----------------------------------------*/

  void acquireLock(void);

  void releaseLock(void);

  private:

  /*-- User Private Variables -------------------------------------------------------*/


};

/**
 *  @brief   Binary semaphore class for blocking Bus update cycles.
 *
 *  @details Provides a binary semaphore used to block the thread running a Bus update
 *           cycle. Two instances are used per Bus: one released by @c rxCallback on packet
 *           reception (blocking receive waits), and one released by @c txCallback on
 *           transmit completion (blocking transmit waits).
 *           Used by the blocking variants of the Bus update cycle functions.
 *
 *  @note    ATAMS PLATFORM REQUIREMENT - BLOCKING BUS UPDATE
 */
class BinarySemaphore
{
  /*-- Public -----------------------------------------------------------------------*/

  public:

  /*-- Required Public Function Declarations ----------------------------------------*/

  void waitWithTimeout(uint32_t timeoutMs);

  void release(void);

  private:

  /*-- User Private Variables -------------------------------------------------------*/


};

/*************************************************************************************/
/* INLINE PUBLIC FUNCTION DEFINITIONS                                                */
/*************************************************************************************/

/**
 *  @brief  Get system time in milliseconds since startup.
 *
 *  @return System time in milliseconds since startup.
 *
 *  @note   ATAMS PLATFORM REQUIREMENT - ALL
 */
inline uint32_t getMillis(void)
{
  return (0U);
}

} } /* End Namespace - Atams::HubPlatform */

/**
  * @}End of File
  */
