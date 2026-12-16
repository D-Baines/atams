/**
  ******************************************************************************
  * @file    FailureLog.hpp
  *
  * @author  D. Baines
  *
  * @brief   Writes a test failure and the end of the router's traffic log to a text
  *          file, then prints a prompt that points a new debugging session at it.
  *
  * @details Files go in ATAMS_TEST_LOG_DIR, which the test CMakeLists.txt sets inside
  *          the build folder. For long runs whose failures are worth keeping; normal
  *          test failures print to stdout instead.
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

#include "Router.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTestHarness {

/*************************************************************************************/
/* PUBLIC FUNCTION DECLARATIONS                                                      */
/*************************************************************************************/

void writeFailureLog(const char     *logName,
                     const char     *testSourcePath,
                     const char     *failureMessage,
                     const Router   &router,
                     const uint16_t  trafficEntries);

} /* End Namespace - AtamsTestHarness */


/**
  * @}End of File
  */
