/**
  ******************************************************************************
  * @file    StepLoop.hpp
  *
  * @author  D. Baines
  *
  * @brief   Drives the router and the Node libraries during a test, either from the
  *          test thread (polling) or on their own threads (threaded).
  *
  * @details Polling: step() runs Router::update() and then each Node's polling update
  *          on the test thread. Threaded: start() runs each Node's blocking update on
  *          its own thread and Router::update() on a router thread, and step() only
  *          yields. Tests use the same sequence in both modes: add the Nodes, start(),
  *          step() while waiting on the Hub, stop().
  *
  *          Rules for tests:
  *          - Declare the StepLoop after the Router and the Hub objects, so it is
  *            destroyed, and its threads joined, before they are.
  *          - Call the Hub library only from the test thread.
  *          - Initialise a Node library only while the StepLoop is stopped. Its init
  *            resets state that its update function uses without a lock.
  *
  *          Uses only harness types in its interface, so it can be shared by Node
  *          library copies built under a different namespace.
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
#include <array>
#include <atomic>
#include <thread>

#include "Router.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTestHarness {

/*************************************************************************************/
/* PUBLIC TYPEDEFS                                                                   */
/*************************************************************************************/

/** @brief How the Nodes and the router are driven during a test run */
enum Mode_t : uint8_t
{
  MODE_POLLING  = 0U, /* Everything stepped from the test thread */
  MODE_THREADED = 1U  /* Nodes and router on their own threads, Hub on the test thread */
};

/*************************************************************************************/
/* CLASS DEFINITIONS                                                                 */
/*************************************************************************************/

/**
 * @brief Runs the router and the Node update functions. See the file description.
 */
class StepLoop
{
  public:

  /*-- Public Typedefs --------------------------------------------------------------*/

  /** @brief A Node library update function, e.g. Atams::updateCommsPolling */
  typedef void (*NodeUpdateFn_t)(void);

  /*-- Public Constants -------------------------------------------------------------*/

  static constexpr uint16_t MAX_NODES {15U};

  /*-- Public Function Declarations -------------------------------------------------*/

  /* Constructor */
  StepLoop(Router &router, const Mode_t mode);

  /* Destructor - stops the loop */
  ~StepLoop(void);

  /* Copy Constructor */
  StepLoop(const StepLoop &other) = delete;

  /* Copy Assignment Operator */
  StepLoop & operator=(const StepLoop &other) = delete;

  /* Move Constructor */
  StepLoop(StepLoop &&other) = delete;

  /* Move Assignment Operator */
  StepLoop & operator=(StepLoop &&other) = delete;

  void addNode(const NodeUpdateFn_t pollingUpdate, const NodeUpdateFn_t blockingUpdate);

  void start(void);

  void stop(void);

  void step(void);

  bool isThreaded(void) const;

  private:

  /*-- Private Typedefs -------------------------------------------------------------*/

  struct NodeUpdates_t
  {
    NodeUpdateFn_t pollingUpdate  {nullptr};
    NodeUpdateFn_t blockingUpdate {nullptr};
  };

  /*-- Private Function Declarations ------------------------------------------------*/

  void runNodeThread(const uint16_t nodeIndex);

  void runRouterThread(void);

  /*-- Private Objects --------------------------------------------------------------*/

  Router                                &router_;
  std::array<std::thread, MAX_NODES>     nodeThreads_;
  std::thread                            routerThread_;

  /*-- Private Variables ------------------------------------------------------------*/

  const Mode_t                           mode_;
  std::array<NodeUpdates_t, MAX_NODES>   nodes_     {};
  uint16_t                               nodeCount_ {0U};
  std::atomic<bool>                      running_   {false}; /* Read by the Node and router threads */
};

} /* End Namespace - AtamsTestHarness */


/**
  * @}End of File
  */
