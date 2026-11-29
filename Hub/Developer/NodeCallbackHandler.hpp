/**
  ******************************************************************************
  * @file    NodeCallbackHandler.hpp
  *
  * @author  D. Baines
  *
  * @brief   Abstract interface for Hub-side Node event callbacks.
  *
  * @details Declares the NodeCallbackHandler pure abstract base class that
  *          Atams::Node inherits from. The Atams::Bus class uses these virtual
  *          functions to deliver received data, report bus errors, retrieve encoded
  *          request packets, and validate Node general information during each update
  *          cycle. Friend access is granted to Atams::Bus and Atams::NodeActions.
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

/* Define to prevent recursive inclusion --------------------------------------------*/
#pragma once

/*************************************************************************************/
/* INCLUDES                                                                          */
/*************************************************************************************/

#include <stdint.h>

#include "../../Shared/AtamsTypedefs.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams {

/*************************************************************************************/
/* FORWARD DECLARATIONS                                                              */
/*************************************************************************************/

class Bus;
class NodeActions;

/*************************************************************************************/
/* PROTOTYPES/CLASS DEFINITIONS                                                      */
/*************************************************************************************/

class NodeCallbackHandler
{
  /*-- Friend Class Declarations ----------------------------------------------------*/

  friend class Atams::Bus;
  friend class Atams::NodeActions;

  public:

  /*-- Public Function Declarations -------------------------------------------------*/

  /* Default Constructor */
  NodeCallbackHandler(void) = default;

  /* Default Destructor */
  virtual ~NodeCallbackHandler(void) = default;

  /* Copy Constructor */
  NodeCallbackHandler(const NodeCallbackHandler &other) = delete;

  /* Copy Assignment Operator */
  NodeCallbackHandler & operator=(const NodeCallbackHandler &other) = delete;

  /* Move Constructor */
  NodeCallbackHandler(NodeCallbackHandler &&other) = delete;

  /* Move Assignment Operator */
  NodeCallbackHandler & operator=(NodeCallbackHandler &&other) = delete;

  private:

  /*-- Private Pure Virtual Function Declarations -----------------------------------*/

  virtual void setNodeMaxPacketSize(const uint16_t maxPacketSize) = 0;

  virtual void reportBusError(const Atams::Error_t error) = 0;

  virtual void clearBusError(void) = 0;

  virtual void clearAbortDetails(void) = 0;

  virtual bool getBusInitInvalid(void) = 0;

  virtual void clearBusInitInvalid(void) = 0;

  /* For the config exit process, which needs the update cycle to keep running at the new Node ID until it has finished */
  virtual void setNodeIDKeepingBusInit(const uint8_t nodeID) = 0;

  virtual void responseReceived(uint8_t *inputBuffer, uint16_t inputLength) = 0;

  virtual void processResponseBuffer(void) = 0;

  virtual void getRequestPacket(const Atams::MessageType_t requestType,
                                const uint8_t              syncCount,
                                uint8_t * const            outputBuffer,
                                uint16_t                  &outputLength) = 0;

  /* Called at the start of each update cycle; getRequestPacket sends this snapshot until the next one is taken */
  virtual Atams::Error_t snapshotRequestPacket(void) = 0;

  /* True once a response for the current update cycle has been stored by responseReceived */
  virtual bool isNewResponseReady(void) = 0;

  /* Called at the start of each update cycle, so a response left unprocessed from an earlier cycle isn't counted as received */
  virtual void clearNewResponseReady(void) = 0;
};

} /* End Namespace - Atams */


  /**
    * @}End of File
  */


