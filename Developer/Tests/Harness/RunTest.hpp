/**
  ******************************************************************************
  * @file    RunTest.hpp
  *
  * @author  D. Baines
  *
  * @brief   Runs test functions and records their results.
  *
  * @details runTests() in Developer/Tests/TestRunner.cpp calls startTests() first,
  *          runTest() once per test run, then finishTests() for the totals and the
  *          exit code.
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

#include "StepLoop.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTestHarness {

/*************************************************************************************/
/* PUBLIC TYPEDEFS                                                                   */
/*************************************************************************************/

/** @brief Test function signature */
typedef void (*TestFunction_t)(const Mode_t mode);

/*************************************************************************************/
/* PUBLIC FUNCTION DECLARATIONS                                                      */
/*************************************************************************************/

void startTests(void);

void runTest(const char *name, const TestFunction_t function, const Mode_t mode);

int32_t finishTests(void);

} /* End Namespace - AtamsTestHarness */


/**
  * @}End of File
  */
