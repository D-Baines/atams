/**
  ******************************************************************************
  * @file    HubTestUtilities.cpp
  *
  * @author  D. Baines
  *
  * @brief   Helpers for tests that drive the Hub library through a StepLoop.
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

#include "HubTestUtilities.hpp"

#include <stdint.h>

#include "Assertions.hpp"
#include "TestUtilities.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTestHarness {

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

/* Only stops a hung test. Well above any library timeout, including a Bus init
 * NVM store (HubPlatform::NVM_STORAGE_TIMEOUT). */
static constexpr uint32_t HANG_TIMEOUT_MS {10000U};

static_assert(StepLoop::MAX_NODES >= Atams::HubPlatform::NUMBER_OF_NODES_PER_BUS,
              "StepLoop::MAX_NODES must hold a full Bus of Nodes");

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief  Add a device to the router for a Bus to use.
 *
 * @return The user data to construct the Bus with.
 */
Atams::HubPlatform::BusPeripheral::UserData_t addHubDevice(Router &router)
{
  const DeviceID_t device {router.addDevice("Hub")};

  HARNESS_REQUIRE(device != ROUTER_DEVICE_ID_NONE);

  return {router, device};
}

/**
 * @brief  Begin the Bus init process and run it until it is no longer in progress.
 *
 * @param[out] error The process error, as Bus::updateBusInitProcess() reports it.
 *
 * @return The final process state.
 */
Atams::ProcessState_t runBusInit(Atams::Bus &bus, StepLoop &loop, Atams::Error_t &error)
{
  const Deadline deadline(HANG_TIMEOUT_MS);

  HARNESS_REQUIRE_EQ(bus.beginBusInitProcess(), Atams::ERROR_NONE);

  for (;;)
  {
    const Atams::ProcessState_t state {bus.updateBusInitProcess(error)};

    if (state != Atams::PROCESS_IN_PROGRESS) return (state); /* Early Return */

    if (deadline.expired()) HARNESS_FAIL("runBusInit() timed out");

    loop.step();
  }
}

/**
 * @brief  Begin a synchronous update cycle and run it until it is no longer in progress.
 *         Uses Bus::runUpdateCycleSyncBlocking() in threaded mode, and
 *         Bus::runUpdateCycleSync() in polling mode. Response buffers are not processed.
 *
 * @param[out] error The cycle error, as the run function reports it.
 *
 * @return The final process state.
 */
Atams::ProcessState_t runUpdateCycle(Atams::Bus &bus, StepLoop &loop, Atams::Error_t &error)
{
  const Deadline deadline(HANG_TIMEOUT_MS);

  HARNESS_REQUIRE_EQ(bus.beginUpdateCycle(), Atams::ERROR_NONE);

  for (;;)
  {
    const Atams::ProcessState_t state {loop.isThreaded()                    ?
                                       bus.runUpdateCycleSyncBlocking(error) :
                                       bus.runUpdateCycleSync(error)         };

    if (state != Atams::PROCESS_IN_PROGRESS) return (state); /* Early Return */

    if (deadline.expired()) HARNESS_FAIL("runUpdateCycle() timed out");

    loop.step();
  }
}

} /* End Namespace - AtamsTestHarness */


/**
  * @}End of File
  */
