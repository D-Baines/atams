/**
  ******************************************************************************
  * @file    TestNodeInterface.cpp
  *
  * @author  D. Baines
  *
  * @brief   Plain-types interface to one Node library copy.
  *
  * @details Compiled into every Node library copy (ATAMS_NODE_USER_SOURCES), never into
  *          the test executable.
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

#include "TestNodeInterface.hpp"

#include <stdint.h>

#include "CommsPlatform.hpp"
#include "Maps/Node/MapTest/MapTest.hpp"
#include "Node/CommsCore/CommsCore.hpp"
#include "Node/Developer/FramingConstants.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams { namespace TestNodeInterface {

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

/* The harness NVM_STORAGE_SIZE is a fixed platform maximum, so check the test map fits it */
static_assert((Atams::MapTest::REQUIRED_NVM_SIZE + Atams::NodePlatform::NVM_UNIT_SIZE) <= Atams::NodePlatform::NVM_STORAGE_SIZE,
              "Harness NVM_STORAGE_SIZE is too small for the Node MapTest Memory Map");

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

/* The NVM result is not returned, as NVM is erased before each test */
static uint8_t init(void)
{
  Atams::Error_t nvmError {Atams::ERROR_NONE};

  return (static_cast<uint8_t>(Atams::initSingleCore(Atams::MapTest::nodeMemoryMap, nvmError)));
}

static uint8_t getVarUint32(const uint16_t varID, uint32_t &value)
{
  return (static_cast<uint8_t>(Atams::getVar(static_cast<Atams::VarID_t>(varID), value)));
}

/*************************************************************************************/
/* PRIVATE VARIABLES                                                                 */
/*************************************************************************************/

static const AtamsTests::TestNodeInterface_t s_interface
{
  &Atams::NodePlatform::attachToRouter,
  &init,
  &Atams::updateCommsPolling,
  &Atams::updateCommsBlocking,
  &Atams::NodePlatform::resetForNextTest,
  &getVarUint32,
  Atams::NodePlatform::MAX_BUS_PACKET_SIZE_PRE_FRAMING
};

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

const AtamsTests::TestNodeInterface_t & get(void)
{
  return (s_interface);
}

} } /* End Namespace - Atams::TestNodeInterface */


/**
  * @}End of File
  */
