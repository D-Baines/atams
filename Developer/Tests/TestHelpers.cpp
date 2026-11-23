/**
  ******************************************************************************
  * @file    TestHelpers.cpp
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

/*************************************************************************************/
/* INCLUDES                                                                          */
/*************************************************************************************/

#include "TestHelpers.hpp"

#include "Harness/Assertions.hpp"
#include "Node/CommsCore/CommsCore.hpp"
#include "CommsPlatform.hpp"
#include "NodeTestMap.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief Add a Node device to the router and attach the Node Platform to it.
 */
void attachNode(AtamsTestHarness::Router &router)
{
  const AtamsTestHarness::DeviceID_t device {router.addDevice("Node")};

  HARNESS_REQUIRE(device != AtamsTestHarness::ROUTER_DEVICE_ID_NONE);

  Atams::NodePlatform::attachToRouter(router, device);
}

/**
 * @brief Attach the Node Platform to the router and initialise the Node library with the
 *        test map. The NVM result is not checked, as NVM is erased before each test.
 */
void attachAndInitNode(AtamsTestHarness::Router &router)
{
  Atams::Error_t nvmError {Atams::ERROR_NONE};

  attachNode(router);

  HARNESS_REQUIRE_EQ(Atams::initSingleCore(getNodeTestMap(), nvmError), Atams::ERROR_NONE);
}

} /* End Namespace - AtamsTests */


/**
  * @}End of File
  */
