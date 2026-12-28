/**
  ******************************************************************************
  * @file    ResetNodeTests.cpp
  *
  * @author  D. Baines
  *
  * @brief   Tests of the NodeActions reset Node process, with one Node on the router.
  *
  * @details The Hub confirms a reset by reading VAR_CONFIGURATION_STATUS after the passcode
  *          write. Each test sets what the harness NodePlatform::resetNode() does, so the
  *          Hub sees a Node that reboots, one that never resets, and one that never comes
  *          back. The process is run as the GUI runs it: one update per completed update
  *          cycle.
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

#include <stdint.h>

#include "CommsPlatform.hpp"
#include "Harness/Assertions.hpp"
#include "Harness/Router.hpp"
#include "Harness/StepLoop.hpp"
#include "Harness/HarnessUtilities.hpp"
#include "Atams/Hub/Bus.hpp"
#include "Atams/Hub/Node.hpp"
#include "Atams/Hub/NodeActions.hpp"
#include "Maps/Hub/MapTest/MapTest.hpp"
#include "Atams/Node/CommsCore/CommsCore.hpp"
#include "Atams/Shared/Maps/BlockUniversal.hpp"
#include "TestHelpers.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

namespace BlockUniversal = Atams::BlockUniversal;

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

/* Only stops a hung process. Longer than the Hub's NODE_RESET_TIMEOUT, which RESET_HANGS waits out */
static constexpr uint32_t HANG_TIMEOUT_MS {10000U};

static_assert(HANG_TIMEOUT_MS > Atams::HubPlatform::NODE_RESET_TIMEOUT,
              "The hang timeout must not end a process waiting out NODE_RESET_TIMEOUT");

static constexpr uint32_t RESETS_PER_PROCESS {1U};

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

/**
 * @brief Add the Hub Node at the Node's default ID to the Bus and complete Bus init. The
 *        loop must be started.
 */
static void setUpResetNode(Atams::Bus &bus, AtamsTestHarness::StepLoop &loop, Atams::Node &hubNode)
{
  Atams::Error_t error {Atams::ERROR_NONE};

  HARNESS_REQUIRE_EQ(hubNode.init(Atams::MapTest::hubMemoryMap), Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(bus.addNodeToBus(hubNode),                  Atams::ERROR_NONE);
  HARNESS_REQUIRE_EQ(runBusInit(bus, loop, error),               Atams::PROCESS_COMPLETE);
}

/**
 * @brief Run one Async update cycle and process its response. Cycle errors are left to the
 *        process, which expects missed responses while the Node resets.
 */
static void runCycle(Atams::Bus &bus, AtamsTestHarness::StepLoop &loop, Atams::Node &hubNode)
{
  Atams::Error_t error {Atams::ERROR_NONE};

  HARNESS_REQUIRE_EQ(beginAndFinishUpdateCycle(bus, loop, hubNode, UPDATE_CYCLE_ASYNC, error), Atams::PROCESS_COMPLETE);

  static_cast<void>(bus.processResponseBuffers());
}

/**
 * @return true if the Hub Node's next update cycle writes the reset passcode.
 */
static bool isPasscodeWriteNext(Atams::Node &hubNode)
{
  uint32_t passcode {Atams::PASSCODE_CLEARED};

  HARNESS_REQUIRE_EQ(hubNode.getVar(BlockUniversal::VAR_RESET_NODE, passcode), Atams::ERROR_NONE);

  return (passcode == Atams::RESET_NODE_PASSCODE);
}

/**
 * @brief  Run the reset Node process as the GUI does: one update per completed update
 *         cycle, until it is no longer in progress. With dropPasscodeAck, the router drops
 *         the Node's response to the passcode write.
 *
 * @param[out] error The process error, as updateResetNode() reports it.
 *
 * @return The final process state.
 */
static Atams::ProcessState_t runResetNode(Atams::Bus                 &bus,
                                          AtamsTestHarness::Router   &router,
                                          AtamsTestHarness::StepLoop &loop,
                                          Atams::Node                &hubNode,
                                          const bool                  dropPasscodeAck,
                                          Atams::Error_t             &error)
{
  Atams::NodeActions               nodeActions;
  const AtamsTestHarness::Deadline deadline(HANG_TIMEOUT_MS);
  Atams::ProcessState_t            state              {Atams::PROCESS_IN_PROGRESS};
  bool                             passcodeAckDropped {false};

  nodeActions.beginResetNode(hubNode);

  for (;;)
  {
    state = nodeActions.updateResetNode(error);

    if (state != Atams::PROCESS_IN_PROGRESS) break;

    if (deadline.expired()) HARNESS_FAIL("runResetNode() timed out");

    if (dropPasscodeAck && !passcodeAckDropped && isPasscodeWriteNext(hubNode))
    {
      HARNESS_REQUIRE(router.setForcedFault(AtamsTestHarness::FAULT_DROP, Atams::MESSAGE_RESPONSE));

      runCycle(bus, loop, hubNode);

      HARNESS_REQUIRE(router.setForcedFault(AtamsTestHarness::FAULT_NONE, Atams::MESSAGE_UNKNOWN));

      passcodeAckDropped = true;
    }
    else
    {
      runCycle(bus, loop, hubNode);
    }
  }

  HARNESS_CHECK(passcodeAckDropped == dropPasscodeAck);

  return (state);
}

/**
 * @brief Check the Node library is out of the configuration state.
 */
static void checkNodeConfigurationInactive(void)
{
  uint8_t configurationStatus {Atams::CONFIGURATION_STATUS_ACTIVE};

  HARNESS_REQUIRE_EQ(Atams::getVar(BlockUniversal::VAR_CONFIGURATION_STATUS, configurationStatus), Atams::ERROR_NONE);
  HARNESS_CHECK_EQ(configurationStatus, static_cast<uint8_t>(Atams::CONFIGURATION_STATUS_INACTIVE));
}

/**
 * @brief Run the reset Node process on a Node whose resetNode() acts as resetBehaviour, and
 *        check its result and that resetNode() was called once.
 */
static void checkResetNode(const AtamsTestHarness::Mode_t              mode,
                           const Atams::NodePlatform::ResetBehaviour_t resetBehaviour,
                           const bool                                  dropPasscodeAck,
                           const Atams::ProcessState_t                 expectedState,
                           const Atams::Error_t                        expectedError)
{
  AtamsTestHarness::Router   router;
  Atams::Bus                 bus(addHubDevice(router));
  Atams::Node                hubNode(BlockUniversal::DEFAULT_NODE_ID);
  AtamsTestHarness::StepLoop loop(router, mode);
  Atams::Error_t             error {Atams::ERROR_NONE};

  Atams::NodePlatform::setResetBehaviour(resetBehaviour);

  addConnectedTestNode(router, loop);

  loop.start();

  setUpResetNode(bus, loop, hubNode);

  const uint32_t resetCount {Atams::NodePlatform::getResetCount()};

  HARNESS_CHECK_EQ(runResetNode(bus, router, loop, hubNode, dropPasscodeAck, error), expectedState);
  HARNESS_CHECK_EQ(error, expectedError);

  HARNESS_CHECK_EQ(Atams::NodePlatform::getResetCount(), resetCount + RESETS_PER_PROCESS);

  if (resetBehaviour != Atams::NodePlatform::RESET_HANGS) checkNodeConfigurationInactive();

  loop.stop();
}

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief The process completes when the Node reboots, and the Node boots out of the
 *        configuration state.
 */
void testResetNodeCompletes(const AtamsTestHarness::Mode_t mode)
{
  checkResetNode(mode, Atams::NodePlatform::RESET_REBOOTS, false, Atams::PROCESS_COMPLETE, Atams::ERROR_NONE);
}

/**
 * @brief The process fails with ERROR_NODE_RESET_FAILED when the Node acks the passcode but
 *        never resets, and its cancel takes the Node out of the configuration state.
 */
void testResetNodeNotReset(const AtamsTestHarness::Mode_t mode)
{
  checkResetNode(mode, Atams::NodePlatform::RESET_IGNORED, false, Atams::PROCESS_ERROR, Atams::ERROR_NODE_RESET_FAILED);
}

/**
 * @brief The process still completes when the passcode ack is lost but the Node reboots, as
 *        the Hub confirms the reset by reading the configuration status.
 */
void testResetNodePasscodeAckLost(const AtamsTestHarness::Mode_t mode)
{
  checkResetNode(mode, Atams::NodePlatform::RESET_REBOOTS, true, Atams::PROCESS_COMPLETE, Atams::ERROR_NONE);
}

/**
 * @brief The process fails with ERROR_PROCESS_TIMEOUT when the Node never comes back after
 *        the reset.
 */
void testResetNodeHangs(const AtamsTestHarness::Mode_t mode)
{
  checkResetNode(mode, Atams::NodePlatform::RESET_HANGS, false, Atams::PROCESS_ERROR, Atams::ERROR_PROCESS_TIMEOUT);
}

} /* End Namespace - AtamsTests */


/**
  * @}End of File
  */
