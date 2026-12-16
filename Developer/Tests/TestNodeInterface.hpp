/**
  ******************************************************************************
  * @file    TestNodeInterface.hpp
  *
  * @author  D. Baines
  *
  * @brief   Plain-types interface to one Node library copy.
  *
  * @details TestNodeInterface.cpp is compiled into every Node library copy. Each renamed
  *          copy is built with -DAtams=AtamsNodeN, so Atams::TestNodeInterface::get()
  *          becomes AtamsNodeN::TestNodeInterface::get() in that copy. Test code can't
  *          include a renamed copy's headers, so it reaches every copy through this
  *          interface. TestNodeInterface_t is outside the Atams namespace, so it is the
  *          same type in every copy. For the same reason it uses no Atams types, which the
  *          rename makes a different type in each copy: Error_t values cross it as uint8_t
  *          and VarID_t values as uint16_t.
  *
  *          The update functions also run the Node test app after each library update:
  *          when the Hub writes a new value to a BlockTypes or BlockTypesNvm
  *          VAR_WRITE_<type> variable, the app stores it again as value + 1
  *          (AtamsTestHarness::getIncrementedValue). Reading the variable back then
  *          proves the Node received the write. A repeated write of the same value
  *          leaves value + 1 unchanged.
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
#include <vector>

#include "Harness/Router.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

/*************************************************************************************/
/* PUBLIC TYPEDEFS                                                                   */
/*************************************************************************************/

/** @brief One Node library copy's functions and settings */
struct TestNodeInterface_t
{
  /* Attach the copy's Platform to a router device. Once per test, before init */
  void     (*attach)(AtamsTestHarness::Router &router, const AtamsTestHarness::DeviceID_t device);

  /* initSingleCore() with the Node test map. Returns the Error_t value */
  uint8_t  (*init)(void);

  /* updateCommsPolling(), then the Node test app */
  void     (*pollingUpdate)(void);

  /* updateCommsBlocking(), then the Node test app */
  void     (*blockingUpdate)(void);

  /* Return the copy's Platform to power-on. Called by the runner before every test */
  void     (*resetForNextTest)(void);

  /* The Node library's getVar() for a uint32_t variable. Returns the Error_t value */
  uint8_t  (*getVarUint32)(const uint16_t varID, uint32_t &value);

  /* Every variable's raw bytes, indexed by var ID, each in the low bytes of a uint32_t.
   * Returns the Error_t value of the first getVar() that fails */
  uint8_t  (*getAllVarBits)(std::vector<uint32_t> &varBits);

  /* Number of update calls (polling or blocking) that have finished, Node test app included */
  uint32_t (*getUpdateCount)(void);

  /* Number of times the Node has entered the configuration state since power-on */
  uint32_t (*getConfigurationEntryCount)(void);

  /* The copy's NodePlatform::MAX_BUS_PACKET_SIZE_PRE_FRAMING */
  uint16_t maxBusPacketSizePreFraming;

  /* The copy's NodePlatform::MAX_BUS_PACKET_SIZE: the longest framed packet it keeps, end-of-line character included */
  uint16_t maxBusPacketSize;
};

} /* End Namespace - AtamsTests */

namespace Atams { namespace TestNodeInterface {

/*************************************************************************************/
/* PUBLIC FUNCTION DECLARATIONS                                                      */
/*************************************************************************************/

const AtamsTests::TestNodeInterface_t & get(void);

} } /* End Namespace - Atams::TestNodeInterface */


/**
  * @}End of File
  */
