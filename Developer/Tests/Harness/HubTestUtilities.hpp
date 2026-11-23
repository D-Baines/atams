/**
  ******************************************************************************
  * @file    HubTestUtilities.hpp
  *
  * @author  D. Baines
  *
  * @brief   Helpers for tests that drive the Hub library through a StepLoop.
  *
  * @details Each run function begins a Hub process and runs it to its end on the test
  *          thread, stepping the StepLoop between calls. In threaded mode the blocking
  *          Bus function is used where one exists. The library's own timeouts end a
  *          process that gets no response; the helpers' time limit only stops a test
  *          that would otherwise hang, and fails it.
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

#include "Router.hpp"
#include "StepLoop.hpp"
#include "Hub/Bus.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTestHarness {

/*************************************************************************************/
/* PUBLIC FUNCTION DECLARATIONS                                                      */
/*************************************************************************************/

Atams::HubPlatform::BusPeripheral::UserData_t addHubDevice(Router &router);

Atams::ProcessState_t runBusInit(Atams::Bus &bus, StepLoop &loop, Atams::Error_t &error);

Atams::ProcessState_t runUpdateCycle(Atams::Bus &bus, StepLoop &loop, Atams::Error_t &error);

} /* End Namespace - AtamsTestHarness */


/**
  * @}End of File
  */
