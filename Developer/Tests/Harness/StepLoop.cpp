/**
  ******************************************************************************
  * @file    StepLoop.cpp
  *
  * @author  D. Baines
  *
  * @brief   Drives the router and the Node libraries during a test.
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

#include "StepLoop.hpp"

#include "Assertions.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTestHarness {

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

/* Longest the router thread waits for traffic before checking whether to stop */
static constexpr uint32_t ROUTER_THREAD_WAIT_MS {1U};

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

StepLoop::StepLoop(Router &router, const Mode_t mode) :
router_(router),
mode_(mode)
{
}

StepLoop::~StepLoop(void)
{
  stop();
}

/**
 * @brief Add a Node library's update functions. Only while stopped.
 */
void StepLoop::addNode(const NodeUpdateFn_t pollingUpdate, const NodeUpdateFn_t blockingUpdate)
{
  if (running_)                                                  HARNESS_FAIL("StepLoop::addNode() called while running");
  if (nodeCount_ >= MAX_NODES)                                   HARNESS_FAIL("StepLoop::addNode() called with MAX_NODES already added");
  if ((pollingUpdate == nullptr) || (blockingUpdate == nullptr)) HARNESS_FAIL("StepLoop::addNode() given a null update function");

  nodes_[nodeCount_].pollingUpdate  = pollingUpdate;
  nodes_[nodeCount_].blockingUpdate = blockingUpdate;
  nodeCount_++;
}

/**
 * @brief Start the loop. In threaded mode, start a thread per Node and the router thread.
 */
void StepLoop::start(void)
{
  if (running_) HARNESS_FAIL("StepLoop::start() called while running");

  running_ = true;

  if (mode_ == MODE_THREADED)
  {
    for (uint16_t nodeIndex {0U}; nodeIndex < nodeCount_; nodeIndex++)
    {
      nodeThreads_[nodeIndex] = std::thread(&StepLoop::runNodeThread, this, nodeIndex);
    }

    routerThread_ = std::thread(&StepLoop::runRouterThread, this);
  }
}

/**
 * @brief Stop the loop and join its threads. Does nothing if stopped.
 */
void StepLoop::stop(void)
{
  if (!running_) return; /* Early Return */

  running_ = false;

  for (std::thread &nodeThread : nodeThreads_)
  {
    if (nodeThread.joinable()) nodeThread.join();
  }

  if (routerThread_.joinable()) routerThread_.join();
}

/**
 * @brief Polling: deliver router traffic, then run each Node's polling update once.
 *        Threaded: yield to the other threads. Both end the test if another thread
 *        has reported a failure.
 */
void StepLoop::step(void)
{
  if (!running_) HARNESS_FAIL("StepLoop::step() called while stopped");

  if (mode_ == MODE_POLLING)
  {
    router_.update();

    for (uint16_t nodeIndex {0U}; nodeIndex < nodeCount_; nodeIndex++)
    {
      nodes_[nodeIndex].pollingUpdate();
    }
  }
  else
  {
    std::this_thread::yield();
  }

  if (hasBackgroundFailure()) HARNESS_FAIL("StepLoop::step() found a background failure");
}

bool StepLoop::isThreaded(void) const
{
  return (mode_ == MODE_THREADED);
}

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

void StepLoop::runNodeThread(const uint16_t nodeIndex)
{
  while (running_)
  {
    nodes_[nodeIndex].blockingUpdate();
  }
}

void StepLoop::runRouterThread(void)
{
  while (running_)
  {
    router_.update();
    static_cast<void>(router_.waitForTraffic(ROUTER_THREAD_WAIT_MS));
  }
}

} /* End Namespace - AtamsTestHarness */


/**
  * @}End of File
  */
