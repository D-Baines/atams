/**
  ******************************************************************************
  * @file    TestHelpers.hpp
  *
  * @author  D. Baines
  *
  * @brief   Helpers shared by test files that use the Node library.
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

#include "Harness/Router.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

/*************************************************************************************/
/* PUBLIC FUNCTION DECLARATIONS                                                      */
/*************************************************************************************/

void attachNode(AtamsTestHarness::Router &router);

void attachAndInitNode(AtamsTestHarness::Router &router);

} /* End Namespace - AtamsTests */


/**
  * @}End of File
  */
