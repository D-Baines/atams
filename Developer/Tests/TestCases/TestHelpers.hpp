/**
  ******************************************************************************
  * @file    TestHelpers.hpp
  *
  * @author  D. Baines
  *
  * @brief   Helpers shared by test files to set up the Hub and Node libraries and
  *          run Hub processes.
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
#include "Harness/StepLoop.hpp"
#include "Atams/Hub/Bus.hpp"
#include "Atams/Hub/Node.hpp"
#include "Atams/Hub/NodeActions.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

/*************************************************************************************/
/* PUBLIC TYPEDEFS                                                                   */
/*************************************************************************************/

/** @brief Router device of each Node added by addTestNodes(), by Node index */
typedef std::vector<AtamsTestHarness::DeviceID_t> TestNodeDevices_t;

/** @brief A NodeActions update function, run once per completed update cycle */
typedef Atams::ProcessState_t (Atams::NodeActions::*NodeActionsUpdate_t)(Atams::Error_t &error);

/** @brief Hub update cycle run functions. The blocking versions need threaded mode, as in
 *         polling mode nothing would update the Nodes while the Hub blocks */
enum UpdateCycleFunction_t : uint8_t
{
  UPDATE_CYCLE_SYNC                 = 0U,
  UPDATE_CYCLE_SYNC_BLOCKING        = 1U,
  UPDATE_CYCLE_ASYNC                = 2U,
  UPDATE_CYCLE_ASYNC_BLOCKING       = 3U,
  UPDATE_CYCLE_SINGLE_NODE          = 4U,
  UPDATE_CYCLE_SINGLE_NODE_BLOCKING = 5U,
  NUMBER_OF_UPDATE_CYCLE_FUNCTIONS  = 6U
};

/*************************************************************************************/
/* PUBLIC CONSTANTS                                                                  */
/*************************************************************************************/

inline constexpr uint8_t FIRST_TEST_NODE_ID {1U};

/*************************************************************************************/
/* PUBLIC FUNCTION DECLARATIONS                                                      */
/*************************************************************************************/

Atams::HubPlatform::BusPeripheral::UserData_t addHubDevice(AtamsTestHarness::Router &router);

AtamsTestHarness::DeviceID_t attachNode(AtamsTestHarness::Router &router);

AtamsTestHarness::DeviceID_t attachAndInitNode(AtamsTestHarness::Router &router);

AtamsTestHarness::DeviceID_t setUpOneNodeBus(AtamsTestHarness::Router         &router,
                                             AtamsTestHarness::StepLoop       &loop,
                                             Atams::Bus                       &bus,
                                             Atams::Node                      &hubNode,
                                             const Atams::Node::MemoryMap_t   &hubMemoryMap);

Atams::Error_t powerCycleNode(void);

TestNodeDevices_t addTestNodes(AtamsTestHarness::Router   &router,
                               AtamsTestHarness::StepLoop &loop,
                               const uint16_t              nodeCount);

AtamsTestHarness::DeviceID_t addConnectedTestNode(AtamsTestHarness::Router &router, AtamsTestHarness::StepLoop &loop);

void configureTestNodes(AtamsTestHarness::Router       &router,
                        AtamsTestHarness::StepLoop     &loop,
                        Atams::Bus                     &bus,
                        const TestNodeDevices_t        &devices,
                        std::vector<Atams::Node>       &hubNodes,
                        const Atams::Node::MemoryMap_t &hubMemoryMap);

void setRouterContentFaultInfo(AtamsTestHarness::Router &router);

uint32_t flipFirstValueBit(const uint32_t varBits);

Atams::ProcessState_t runBusInit(Atams::Bus &bus, AtamsTestHarness::StepLoop &loop, Atams::Error_t &error);

Atams::ProcessState_t runNodeConfig(Atams::Bus                 &bus,
                                    AtamsTestHarness::StepLoop &loop,
                                    const Atams::NodeConfig_t  &config,
                                    Atams::Error_t             &error);

Atams::ProcessState_t beginAndFinishUpdateCycle(Atams::Bus                  &bus,
                                                AtamsTestHarness::StepLoop  &loop,
                                                Atams::Node                 &hubNode,
                                                const UpdateCycleFunction_t  cycleFunction,
                                                Atams::Error_t              &error);

Atams::ProcessState_t runNodeActionsProcess(Atams::Bus                 &bus,
                                            AtamsTestHarness::StepLoop &loop,
                                            Atams::Node                &hubNode,
                                            Atams::NodeActions         &nodeActions,
                                            const NodeActionsUpdate_t   updateFunction,
                                            Atams::Error_t             &error);

const char * getUpdateCycleFunctionName(const UpdateCycleFunction_t cycleFunction);

} /* End Namespace - AtamsTests */


/**
  * @}End of File
  */
