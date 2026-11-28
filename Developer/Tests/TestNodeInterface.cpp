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
#include "Harness/Assertions.hpp"
#include "Harness/TestUtilities.hpp"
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
/* PRIVATE TYPEDEFS                                                                  */
/*************************************************************************************/

/** @brief What the Node test app does with each VAR_WRITE_<type> variable */
enum NodeAppStep_t : uint8_t
{
  NODE_APP_RECORD_VALUES        = 0U, /* Record the current values, after init */
  NODE_APP_INCREMENT_NEW_WRITES = 1U  /* Store value + 1 for each value the Hub has changed */
};

/** @brief The value the Node test app last saw or set for each VAR_WRITE_<type> variable in one block */
struct WriteVarValues_t
{
  uint8_t  uint8Value  {0U};
  int8_t   int8Value   {0};
  uint16_t uint16Value {0U};
  int16_t  int16Value  {0};
  uint32_t uint32Value {0U};
  int32_t  int32Value  {0};
  float    floatValue  {0.0F};
};

/*************************************************************************************/
/* PRIVATE VARIABLES                                                                 */
/*************************************************************************************/

/* Only used by the thread running the Node's updates, after init on the test thread */
static WriteVarValues_t s_typesValues;
static WriteVarValues_t s_typesNvmValues;

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

template <typename T>
static void updateWriteVar(const Atams::VarID_t varID, T &appValue, const NodeAppStep_t step)
{
  T value {};

  if (Atams::getVar(varID, value) != Atams::ERROR_NONE)
  {
    AtamsTestHarness::reportBackgroundFailure(__FILE__, __LINE__, "Node test app getVar() failed");
    return; /* Early Return */
  }

  if (step == NODE_APP_RECORD_VALUES)
  {
    appValue = value;
    return; /* Early Return */
  }

  /* Exact compare is safe: the Hub only writes floats that are whole numbers */
  if (value == appValue) return; /* Early Return - No new write */

  appValue = AtamsTestHarness::getIncrementedValue(value);

  if (Atams::setVar(varID, appValue) != Atams::ERROR_NONE)
  {
    AtamsTestHarness::reportBackgroundFailure(__FILE__, __LINE__, "Node test app setVar() failed");
  }
}

static void runNodeApp(const NodeAppStep_t step)
{
  namespace Types    = Atams::MapTest::BlockTypes;
  namespace TypesNvm = Atams::MapTest::BlockTypesNvm;

  updateWriteVar(Types::VAR_WRITE_UINT8,  s_typesValues.uint8Value,  step);
  updateWriteVar(Types::VAR_WRITE_INT8,   s_typesValues.int8Value,   step);
  updateWriteVar(Types::VAR_WRITE_UINT16, s_typesValues.uint16Value, step);
  updateWriteVar(Types::VAR_WRITE_INT16,  s_typesValues.int16Value,  step);
  updateWriteVar(Types::VAR_WRITE_UINT32, s_typesValues.uint32Value, step);
  updateWriteVar(Types::VAR_WRITE_INT32,  s_typesValues.int32Value,  step);
  updateWriteVar(Types::VAR_WRITE_FLOAT,  s_typesValues.floatValue,  step);

  updateWriteVar(TypesNvm::VAR_WRITE_UINT8,  s_typesNvmValues.uint8Value,  step);
  updateWriteVar(TypesNvm::VAR_WRITE_INT8,   s_typesNvmValues.int8Value,   step);
  updateWriteVar(TypesNvm::VAR_WRITE_UINT16, s_typesNvmValues.uint16Value, step);
  updateWriteVar(TypesNvm::VAR_WRITE_INT16,  s_typesNvmValues.int16Value,  step);
  updateWriteVar(TypesNvm::VAR_WRITE_UINT32, s_typesNvmValues.uint32Value, step);
  updateWriteVar(TypesNvm::VAR_WRITE_INT32,  s_typesNvmValues.int32Value,  step);
  updateWriteVar(TypesNvm::VAR_WRITE_FLOAT,  s_typesNvmValues.floatValue,  step);
}

/* The NVM result is not returned, as NVM is erased before each test */
static uint8_t init(void)
{
  Atams::Error_t nvmError {Atams::ERROR_NONE};

  const Atams::Error_t error {Atams::initSingleCore(Atams::MapTest::nodeMemoryMap, nvmError)};

  if (error == Atams::ERROR_NONE) runNodeApp(NODE_APP_RECORD_VALUES);

  return (static_cast<uint8_t>(error));
}

static void pollingUpdate(void)
{
  Atams::updateCommsPolling();

  runNodeApp(NODE_APP_INCREMENT_NEW_WRITES);
}

static void blockingUpdate(void)
{
  Atams::updateCommsBlocking();

  runNodeApp(NODE_APP_INCREMENT_NEW_WRITES);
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
  &pollingUpdate,
  &blockingUpdate,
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
