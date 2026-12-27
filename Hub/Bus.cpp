/**
  ******************************************************************************
  * @file    Bus.cpp
  *
  * @author  D. Baines
  *
  * @brief   Implementation of the Atams Hub Bus class.
  *
  * @details The Atams::Bus class coordinates communication and synchronisation 
  *          between the Hub and multiple Node instances. All Bus member 
  *          functions must be called from the same thread or context to ensure
  *          correct operation. Node functions (such as @c Node::setVar, 
  *          @c Node::getVar, and @c Node::setRequestPattern) may be called from
  *          other threads or contexts, provided the user has correctly filled 
  *          the appropriate multi-threading/concurrency function definitions in
  *          the Platform files. The exceptions are @c Node::init and
  *          @c Node::deinit, which are not concurrency safe. They must only be
  *          called while no other thread or context is accessing the Node and no
  *          Bus process is running. The Bus initialisation process must be run
  *          again after either is used on a Node already on an initialised Bus.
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

#include "Bus.hpp"
#include "Node.hpp"
#include "../Shared/Utilities/AtamsUtilities.hpp"
#include "../Shared/Maps/BlockUniversal.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams {

/*************************************************************************************/
/* PRIVATE STATIC CONSTANTS                                                          */
/*************************************************************************************/

static constexpr Atams::GenInfo_t s_dummyGenInfo
{
  /* .atamsVersionMajor  = */ ATAMS_VERSION_MAJOR,
  /* .atamsVersionMinor  = */ ATAMS_VERSION_MINOR,
  /* .genDay             = */ 0U,
  /* .genMonth           = */ 0U,
  /* .genYear            = */ 0U,
  /* .genHour            = */ 0U,
  /* .genMinute          = */ 0U,
  /* .genSecond          = */ 0U,
  /* .genChecksum        = */ 0U,
  /* .noOfVars           = */ BlockUniversal::NUMBER_OF_VARS,
};

/* Element-wise, not a bare pointer to BlockUniversal::varInfoList - HubVarInfo_t's converting
 * constructor only applies per-element in a braced-init-list context like this one, not to a
 * whole-array pointer assignment (BlockUniversal::varInfoList decays to const VarInfo_t*, which
 * cannot implicitly convert to const HubVarInfo_t*). Unsized ([]) so the static_assert below can
 * catch a missing/extra entry - HubVarInfo_t has a default constructor (see Hub/Node.hpp), so a
 * sized array would otherwise let a missing entry silently default-construct to
 * {TYPE_NULL, ACCESS_NONE} instead of failing to compile. */
static constexpr Atams::HubVarInfo_t s_dummyVarInfoList[]
{
  BlockUniversal::varInfoList[BlockUniversal::VAR_ATAMS_VERSION_MAJOR],
  BlockUniversal::varInfoList[BlockUniversal::VAR_ATAMS_VERSION_MINOR],
  BlockUniversal::varInfoList[BlockUniversal::VAR_ATAMS_VERSION_PATCH],
  BlockUniversal::varInfoList[BlockUniversal::VAR_MAP_GEN_DAY],
  BlockUniversal::varInfoList[BlockUniversal::VAR_MAP_GEN_MONTH],
  BlockUniversal::varInfoList[BlockUniversal::VAR_MAP_GEN_YEAR],
  BlockUniversal::varInfoList[BlockUniversal::VAR_MAP_GEN_HOUR],
  BlockUniversal::varInfoList[BlockUniversal::VAR_MAP_GEN_MINUTE],
  BlockUniversal::varInfoList[BlockUniversal::VAR_MAP_GEN_SECOND],
  BlockUniversal::varInfoList[BlockUniversal::VAR_MAP_CHECKSUM],
  BlockUniversal::varInfoList[BlockUniversal::VAR_MAP_NUMBER_OF_VARS],
  BlockUniversal::varInfoList[BlockUniversal::VAR_MAX_BUS_PACKET_SIZE],
  BlockUniversal::varInfoList[BlockUniversal::VAR_CONFIGURATION_PASSKEY],
  BlockUniversal::varInfoList[BlockUniversal::VAR_CONFIGURATION_STATUS],
  BlockUniversal::varInfoList[BlockUniversal::VAR_NODE_ID],
  BlockUniversal::varInfoList[BlockUniversal::VAR_BITRATE],
  BlockUniversal::varInfoList[BlockUniversal::VAR_WATCHDOG_PERIOD],
  BlockUniversal::varInfoList[BlockUniversal::VAR_STORE_ALL],
  BlockUniversal::varInfoList[BlockUniversal::VAR_RESTORE_USER_BLOCKS],
  BlockUniversal::varInfoList[BlockUniversal::VAR_RESTORE_ALL],
  BlockUniversal::varInfoList[BlockUniversal::VAR_RESET_NODE],
  BlockUniversal::varInfoList[BlockUniversal::VAR_STORAGE_STATUS],
  BlockUniversal::varInfoList[BlockUniversal::VAR_STORAGE_PROCESS_COMPLETE],
  BlockUniversal::varInfoList[BlockUniversal::VAR_WATCHDOG_FAULT_ACTIVE],
  BlockUniversal::varInfoList[BlockUniversal::VAR_WATCHDOG_RESET],
  BlockUniversal::varInfoList[BlockUniversal::VAR_CRC_ERROR_COUNT],
  BlockUniversal::varInfoList[BlockUniversal::VAR_COBS_ERROR_COUNT],
  BlockUniversal::varInfoList[BlockUniversal::VAR_RX_OVERFLOW_COUNT],
};

static constexpr Node::MemoryMap_t s_dummyMemoryMap
{
  /* .sharedMap */
  {
    /* .genInfo     = */ s_dummyGenInfo,
    /* .varInfoList = */ s_dummyVarInfoList
  }
};

static_assert(s_dummyMemoryMap.sharedMap.varInfoListLength == s_dummyMemoryMap.sharedMap.genInfo.noOfVars,
              "Dummy var info list length does not match genInfo.noOfVars");
static_assert(s_dummyMemoryMap.sharedMap.varInfoListLength <= HubPlatform::NODE_NUMBER_OF_VARS,
              "Dummy Memory Map exceeds HubPlatform::NODE_NUMBER_OF_VARS var storage");

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief Constructs a Bus instance with user-defined platform data.
 *
 * Initialises the Bus and its base @c HubPlatform::BusPeripheral with the provided @ref HubPlatform::BusPeripheral::UserData_t
 * structure. The @ref HubPlatform::BusPeripheral::UserData_t struct is defined by the user in @c Platform.hpp inside the
 * @c BusPeripheral class definition, and must be passed to the Bus constructor to provide access to any data required
 * for the user's implementation of @c HubPlatform::BusPeripheral. All Node pointers are initialised to @c nullptr.
 *
 * @param userData User-defined data required for initialising the underlying bus peripheral.
 */
Bus::Bus(HubPlatform::BusPeripheral::UserData_t userData) : 
HubPlatform::BusPeripheral(userData),
circularBuffer_(Atams::EOL_BYTE)
{
  for (Atams::Node *&nodePtr : nodePtrs_) nodePtr = nullptr; 
}

/**
 * @brief Adds a Node to the Bus.
 *
 * Registers the specified @c Node instance with this Bus. The Node pointer is stored internally, and the Node will participate in
 * subsequent Bus operations. The function will fail if the Bus is already full, the Node is already present, or if a Bus update cycle
 * or related process is in progress. Adding a Node invalidates the current Bus initialisation; the Bus initialisation process must be
 * completed again before further Bus operations can proceed.
 *
 * @param node Reference to the @c Node instance to add to the Bus.
 *
 * @retval @c ERROR_NONE                     Node successfully added to the Bus.
 * @retval @c ERROR_PROCESS_IN_PROGRESS      A Bus update cycle or related process is currently in progress; try again when the Bus is idle.
 * @retval @c ERROR_BUS_FULL                 The Bus has reached the maximum number of Nodes allowed.
 * @retval @c ERROR_NODE_ALREADY_ON_BUS      The specified Node is already registered on this Bus.
 *
 * @note The @c Node object must exist for the entire period it is registered on the Bus.
 *       Before destroying or removing a Node, call @c removeNodeFromBus and ensure it returns @c Atams::ERROR_NONE to confirm the Node
 *       has been safely removed.
 *       After adding a Node, you must re-run the Bus initialisation procedure before starting any further Bus operations.
 */
Atams::Error_t Bus::addNodeToBus(Atams::Node &node)
{
  if (isAnyProcessInProgress())
  {
    return (Atams::ERROR_PROCESS_IN_PROGRESS); /* Early Return */
  }

  if (noOfNodesOnBus_ >= HubPlatform::NUMBER_OF_NODES_PER_BUS)
  {
    return (Atams::ERROR_BUS_FULL); /* Early Return */
  }

  if (findNodeOnBus(node) == true)
  {
    return (Atams::ERROR_NODE_ALREADY_ON_BUS); /* Early Return */
  }

  nodePtrs_[noOfNodesOnBus_] = &node;

  noOfNodesOnBus_++;

  invalidateBusInit();

  return (Atams::ERROR_NONE);
}

/**
 * @brief Removes a Node from the Bus.
 *
 * Deregisters the specified @c Node instance from this Bus, so it will no longer participate in Bus operations.
 * The function will fail if the Node is not currently registered, or if a Bus update cycle or related process is in progress.
 * Removing a Node invalidates the current Bus initialisation; the Bus initialisation process must be completed again before 
 * further Bus operations can proceed.
 *
 * @param node Reference to the @c Node instance to remove from the Bus.
 *
 * @retval @c ERROR_NONE                     Node successfully removed from the Bus.
 * @retval @c ERROR_NODE_NOT_ON_BUS          The specified Node is not registered on this Bus.
 * @retval @c ERROR_PROCESS_IN_PROGRESS      A Bus update cycle or related process is currently in progress; try again when the Bus is idle.
 *
 * @note Ensure that @c removeNodeFromBus returns @c Atams::ERROR_NONE before destroying or removing the Node object.
 *       It is not safe to remove a Node while any Bus update cycle or related process is active.
 *       After removing a Node, you must re-run the Bus initialisation procedure before starting any further Bus operations.
 */
Atams::Error_t Bus::removeNodeFromBus(Node &node)
{
  if (safeToRemoveNode() == false)
  {
    return (Atams::ERROR_PROCESS_IN_PROGRESS); /* Early Return */
  }

  bool nodeFound {false};

  for (uint16_t findIndex {0U}; findIndex < noOfNodesOnBus_; findIndex++)
  {
    if (nodePtrs_[findIndex] == &node)
    {
      for (uint16_t moveIndex {findIndex}; moveIndex < (noOfNodesOnBus_ - 1U); moveIndex++)
      {
        nodePtrs_[moveIndex] = nodePtrs_[moveIndex + 1U];
      }

      noOfNodesOnBus_--;
      nodePtrs_[noOfNodesOnBus_] = nullptr; /* Clear the vacated slot */
      nodeFound = true;
      break;
    }
  }

  Atams::Error_t error {Atams::ERROR_NONE};

  if (!nodeFound)
  {
    error = Atams::ERROR_NODE_NOT_ON_BUS;
  }
  else
  {
    invalidateBusInit();
  }

  return (error);
}

/**
 * @brief Begins the Bus initialisation process.
 *
 * Sets the internal state to start the Bus initialisation sequence for all registered Nodes. This function does not perform the full
 * initialisation itself; the process is progressed through repeated calls to @ref Bus::updateBusInitProcess.
 *
 * The initialisation process validates that the Atams version and Memory Map used by each physical Node device match the internal Node
 * instance, and collects each Node's maximum bus packet size. It only reads from the Node devices, so it never changes their
 * configuration or non-volatile memory.
 *
 * The Bus initialisation process does not set the Node ID that a Node uses for all communications. Individual device Node IDs must first
 * be set using the Node configuration process (@ref Bus::beginSetNodeConfigProcess and @ref Bus::updateSetNodeConfigProcess), which
 * should be performed when Nodes are added to the Bus one by one.
 *
 * @retval @c ERROR_NONE                     Bus initialisation process successfully started.
 * @retval @c ERROR_PROCESS_IN_PROGRESS      A Bus process (initialisation, configuration or update cycle) is currently in progress; try again when the Bus is idle.
 * @retval @c ERROR_BUS_EMPTY                No Nodes are registered on the Bus.
 * @retval @c ERROR_NULLPTR                  A registered Node pointer is null.
 * @retval @c ERROR_MEMORY_MAP               A registered Node has not been initialised with a valid Memory Map.
 * @retval @c ERROR_PLATFORM                 Failed to start data reception on the platform bus peripheral.
 */
Atams::Error_t Bus::beginBusInitProcess(void)
{
  if (isAnyProcessInProgress())
  {
    return (Atams::ERROR_PROCESS_IN_PROGRESS); /* Early Return */
  }

  if (noOfNodesOnBus_ == 0U)
  {
    return (Atams::ERROR_BUS_EMPTY); /* Early Return */
  }

  Atams::Node *firstNodePtr {nodePtrs_[0U]};

  if (firstNodePtr == nullptr)
  {
    return (Atams::ERROR_NULLPTR); /* Early Return */
  }

  /* Each internal Memory Map must be valid before it can be compared against the physical Node device */
  for (Atams::Node *&nodePtr : nodePtrs_)
  {
    if ((nodePtr != nullptr) && (nodePtr->getMemoryMapIsValid() == false))
    {
      return (Atams::ERROR_MEMORY_MAP); /* Early Return */
    }
  }

  if (BusPeripheral::startComms() == false)
  {
    return (Atams::ERROR_PLATFORM); /* Early Return */
  }

  /* The single Node cycles below only clear the Node they run on, so a Node not yet reached would keep its old error */
  clearAllBusErrors();

  initProcessHandler_.activeNodePtr = firstNodePtr;

  initProcessHandler_.readyProcess();
  initProcessHandler_.specificState = Bus::InitState::START;
  initNodeIndex_                    = 0U;
  
  for (Atams::Node *&nodePtr : nodePtrs_)
  {
    if (nodePtr != nullptr)
    {
      nodePtr->clearAllRequestPatterns();
      static_cast<NodeCallbackHandler&>(*nodePtr).clearBusInitInvalid();
    }
  }

  return (Atams::ERROR_NONE);
}

/**
 * @brief Progresses the Bus initialisation process.
 *
 * Advances the Bus initialisation sequence started by @ref Bus::beginBusInitProcess. This function should be called repeatedly until 
 * the process completes or an error occurs. During initialisation, the function validates that the Atams version and Memory Map of
 * each physical Node match the internal Node instance, and collects each Node's maximum bus packet size.
 *
 * @param error Reference to an @c Atams::Error_t variable. If the process state becomes @c Atams::PROCESS_ERROR, this will be
 *              set to the error that caused the failure; otherwise, the value can be ignored.
 *
 * @return The current @c Atams::ProcessState_t of the initialisation process:
 *         - @c PROCESS_IN_PROGRESS: Initialisation is ongoing and this function should be called again.
 *         - @c PROCESS_COMPLETE:    Initialisation has finished successfully.
 *         - @c PROCESS_ERROR:       An error has occurred; check @p error for details.
 *
 * @note The Bus initialisation process must be completed before running any Bus update cycles.
 */
Atams::ProcessState_t Bus::updateBusInitProcess(Atams::Error_t &error)
{
  Bus::ProcessHandler<Bus::InitState> &process         {initProcessHandler_};
  const Atams::ProcessState_t         &processState    {process.getProcessState()};
  Atams::ProcessState_t                subProcessState {Atams::PROCESS_IN_PROGRESS};
  Bus::InitState                      &initState       {process.specificState};
  Atams::Error_t                       stepError       {Atams::ERROR_NONE};
  bool                                 dataIsValid     {false};
  Atams::Node                        *&initNodePtr     {process.activeNodePtr};

  if (initNodePtr == nullptr) 
  {
    process.terminate(Atams::ERROR_INIT_ORDER);
    error = process.getError();
    return (processState); /* Early Return */
  }

  if (processState != Atams::PROCESS_IN_PROGRESS)
  {
    error = process.getError();
    return (processState); /* Early Return */
  }

  /* Cycle error not checked here - missed responses are expected (e.g. during flash writes) and handled by the
     sub-processes, which report the Node's bus error from the cycle if data they need never arrives */
  if ((initState != Bus::InitState::START                                                        ) &&
      (runSingleNodeUpdateCycleCore(stepError, false) == Atams::PROCESS_IN_PROGRESS) )
  {
    error = process.getError();
    return (processState); /* Early Return */
  }

  Atams::Node &node {*initNodePtr};

  switch (initState)
  {
    case Bus::InitState::START:
      beginInitValidateAtamsVersion(node);
      break;
    case Bus::InitState::VALIDATE_ATAMS_VERSION:
      subProcessState = nodeProcessHandler_.updateValidateAtamsVersion(stepError, dataIsValid);
      if      (dataIsValid     == true)                    beginInitValidateUniversalBlock(node);
      else if (subProcessState == Atams::PROCESS_COMPLETE) process.terminate(Atams::ERROR_ATAMS_VERSION_MISMATCH);
      else if (subProcessState == Atams::PROCESS_ERROR)    process.terminate(stepError);
      break;
    case Bus::InitState::VALIDATE_UNIVERSAL_BLOCK:
      subProcessState = nodeProcessHandler_.updateReadUniversalBlock(stepError);
      if      (subProcessState == Atams::PROCESS_COMPLETE) validateNodeUniversalBlock(node);
      else if (subProcessState == Atams::PROCESS_ERROR)    process.terminate(stepError);
      break;
    case Bus::InitState::COMPLETE:
    case Bus::InitState::ERROR:
      /* Do Nothing - Transitions handled by ProcessHandler */
      break;
    default:
      process.terminate(Atams::ERROR_INVALID_CASE);
      break;
  }

  /* Only start a cycle if this step queued a request - avoids sending header-only packets */
  if ((processState == Atams::PROCESS_IN_PROGRESS) &&
      (nodeHasQueuedRequestData(*initNodePtr)     ) )
  {
    static_cast<void>(beginSingleNodeUpdateCyclePrivate(*initNodePtr));
  }

  error = process.getError();

  return (stopCommsOnProcessExit(processState));
}

/**
 * @brief Gets the current state of the Bus initialisation process without progressing it.
 *
 * @param error Reference to an @c Atams::Error_t variable, set to the error stored for the initialisation process.
 *
 * @return The current @c Atams::ProcessState_t of the initialisation process:
 *         - @c PROCESS_IN_PROGRESS: Initialisation is ongoing.
 *         - @c PROCESS_COMPLETE:    Initialisation has finished successfully and Bus update cycles may be started.
 *         - @c PROCESS_ERROR:       Initialisation failed, or is required. @p error is @c ERROR_INIT_ORDER if initialisation has
 *                                   not been run since the Bus was constructed, a Node was added or removed, or a Node's Memory
 *                                   Map or Node ID changed.
 */
Atams::ProcessState_t Bus::getBusInitState(Atams::Error_t &error)
{
  if ((initProcessHandler_.getProcessState() == Atams::PROCESS_COMPLETE) && anyBusInitInvalid())
  {
    error = Atams::ERROR_INIT_ORDER;

    return (Atams::PROCESS_ERROR); /* Early Return */
  }

  error = initProcessHandler_.getError();

  return (initProcessHandler_.getProcessState());
}

/**
 * @brief Begins an update cycle for all Nodes on the Bus.
 *
 * Starts the process of sending request packets to all registered Nodes and collecting their responses. This function is used to
 * initiate both synchronous and asynchronous update cycles. The Bus must be fully initialised before calling this function; otherwise,
 * the update cycle will not start.
 *
 * After calling this function, the update cycle is progressed through repeated calls to either @ref Bus::runUpdateCycleSync or
 * @ref Bus::runUpdateCycleAsync, depending on the desired update mode.
 *
 * @retval @c ERROR_NONE                     Update cycle started successfully.
 * @retval @c ERROR_INIT_ORDER               The Bus has not been initialised, or a Node's Memory Map or Node ID changed since it was; call
 *                                           @ref Bus::beginBusInitProcess and complete the initialisation before starting an update cycle.
 * @retval @c ERROR_PROCESS_IN_PROGRESS      A Bus process (initialisation, configuration or update cycle) is currently in progress; try again when the Bus is idle.
 * @retval @c ERROR_PLATFORM                 Failed to start data reception on the platform bus peripheral.
 */
Atams::Error_t Bus::beginUpdateCycle(void)
{
  if (initProcessHandler_.getProcessState() != Atams::PROCESS_COMPLETE)
  {
    return (Atams::ERROR_INIT_ORDER); /* Early Return */
  }

  if (isAnyProcessInProgress())
  {
    return (Atams::ERROR_PROCESS_IN_PROGRESS); /* Early Return */
  }

  if (anyBusInitInvalid())
  {
    invalidateBusInit();

    return (Atams::ERROR_INIT_ORDER); /* Early Return */
  }

  if (BusPeripheral::startComms() == false)
  {
    return (Atams::ERROR_PLATFORM); /* Early Return */
  }

  const Atams::Error_t error {beginUpdateCyclePrivate()};

  if (error != Atams::ERROR_NONE)
  {
    BusPeripheral::stopComms();
  }

  return (error);
}

/**
 * @brief Begins an update cycle for a single Node on the Bus.
 *
 * Starts the process of sending request packets to the specified Node and collecting its responses.
 * The Bus must be fully initialised before calling this function; otherwise, the update cycle will not start.
 *
 * After calling this function, the update cycle is progressed through repeated calls to @ref Bus::runSingleNodeUpdateCycle.
 *
 * @param node Reference to the @c Node instance to update.
 *
 * @retval @c ERROR_NONE       Update cycle started successfully.
 * @retval @c ERROR_INIT_ORDER The Bus has not been initialised, or a Node's Memory Map or Node ID changed since it was; call @ref Bus::beginBusInitProcess and complete the initialisation before starting an update cycle.
 * @retval @c ERROR_NODE_NOT_ON_BUS The specified Node is not registered on this Bus.
 * @retval @c ERROR_PROCESS_IN_PROGRESS      A Bus process (initialisation, configuration or update cycle) is currently in progress; try again when the Bus is idle.
 * @retval @c ERROR_PLATFORM   Failed to start data reception on the platform bus peripheral.
 */
Atams::Error_t Bus::beginSingleNodeUpdateCycle(Atams::Node &node)
{
  if (initProcessHandler_.getProcessState() != Atams::PROCESS_COMPLETE)
  {
    return (Atams::ERROR_INIT_ORDER); /* Early Return */
  }

  if (findNodeOnBus(node) == false)
  {
    return (Atams::ERROR_NODE_NOT_ON_BUS); /* Early Return */
  }

  if (isAnyProcessInProgress())
  {
    return (Atams::ERROR_PROCESS_IN_PROGRESS); /* Early Return */
  }

  if (anyBusInitInvalid())
  {
    invalidateBusInit();

    return (Atams::ERROR_INIT_ORDER); /* Early Return */
  }

  if (BusPeripheral::startComms() == false)
  {
    return (Atams::ERROR_PLATFORM); /* Early Return */
  }

  const Atams::Error_t error {beginSingleNodeUpdateCyclePrivate(node)};

  if (error != Atams::ERROR_NONE)
  {
    BusPeripheral::stopComms();
  }

  return (error);
}

/**
 * @brief Progresses the Synchronous Update Cycle for all Nodes on the Bus (non-blocking).
 *
 * Advances the update cycle started by @ref Bus::beginUpdateCycle in synchronous mode. This function should be called repeatedly
 * until the update cycle completes or an error occurs. Each call advances the internal state machine by a single step, such as
 * sending a request, sending the Sync Packet, or collecting responses.
 *
 * During the Synchronous Update Cycle, a Request Packet is sent to each Node device, which stores it without processing it. Once
 * all Request Packets are sent, a Sync Packet is sent, and all Nodes process their stored Request Packets at the same time:
 * variables are written to variable storage, and read data and write acknowledgments are transferred to Response Packets. Every
 * Node then transmits its Response Packet straight away, so the bus hardware must resolve simultaneous transmissions. Nodes that
 * do not respond before the timeout are given @c Atams::ERROR_RESPONSE_TIMEOUT, and the cycle still completes.
 *
 * This function does not process incoming response data during the update. To process all received response packets at a time 
 * of your choosing, call @ref Bus::processResponseBuffers after the update cycle completes.
 *
 * This function operates in non-blocking (polling) mode. To block the calling thread while waiting for packet transmissions
 * and responses, use @ref Bus::runUpdateCycleSyncBlocking instead.
 *
 * @param error Reference to an @c Atams::Error_t variable. If the process state becomes @c Atams::ProcessState::ERROR, this will be
 *              set to the error that caused the failure; otherwise, it will be set to @c Atams::ERROR_NONE.
 *
 * @return The current @c Atams::ProcessState of the update cycle:
 *         - @c PROCESS_IN_PROGRESS: Update is ongoing and this function should be called again.
 *         - @c PROCESS_COMPLETE:    Update has finished successfully.
 *         - @c PROCESS_ERROR:       An error has occurred; check @p error for details.
 *
 * @note The update cycle must be started by calling @ref Bus::beginUpdateCycle before calling this function.
 */
Atams::ProcessState_t Bus::runUpdateCycleSync(Atams::Error_t &error)
{
  return (stopCommsOnProcessExit(runUpdateCycleSyncCore(error, false)));
}

/**
 * @brief Progresses the Synchronous Update Cycle for all Nodes on the Bus (blocking).
 *
 * Blocking variant of @ref Bus::runUpdateCycleSync. During transmit phases the calling thread is blocked
 * inside @c pollForRequestTransmit via @c HubPlatform::BinarySemaphore::waitWithTimeout on a transmit semaphore
 * released by @c txCallback when each packet transmission completes. Any transmit failure — whether
 * @c HubPlatform::BusPeripheral::transmit returns @c false or @c txCallback is not called within
 * @c HubPlatform::BUS_TRANSMIT_TIMEOUT milliseconds — terminates the cycle with @c Atams::ERROR_PLATFORM,
 * as both indicate the platform peripheral is in a broken state. During receive phases the thread is blocked
 * inside @c pollForResponse, which waits on a receive semaphore released by @c rxCallback whenever bytes
 * arrive. The semaphore is re-waited with the remaining timeout budget after each partial delivery, so the
 * overall timeout is measured from when the request was sent rather than per-byte-chunk received.
 *
 * All other behaviour is identical to @ref Bus::runUpdateCycleSync.
 *
 * @param error Reference to an @c Atams::Error_t variable. If the process state becomes @c Atams::ProcessState::ERROR, this will be
 *              set to the error that caused the failure; otherwise, it will be set to @c Atams::ERROR_NONE.
 *
 * @return The current @c Atams::ProcessState of the update cycle:
 *         - @c PROCESS_IN_PROGRESS: Update is ongoing and this function should be called again.
 *         - @c PROCESS_COMPLETE:    Update has finished successfully.
 *         - @c PROCESS_ERROR:       An error has occurred; check @p error for details.
 *
 * @note The update cycle must be started by calling @ref Bus::beginUpdateCycle before calling this function.
 */
Atams::ProcessState_t Bus::runUpdateCycleSyncBlocking(Atams::Error_t &error)
{
  return (stopCommsOnProcessExit(runUpdateCycleSyncCore(error, true)));
}

/**
 * @brief Progresses the asynchronous update cycle for all Nodes on the Bus (non-blocking).
 *
 * Advances the update cycle started by @ref Bus::beginUpdateCycle in asynchronous mode. This function should be called repeatedly
 * until the update cycle completes or an error occurs. Each call advances the internal state machine by a single step, such as
 * sending a request, waiting for a response with a timeout, or processing a response once received.
 *
 * In the asynchronous update cycle, each Node responds immediately to its request packet with a response packet. Node transactions
 * are handled one after another: the Bus sends a request to a Node, waits for and processes its response, then proceeds to the next Node.
 *
 * This function operates in non-blocking (polling) mode. To block the calling thread while waiting for packet transmissions
 * and responses, use @ref Bus::runUpdateCycleAsyncBlocking instead.
 *
 * @param error Reference to an @c Atams::Error_t variable. If the process state becomes @c Atams::ProcessState::ERROR, this will be
 *              set to the error that caused the failure; otherwise, it will be set to @c Atams::ERROR_NONE.
 *
 * @return The current @c Atams::ProcessState of the update cycle:
 *         - @c PROCESS_IN_PROGRESS: Update is ongoing and this function should be called again.
 *         - @c PROCESS_COMPLETE:    Update has finished successfully.
 *         - @c PROCESS_ERROR:       An error has occurred; check @p error for details.
 *
 * @note The update cycle must be started by calling @ref Bus::beginUpdateCycle before calling this function.
 */
Atams::ProcessState_t Bus::runUpdateCycleAsync(Atams::Error_t &error)
{
  return (stopCommsOnProcessExit(runUpdateCycleAsyncCore(error, false)));
}

/**
 * @brief Progresses the asynchronous update cycle for all Nodes on the Bus (blocking).
 *
 * Blocking variant of @ref Bus::runUpdateCycleAsync. The calling thread is blocked inside
 * @c pollForResponse, which waits on a receive semaphore released by @c rxCallback whenever bytes arrive.
 * The semaphore is re-waited with the remaining timeout budget after each partial delivery, so the overall
 * timeout is measured from when the request was sent rather than per-byte-chunk received.
 *
 * All other behaviour is identical to @ref Bus::runUpdateCycleAsync.
 *
 * @param error Reference to an @c Atams::Error_t variable. If the process state becomes @c Atams::ProcessState::ERROR, this will be
 *              set to the error that caused the failure; otherwise, it will be set to @c Atams::ERROR_NONE.
 *
 * @return The current @c Atams::ProcessState of the update cycle:
 *         - @c PROCESS_IN_PROGRESS: Update is ongoing and this function should be called again.
 *         - @c PROCESS_COMPLETE:    Update has finished successfully.
 *         - @c PROCESS_ERROR:       An error has occurred; check @p error for details.
 *
 * @note The update cycle must be started by calling @ref Bus::beginUpdateCycle before calling this function.
 */
Atams::ProcessState_t Bus::runUpdateCycleAsyncBlocking(Atams::Error_t &error)
{
  return (stopCommsOnProcessExit(runUpdateCycleAsyncCore(error, true)));
}

/**
 * @brief Progresses the update cycle for a single Node on the Bus (non-blocking).
 *
 * Advances the update cycle started by @ref Bus::beginSingleNodeUpdateCycle. This function should be called repeatedly
 * until the update cycle completes or an error occurs. Each call advances the internal state machine by a single step,
 * such as sending a request, waiting for a response with a timeout, or processing a received response.
 *
 * For single-node updates, the Bus sends a request packet to the Node passed to @ref Bus::beginSingleNodeUpdateCycle,
 * waits for and processes its response, and then completes the cycle.
 *
 * This function operates in non-blocking (polling) mode. To block the calling thread while waiting for packet transmissions
 * and responses, use @ref Bus::runSingleNodeUpdateCycleBlocking instead.
 *
 * @param error Reference to an @c Atams::Error_t variable. If the process state becomes @c Atams::ProcessState::ERROR,
 *              this will be set to the error that caused the failure; otherwise, it will be set to @c Atams::ERROR_NONE.
 *
 * @return The current @c Atams::ProcessState_t of the update cycle:
 *         - @c PROCESS_IN_PROGRESS: Update is ongoing and this function should be called again.
 *         - @c PROCESS_COMPLETE:    Update has finished successfully.
 *         - @c PROCESS_ERROR:       An error has occurred; check @p error for details.
 *
 * @note The update cycle must be started by calling @ref Bus::beginSingleNodeUpdateCycle before calling this function.
 */
Atams::ProcessState_t Bus::runSingleNodeUpdateCycle(Atams::Error_t &error)
{
  return (stopCommsOnProcessExit(runSingleNodeUpdateCycleCore(error, false)));
}

/**
 * @brief Progresses the update cycle for a single Node on the Bus (blocking).
 *
 * Blocking variant of @ref Bus::runSingleNodeUpdateCycle. The calling thread is blocked inside
 * @c pollForResponse, which waits on a receive semaphore released by @c rxCallback whenever bytes arrive.
 * The semaphore is re-waited with the remaining timeout budget after each partial delivery, so the overall
 * timeout is measured from when the request was sent rather than per-byte-chunk received.
 *
 * All other behaviour is identical to @ref Bus::runSingleNodeUpdateCycle.
 *
 * @param error Reference to an @c Atams::Error_t variable. If the process state becomes @c Atams::PROCESS_ERROR,
 *              this will be set to the error that caused the failure; otherwise, it will be set to @c Atams::ERROR_NONE.
 *
 * @return The current @c Atams::ProcessState_t of the update cycle:
 *         - @c PROCESS_IN_PROGRESS: Update is ongoing and this function should be called again.
 *         - @c PROCESS_COMPLETE:    Update has finished successfully.
 *         - @c PROCESS_ERROR:       An error has occurred; check @p error for details.
 *
 * @note The update cycle must be started by calling @ref Bus::beginSingleNodeUpdateCycle before calling this function.
 */
Atams::ProcessState_t Bus::runSingleNodeUpdateCycleBlocking(Atams::Error_t &error)
{
  return (stopCommsOnProcessExit(runSingleNodeUpdateCycleCore(error, true)));
}

/**
 * @brief Processes all response packets received during the last update cycle.
 *
 * This function should be called after a Bus Update Cycle is complete (run with @ref Bus::runUpdateCycleSync, 
 * or @ref Bus::runUpdateCycleAsync). It processes the Response Buffers for all registered Nodes by calling 
 * @ref Node::processResponseBuffer on each Node, moving received data into variable storage and updating 
 * write acknowledgement and new data ready flags.
 *
 * @return An @c Atams::Error_t code:
 *         - @c ERROR_NONE                     If all response buffers were processed successfully and no bus errors occurred.
 *         - @c ERROR_PROCESS_IN_PROGRESS If the synchronous update cycle is still in progress (not related to a Node).
 *         - Otherwise, the first error code encountered while processing a Node's response buffer (other Nodes may also have errors).
 *
 * @note This function must be called after every synchronous and asynchronous update cycle. Single Node update cycles process
 *       their Node's response themselves, so this function does not need to be called after them.
 *
 * @attention If this function returns an error other than @c Atams::ERROR_PROCESS_IN_PROGRESS, it corresponds to the first Node 
 *            on the Bus that experienced a bus error during the update cycle. Other Nodes may also have experienced errors. To check 
 *            for errors on individual Nodes, call @ref Node::getBusError on each Node after calling this function.
 */
Atams::Error_t Bus::processResponseBuffers(void)
{
  if (updateProcessHandler_.getProcessState() == Atams::PROCESS_IN_PROGRESS) 
  {
    return (Atams::ERROR_PROCESS_IN_PROGRESS); /* Early Return */
  }

  Atams::Error_t firstError {Atams::ERROR_NONE};

  for (Atams::Node *&nodePtr : nodePtrs_)
  {
    if (nodePtr != nullptr) 
    {
      Atams::Node         &node          {*nodePtr};     
      NodeCallbackHandler &nodeCallbacks {node};

      nodeCallbacks.processResponseBuffer();
      
      if (!firstError) firstError = node.getBusError();
    }
  }

  return (firstError);
}

/**
 * @brief  Gets the number of received byte blocks dropped because the Bus receive buffer was full.
 *
 * @return The overflow count since the Bus was constructed.
 *
 * @note   An overflow shows up as Node response timeouts. If this count rises, increase
 *         HubPlatform::CIRCULAR_BUFFER_SIZE or call the update cycle more often.
 */
uint32_t Bus::getRxOverflowCount(void)
{
  return (circularBuffer_.getOverflowCount());
}

/**
 * @brief Begins the Node configuration process for a single device.
 *
 * Prepares the Bus to adjust configuration values in the Universal Data Block of a Node device, including Node ID, communications
 * bitrate, and watchdog period. This function only sets internal states and begins reception on the bus peripheral; the configuration
 * process itself is progressed through repeated calls to @ref Bus::updateSetNodeConfigProcess.
 *
 * The user must provide the current Node ID and the new Node ID to set, along with other configuration parameters, in the 
 * @c NodeConfig_t structure. Atams Nodes default to @c NODE_ID_UNCONFIGURED if configuration has never been set, allowing new Nodes
 * to be added to the bus one at a time and reconfigured before adding the next Node.
 *
 * @param userConfig Structure containing the current Node ID, desired Node ID, and other configuration parameters.
 *
 * @retval @c ERROR_NONE                     Configuration process started successfully.
 * @retval @c ERROR_PROCESS_IN_PROGRESS      A Bus process (initialisation, configuration or update cycle) is currently in progress; try again when the Bus is idle.
 * @retval @c ERROR_NODE_ID_INVALID          The current or new Node ID is @c NODE_ID_HUB, which a Node can never use.
 * @retval @c ERROR_BITRATE_OPTION_INVALID   The bitrate option is above @c BITRATE_OPTION_9.
 * @retval @c ERROR_PLATFORM                 Failed to start data reception on the platform bus peripheral.
 */
Atams::Error_t Bus::beginSetNodeConfigProcess(const Atams::NodeConfig_t &userConfig)
{
  if (isAnyProcessInProgress())
  {
    return (Atams::ERROR_PROCESS_IN_PROGRESS); /* Early Return */
  }

  if ((userConfig.currentNodeID == Atams::NODE_ID_HUB) ||
      (userConfig.newNodeID     == Atams::NODE_ID_HUB) )
  {
    return (Atams::ERROR_NODE_ID_INVALID); /* Early Return */
  }

  if (userConfig.bitrateOption > Atams::BITRATE_OPTION_9)
  {
    return (Atams::ERROR_BITRATE_OPTION_INVALID); /* Early Return */
  }

  if (BusPeripheral::startComms() == false)
  {
    return (Atams::ERROR_PLATFORM); /* Early Return */
  }

  userConfigToSet_ = userConfig;
  dummyNode_.setNodeID(userConfig.currentNodeID);
  configUpdateProcessHandler_.readyProcess();
  configUpdateProcessHandler_.specificState  = Bus::ConfigUpdateState::START;
  configUpdateProcessHandler_.activeNodePtr  = &dummyNode_;
  dummyNode_.clearAllRequestPatterns();

  return (Atams::ERROR_NONE);
}

/**
 * @brief Progresses the Node configuration process for a single device.
 *
 * Advances the configuration sequence started by @ref Bus::beginSetNodeConfigProcess. This function should be called repeatedly
 * until the configuration process completes or an error occurs. Each call advances the internal state machine by a single step,
 * such as validating the Node's Atams version, writing configuration data, storing it to non-volatile memory, or verifying the result.
 *
 * Before any configuration data is written, the Node's Atams version is read and compared against the Hub's. If they do not match,
 * the process terminates with @c Atams::ERROR_ATAMS_VERSION_MISMATCH and the Node is left unchanged, as its configuration variables
 * may not be compatible with this Hub.
 *
 * The configuration process adjusts values in the Universal Data Block of the Node, including Node ID, communications bitrate,
 * and watchdog period. The user must provide the current and desired Node IDs, as well as other parameters, in the @c NodeConfig_t structure.
 *
 * @param error Reference to an @c Atams::Error_t variable. If the process state becomes @c Atams::PROCESS_ERROR, this will be
 *              set to the error that caused the failure; otherwise, it will be set to @c Atams::ERROR_NONE.
 *
 * @return The current @c Atams::ProcessState_t of the configuration process:
 *         - @c PROCESS_IN_PROGRESS: Configuration is ongoing and this function should be called again.
 *         - @c PROCESS_COMPLETE:    Configuration has finished successfully.
 *         - @c PROCESS_ERROR:       An error has occurred; check @p error for details.
 *
 * @note The configuration process must be started by calling @ref Bus::beginSetNodeConfigProcess before calling this function.
 *       New Nodes default to @c NODE_ID_UNCONFIGURED if configuration has never been set, allowing them to be added and reconfigured one at a time.
 */
Atams::ProcessState_t Bus::updateSetNodeConfigProcess(Atams::Error_t &error)
{
  Bus::ProcessHandler<Bus::ConfigUpdateState> &process           {configUpdateProcessHandler_};
  const Atams::ProcessState_t                 &processState      {process.getProcessState()};
  Atams::ProcessState_t                        subProcessState   {Atams::PROCESS_IN_PROGRESS};
  Bus::ConfigUpdateState                      &configUpdateState {process.specificState};
  Atams::Error_t                               stepError         {Atams::ERROR_NONE};
  bool                                         dataIsValid       {false};

  if (processState != Atams::PROCESS_IN_PROGRESS)
  {
    error = process.getError();
    return (processState); /* Early Return */
  }

  /* Cycle error not checked here - missed responses are expected (e.g. during flash writes) and handled by the
     sub-processes, which report the Node's bus error from the cycle if data they need never arrives */
  if ((configUpdateState != Bus::ConfigUpdateState::START               ) &&
      (runSingleNodeUpdateCycleCore(stepError, false) == Atams::PROCESS_IN_PROGRESS) )
  {
    error = process.getError();
    return (processState); /* Early Return */
  }

  switch (configUpdateState)
  {
    case Bus::ConfigUpdateState::START:
      stepError = dummyNode_.init(s_dummyMemoryMap);
      if (stepError) process.terminate(stepError);
      else           beginSetConfigValidateVersion();
      break;
    case Bus::ConfigUpdateState::VALIDATE_ATAMS_VERSION:
      subProcessState = nodeProcessHandler_.updateValidateAtamsVersion(stepError, dataIsValid);
      if      (dataIsValid     == true)                    beginSetConfigWrite();
      else if (subProcessState == Atams::PROCESS_COMPLETE) process.terminate(Atams::ERROR_ATAMS_VERSION_MISMATCH);
      else if (subProcessState == Atams::PROCESS_ERROR)    process.terminate(stepError);
      break;
    case Bus::ConfigUpdateState::WRITE_CONFIG:
      subProcessState = nodeProcessHandler_.updateSetNodeConfig(stepError);
      if      (subProcessState == Atams::PROCESS_COMPLETE) beginSetConfigStore();
      else if (subProcessState == Atams::PROCESS_ERROR)    process.terminate(stepError);
      break;
    case Bus::ConfigUpdateState::STORE_CONFIG:
      subProcessState = nodeProcessHandler_.updateStoreAll(stepError);
      if      (subProcessState == Atams::PROCESS_COMPLETE) process.setProcessComplete();
      else if (subProcessState == Atams::PROCESS_ERROR)    process.terminate(stepError);
      break;
    case Bus::ConfigUpdateState::COMPLETE:
    case Bus::ConfigUpdateState::ERROR:
      /* Do Nothing - Transitions handled by ProcessHandler */
      break;
    default:
      process.terminate(Atams::ERROR_INVALID_CASE);
      break;
  }

  /* Only start a cycle if this step queued a request - avoids sending header-only packets */
  if ((processState == Atams::PROCESS_IN_PROGRESS) &&
      (nodeHasQueuedRequestData(dummyNode_)       ) )
  {
    static_cast<void>(beginSingleNodeUpdateCyclePrivate(dummyNode_));
  }

  error = process.getError();

  return (stopCommsOnProcessExit(process.getProcessState()));
}

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

Atams::ProcessState_t Bus::runUpdateCycleSyncCore(Atams::Error_t &error, const bool blocking)
{
  Bus::ProcessHandler<Bus::UpdateState> &process       {updateProcessHandler_};
  const Atams::ProcessState_t           &processState  {process.getProcessState()};
  Bus::UpdateState                      &updateState   {process.specificState};
  Atams::Node                          *&activeNodePtr {process.activeNodePtr};
  Bus::PollResult                        rxPollResult  {Bus::PollResult::WAITING};
  Bus::TransmitResult                    txResult      {Bus::TransmitResult::WAITING};

  /* Nothing to progress - report the stored state without the null check below overwriting it */
  if (processState != Atams::PROCESS_IN_PROGRESS)
  {
    error = process.getError();
    return (processState); /* Early Return */
  }

  if (lockCycleType(UpdateCycleType::SYNC)) process.terminate(Atams::ERROR_UPDATE_CYCLE_TYPE);

  activeNodePtr = getUpdateNodePtr();

  if (activeNodePtr == nullptr) process.terminate(Atams::ERROR_NULLPTR);

  HubPlatform::BusPeripheral::update();

  switch (updateState)
  {
    case Bus::UpdateState::SEND_REQUESTS:
      circularBuffer_.discardContents();

      txResult = pollForRequestTransmit(*activeNodePtr, process, Atams::MESSAGE_REQUEST_SYNCED, blocking);

      /* A skipped Node still hears the Sync Packet and sends a sync mismatch abort, so it doesn't hold up response collection */
      if (((txResult                 == Bus::TransmitResult::SENT   ) ||
           (txResult                 == Bus::TransmitResult::SKIPPED) ) &&
          (tryNodeIncrementUpdate() == false                         ) )
      {
        /* Tried straight away, as the caller's next run call may be a long time away */
        updateState = Bus::UpdateState::SEND_SYNC;
        if (pollForSyncTransmit(process, blocking) == Bus::TransmitResult::SENT) updateState = Bus::UpdateState::COLLECT_RESPONSES;
      }
      break;
    case Bus::UpdateState::SEND_SYNC:
      if (pollForSyncTransmit(process, blocking) == Bus::TransmitResult::SENT) updateState = Bus::UpdateState::COLLECT_RESPONSES;
      break;
    case Bus::UpdateState::COLLECT_RESPONSES:
      rxPollResult = pollForResponse(nullptr, blocking);

      /* A timeout has already reported ERROR_RESPONSE_TIMEOUT on each Node without a response. The cycle still completes,
       * as with an asynchronous cycle, and processResponseBuffers reports the Node errors. */
      if ((rxPollResult               == Bus::PollResult::TIMEOUT) ||
          (allNodeResponsesReceived() == true                    ) )
      {
        process.setProcessComplete();
      }
      break;
    case Bus::UpdateState::COMPLETE:
    case Bus::UpdateState::ERROR:
      /* Do Nothing - Transitions handled by ProcessHandler */
      break;
    default:
      process.terminate(Atams::ERROR_INVALID_CASE);
      break;
  }

  error = process.getError();

  return (processState);
}

Atams::ProcessState_t Bus::runUpdateCycleAsyncCore(Atams::Error_t &error, const bool blocking)
{
  Bus::ProcessHandler<Bus::UpdateState> &process       {updateProcessHandler_};
  const Atams::ProcessState_t           &processState  {process.getProcessState()};
  Bus::UpdateState                      &updateState   {process.specificState};
  Atams::Node                          *&activeNodePtr {process.activeNodePtr};
  Bus::PollResult                        rxPollResult  {Bus::PollResult::WAITING};
  Bus::TransmitResult                    txResult      {Bus::TransmitResult::WAITING};

  /* Nothing to progress - report the stored state without the null check below overwriting it */
  if (processState != Atams::PROCESS_IN_PROGRESS)
  {
    error = process.getError();
    return (processState); /* Early Return */
  }

  if (lockCycleType(UpdateCycleType::ASYNC)) process.terminate(Atams::ERROR_UPDATE_CYCLE_TYPE);

  activeNodePtr = getUpdateNodePtr();

  if (activeNodePtr == nullptr) process.terminate(Atams::ERROR_NULLPTR);

  HubPlatform::BusPeripheral::update();

  switch (updateState)
  {
    case Bus::UpdateState::SEND_REQUESTS:
      txResult = pollForRequestTransmit(*activeNodePtr, process, Atams::MESSAGE_REQUEST, blocking);

      if      (txResult == Bus::TransmitResult::SENT   ) updateState = Bus::UpdateState::COLLECT_RESPONSES;
      else if (txResult == Bus::TransmitResult::SKIPPED) triggerNextRequestAsync();
      break;
    case Bus::UpdateState::COLLECT_RESPONSES:
      rxPollResult = pollForResponse(activeNodePtr, blocking);

      if (rxPollResult != Bus::PollResult::WAITING) triggerNextRequestAsync();
      break;
    case Bus::UpdateState::COMPLETE:
    case Bus::UpdateState::ERROR:
      /* Do Nothing - Transitions handled by ProcessHandler */
      break;
    default:
      process.terminate(Atams::ERROR_INVALID_CASE);
      break;
  }

  error = process.getError();

  return (processState);
}

Atams::ProcessState_t Bus::runSingleNodeUpdateCycleCore(Atams::Error_t &error, const bool blocking)
{
  Bus::ProcessHandler<Bus::UpdateState> &process       {singleNodeUpdateProcessHandler_};
  const Atams::ProcessState_t           &processState  {process.getProcessState()};
  Bus::UpdateState                      &updateState   {process.specificState};
  Atams::Node                          *&activeNodePtr {process.activeNodePtr};
  Bus::PollResult                        rxPollResult  {Bus::PollResult::WAITING};
  Bus::TransmitResult                    txResult      {Bus::TransmitResult::WAITING};

  /* Nothing to progress - report the stored state without the null check below overwriting it */
  if (processState != Atams::PROCESS_IN_PROGRESS)
  {
    error = process.getError();
    return (processState); /* Early Return */
  }

  if (activeNodePtr == nullptr) process.terminate(Atams::ERROR_NULLPTR);

  HubPlatform::BusPeripheral::update();

  switch (updateState)
  {
    case Bus::UpdateState::SEND_REQUESTS:
      txResult = pollForRequestTransmit(*activeNodePtr, process, Atams::MESSAGE_REQUEST, blocking);

      /* No other Node to carry on with, so a skipped request ends the cycle */
      if      (txResult == Bus::TransmitResult::SENT   ) updateState = Bus::UpdateState::COLLECT_RESPONSES;
      else if (txResult == Bus::TransmitResult::SKIPPED) process.terminate(Atams::ERROR_ENCODE);
      break;

    case Bus::UpdateState::COLLECT_RESPONSES:
      rxPollResult = pollForResponse(activeNodePtr, blocking);

      if (rxPollResult != Bus::PollResult::WAITING)
      {
        static_cast<NodeCallbackHandler&>(*activeNodePtr).processResponseBuffer();

        const Atams::Error_t busError {activeNodePtr->getBusError()};

        if (busError) process.terminate(busError);
        else          process.setProcessComplete();
      }
      break;

    case Bus::UpdateState::COMPLETE:
    case Bus::UpdateState::ERROR:
      /* Do Nothing - Transitions handled by ProcessHandler */
      break;
    default:
      process.terminate(Atams::ERROR_INVALID_CASE);
      break;
  }

  error = process.getError();

  return (processState);
}

Atams::Error_t Bus::lockCycleType(const UpdateCycleType type)
{
  if (cycleType_ == UpdateCycleType::NONE) cycleType_ = type;

  return ((cycleType_ == type) ? Atams::ERROR_NONE : Atams::ERROR_UPDATE_CYCLE_TYPE);
}

void Bus::validateNodeUniversalBlock(Node &node)
{
  Bus::ProcessHandler<Bus::InitState> &process {initProcessHandler_};

  uint16_t             maxPacketSize {0U};
  NodeCallbackHandler &nodeCallbacks {node};
  const Atams::Error_t genInfoError  {node.validateGenInfo()};

  if (genInfoError != Atams::ERROR_NONE)
  {
    process.terminate(genInfoError);
  }
  else if (node.getVar(BlockUniversal::VAR_MAX_BUS_PACKET_SIZE, maxPacketSize) != Atams::ERROR_NONE)
  {
    process.terminate(Atams::ERROR_MEMORY_MAP);
  }
  else if (maxPacketSize < Atams::MINIMUM_MAXIMUM_BUS_PACKET_SIZE_PRE_FRAMING)
  {
    process.terminate(Atams::ERROR_NODE_PACKET_SIZE);
  }
  else
  {
    nodeCallbacks.setNodeMaxPacketSize(maxPacketSize);
    startNextNodeInit();
  }
}

bool Bus::isAnyProcessInProgress(void)
{
  return ((updateProcessHandler_.getProcessState()           == Atams::PROCESS_IN_PROGRESS) ||
          (singleNodeUpdateProcessHandler_.getProcessState() == Atams::PROCESS_IN_PROGRESS) ||
          (initProcessHandler_.getProcessState()             == Atams::PROCESS_IN_PROGRESS) ||
          (configUpdateProcessHandler_.getProcessState()     == Atams::PROCESS_IN_PROGRESS) );
}

bool Bus::safeToRemoveNode(void)
{
  return (!isAnyProcessInProgress());
}

/* Only called when no process is in progress. The update handlers are also reset so a run call made without a successful
   begin reports ERROR_INIT_ORDER, rather than the result of the last update cycle. */
void Bus::invalidateBusInit(void)
{
  initProcessHandler_.invalidate(Atams::ERROR_INIT_ORDER);
  updateProcessHandler_.invalidate(Atams::ERROR_INIT_ORDER);
  singleNodeUpdateProcessHandler_.invalidate(Atams::ERROR_INIT_ORDER);
}

bool Bus::anyBusInitInvalid(void)
{
  bool busInitInvalid {false};

  for (Atams::Node *&nodePtr : nodePtrs_)
  {
    if ((nodePtr != nullptr) && static_cast<NodeCallbackHandler&>(*nodePtr).getBusInitInvalid())
    {
      busInitInvalid = true;
      break;
    }
  }

  return (busInitInvalid);
}

bool Bus::findNodeOnBus(Node &node)
{
  bool nodeFound {false};

  for (Node *&nodePtr : nodePtrs_)
  {    
    if (nodePtr == &node) nodeFound = true;
  }

  return (nodeFound);
}

Atams::Error_t Bus::beginUpdateCyclePrivate(void)
{
  if ((updateProcessHandler_.getProcessState()           == Atams::PROCESS_IN_PROGRESS) ||
      (singleNodeUpdateProcessHandler_.getProcessState() == Atams::PROCESS_IN_PROGRESS) )
  {
    return (Atams::ERROR_PROCESS_IN_PROGRESS); /* Early Return */
  }

  Atams::Error_t error {Atams::ERROR_NONE};

  for (Node *&nodePtr : nodePtrs_)
  {
    if ((nodePtr != nullptr          ) &&
        (error   == Atams::ERROR_NONE) )
    {
      error = static_cast<NodeCallbackHandler&>(*nodePtr).snapshotRequestPacket();
    }
  }

  if (error == Atams::ERROR_NONE)
  {
    clearAllBusErrors();
    clearAllNewResponsesReady();
    circularBuffer_.discardContents();
    updateNodeIndex_ = 0U;
    cycleType_       = UpdateCycleType::NONE;
    activeSyncCount_++;
    updateProcessHandler_.readyProcess();
    updateProcessHandler_.specificState = Bus::UpdateState::SEND_REQUESTS;
  }

  return (error);
}

Atams::Error_t Bus::beginSingleNodeUpdateCyclePrivate(Atams::Node &node)
{
  if ((updateProcessHandler_.getProcessState()           == Atams::PROCESS_IN_PROGRESS) ||
      (singleNodeUpdateProcessHandler_.getProcessState() == Atams::PROCESS_IN_PROGRESS) )
  {
    return (Atams::ERROR_PROCESS_IN_PROGRESS); /* Early Return */
  }

  Atams::Error_t error {Atams::ERROR_NONE};
  
  error = static_cast<NodeCallbackHandler&>(node).snapshotRequestPacket();

  if (error == Atams::ERROR_NONE)
  {
    static_cast<NodeCallbackHandler&>(node).clearBusError();
    static_cast<NodeCallbackHandler&>(node).clearAbortDetails();
    static_cast<NodeCallbackHandler&>(node).clearNewResponseReady();
    circularBuffer_.discardContents();
    activeSyncCount_++;
    singleNodeUpdateProcessHandler_.activeNodePtr = &node;
    singleNodeUpdateProcessHandler_.readyProcess();
    singleNodeUpdateProcessHandler_.specificState = Bus::UpdateState::SEND_REQUESTS;
  }

  return (error);
}

bool Bus::nodeHasQueuedRequestData(Atams::Node &node)
{
  return (node.getRequestPacketLength() > Atams::PACKET_HEADER_SIZE);
}

/* Checks every process, as a run function called for a process that was never started must not stop the reception
 * another process is using */
Atams::ProcessState_t Bus::stopCommsOnProcessExit(const Atams::ProcessState_t processState)
{
  if (isAnyProcessInProgress() == false)
  {
    BusPeripheral::stopComms();
  }

  return (processState);
}

void Bus::clearAllBusErrors(void)
{
  for (Node *&nodePtr : nodePtrs_)
  {
    if (nodePtr != nullptr) 
    {
      static_cast<NodeCallbackHandler*>(nodePtr)->clearBusError();
      static_cast<NodeCallbackHandler*>(nodePtr)->clearAbortDetails();
    }
  }
}

Bus::TransmitResult Bus::pollForRequestTransmit(Atams::Node                &node,
                                                Bus::ProcessHandlerBase    &process,
                                                const Atams::MessageType_t  requestType,
                                                const bool                  blocking)
{
  if (!awaitTxReady(process, blocking)) return (Bus::TransmitResult::WAITING); /* Early Return */
  if (process.getError())               return (Bus::TransmitResult::FAILED);  /* Early Return */

  Atams::NodeCallbackHandler &nodeCallbacks {node};
  uint16_t                    rawLength     {0U};

  nodeCallbacks.getRequestPacket(requestType,
                                 activeSyncCount_,
                                 rawTxBuffer_,
                                 rawLength);

  if (encodeBusPacket(rawTxBuffer_,
                      rawLength,
                      encodedBuffer_,
                      sizeof(encodedBuffer_),
                      encodedLength_) != Atams::ERROR_NONE)
  {
    nodeCallbacks.reportBusError(Atams::ERROR_ENCODE);
    return (Bus::TransmitResult::SKIPPED); /* Early Return */
  }

  return (doTransmit(process) ? Bus::TransmitResult::SENT : Bus::TransmitResult::FAILED);
}

Bus::TransmitResult Bus::pollForSyncTransmit(Bus::ProcessHandlerBase &process, const bool blocking)
{
  if (!awaitTxReady(process, blocking)) return (Bus::TransmitResult::WAITING); /* Early Return */
  if (process.getError())               return (Bus::TransmitResult::FAILED);  /* Early Return */

  syncBuffer_[HEADER_INDEX_NODE_ID]  = NODE_ID_HUB;
  syncBuffer_[HEADER_INDEX_MSG_TYPE] = Atams::MESSAGE_SYNC;
  syncBuffer_[HEADER_INDEX_SYNC]     = activeSyncCount_;

  if (encodeBusPacket(syncBuffer_,
                      PACKET_HEADER_SIZE,
                      encodedBuffer_,
                      sizeof(encodedBuffer_),
                      encodedLength_) != Atams::ERROR_NONE)
  {
    process.terminate(Atams::ERROR_ENCODE);
    return (Bus::TransmitResult::FAILED); /* Early Return */
  }

  /* Nodes respond only to the Sync Packet, so the buffer holds only the Hub's own echoes until it is sent */
  circularBuffer_.discardContents();

  return (doTransmit(process) ? Bus::TransmitResult::SENT : Bus::TransmitResult::FAILED);
}

bool Bus::awaitTxReady(Bus::ProcessHandlerBase &process, const bool blocking)
{
  if (HubPlatform::BusPeripheral::transmitReady()) return (true); /* Early Return */

  uint32_t elapsedTime {HubPlatform::getMillis() - lastTransmitTime_};

  if (elapsedTime >= HubPlatform::BUS_TRANSMIT_TIMEOUT) 
  { 
    process.terminate(Atams::ERROR_PLATFORM);   
  }
  else if (blocking)
  {
    /* The fast path above doesn't consume the release of a transmission it saw complete, so a wait can
     * return on that old release while the current transmission is still in progress: wait again. */
    while ((!HubPlatform::BusPeripheral::transmitReady()) && (elapsedTime < HubPlatform::BUS_TRANSMIT_TIMEOUT))
    {
      txSemaphore_.waitWithTimeout(HubPlatform::BUS_TRANSMIT_TIMEOUT - elapsedTime);

      elapsedTime = HubPlatform::getMillis() - lastTransmitTime_;
    }

    if (!HubPlatform::BusPeripheral::transmitReady())
    {
      process.terminate(Atams::ERROR_PLATFORM);
    }
  }
  else
  {
    return (false); /* Early Return */
  }

  return (true);
}

/* Returns false if the transmission failed to start, after terminating the process */
bool Bus::doTransmit(Bus::ProcessHandlerBase &process)
{
  const bool transmitStarted {HubPlatform::BusPeripheral::transmit(encodedBuffer_, encodedLength_)};

  if (transmitStarted == false) process.terminate(Atams::ERROR_PLATFORM);

  lastTransmitTime_ = HubPlatform::getMillis();

  return (transmitStarted);
}

void Bus::reportTimeoutOnMissingResponses(void)
{
  for (Node *&nodePtr : nodePtrs_)
  {
    if (nodePtr != nullptr)
    {
      NodeCallbackHandler &nodeCallbacks {*nodePtr};

      if (nodeCallbacks.isNewResponseReady() == false) nodeCallbacks.reportBusError(Atams::ERROR_RESPONSE_TIMEOUT);
    }
  }
}

/* expectedNodePtr is the only Node whose response is accepted, or nullptr to accept a response from any Node on the Bus.
 * The timeout runs from the last transmission, so a Sync cycle allows BUS_RESPONSE_TIMEOUT for every Node to respond. */
Bus::PollResult Bus::pollForResponse(Atams::Node * const expectedNodePtr,
                                     const bool          blocking)
{
  Bus::PollResult result {Bus::PollResult::WAITING};

  do
  {
    uint32_t currentTime {HubPlatform::getMillis()};
    uint32_t elapsedTime {currentTime - lastTransmitTime_};

    const CircularBuffer::Error_t bufferStatus {circularBuffer_.getPacket(rxBuffer_, sizeof(rxBuffer_), rxLength_)};

    const bool packetTaken {(bufferStatus == CircularBuffer::ERROR_NONE           ) || 
                            (bufferStatus == CircularBuffer::ERROR_PACKET_TOO_LONG) };

    if ((bufferStatus == CircularBuffer::ERROR_NONE) && validateAndStoreResponsePacket(expectedNodePtr))
    {
      result = Bus::PollResult::READY;
      break;
    }

    if (elapsedTime >= HubPlatform::BUS_RESPONSE_TIMEOUT)
    {
      if (expectedNodePtr != nullptr) static_cast<NodeCallbackHandler&>(*expectedNodePtr).reportBusError(Atams::ERROR_RESPONSE_TIMEOUT);
      else                            reportTimeoutOnMissingResponses();

      result = Bus::PollResult::TIMEOUT;
      break;
    }

    /* A packet that wasn't the response (e.g. the Hub's own echo) may have others behind it, already
     * buffered, whose receive releases collapsed into one: check them before waiting */
    if (blocking && !packetTaken)
    {
      uint32_t remainingTime {HubPlatform::BUS_RESPONSE_TIMEOUT - elapsedTime};
      rxSemaphore_.waitWithTimeout(remainingTime);
    }

  } while (blocking);

  return (result);
}

void Bus::rxCallback(uint8_t *rxBufferPtr, const uint16_t rxBufferLength)
{
  static_cast<void>(circularBuffer_.pushHead(rxBufferPtr, rxBufferLength));
  rxSemaphore_.release();
}

void Bus::txCallback(void)
{
  txSemaphore_.release();
}

Atams::Node * Bus::findNodeWithMatchingID(const uint8_t nodeID)
{
  Node * nodeWithID {nullptr};

  for (Node *&nodePtr : nodePtrs_)
  {    
    if ((nodePtr              != nullptr) &&
        (nodePtr->getNodeID() == nodeID ) ) nodeWithID = nodePtr;
  }

  return (nodeWithID);
}

/* Only responses are taken: the Hub's own packets (echoes) and responses from Nodes this cycle isn't waiting for are dropped.
 * A wrong sync count is a late response from an earlier cycle. It is dropped without an error so the wait continues
 * for this cycle's response, as ending the wait would leave that response to arrive late in the next cycle. */
bool Bus::validateAndStoreResponsePacket(Atams::Node * const expectedNodePtr)
{
  bool packetValid {false};

  if (decodeBusPacket(rxBuffer_,
                      rxLength_,
                      decodedBuffer_,
                      sizeof(decodedBuffer_),
                      decodedLength_) == Atams::ERROR_NONE)
  {
    const uint8_t              packetNodeID    {decodedBuffer_[HEADER_INDEX_NODE_ID]};
    const uint8_t              packetSyncCount {decodedBuffer_[HEADER_INDEX_SYNC]};
    const Atams::MessageType_t messageType     {static_cast<MessageType_t>(decodedBuffer_[HEADER_INDEX_MSG_TYPE])};
    Atams::Node * const        nodePtr         {(expectedNodePtr != nullptr) ? expectedNodePtr : findNodeWithMatchingID(packetNodeID)};

    if (((messageType == Atams::MESSAGE_RESPONSE) || (messageType == Atams::MESSAGE_ABORT_RESPONSE)) &&
        (packetSyncCount      == activeSyncCount_) &&
        (nodePtr              != nullptr         ) &&
        (nodePtr->getNodeID() == packetNodeID    ) )
    {
      static_cast<NodeCallbackHandler&>(*nodePtr).responseReceived(decodedBuffer_, decodedLength_);
      packetValid = true;
    }
  }

  return (packetValid);
}

Atams::Node * Bus::getUpdateNodePtr(void)
{
  Atams::Node *nodePtr {nullptr};

  if ((updateNodeIndex_ < HubPlatform::NUMBER_OF_NODES_PER_BUS) &&
      (updateNodeIndex_ < noOfNodesOnBus_                     ) ) 
  {
    nodePtr = nodePtrs_[updateNodeIndex_];
  }
  
  return (nodePtr);
}

bool Bus::allNodeResponsesReceived(void)
{
  bool allResponsesReceived {true};

  for (Node *&nodePtr : nodePtrs_)
  {    
    if (nodePtr != nullptr)
    {
      NodeCallbackHandler *callbacks {nodePtr};

      if (callbacks->isNewResponseReady() == false) 
      {
        allResponsesReceived = false;
        break;
      }
    }
  }
  
  return (allResponsesReceived);
}

void Bus::clearAllNewResponsesReady(void)
{
  for (Node *&nodePtr : nodePtrs_)
  {
    if (nodePtr != nullptr) static_cast<NodeCallbackHandler&>(*nodePtr).clearNewResponseReady();
  }
}

bool Bus::tryNodeIncrementUpdate(void)
{
  bool incrementValid {false};

  if ((updateNodeIndex_ + 1U) < noOfNodesOnBus_)
  {
    updateNodeIndex_++;
    incrementValid = true;
  }

  return (incrementValid);
}

void Bus::triggerNextRequestAsync(void)
{
  if (tryNodeIncrementUpdate() == false)
  {
    updateProcessHandler_.setProcessComplete();
  }
  else
  {
    circularBuffer_.discardContents();
    updateProcessHandler_.specificState = Bus::UpdateState::SEND_REQUESTS;
  }
}

void Bus::beginInitValidateAtamsVersion(Atams::Node &node)
{
  initProcessHandler_.specificState = Bus::InitState::VALIDATE_ATAMS_VERSION;
  nodeProcessHandler_.beginValidateAtamsVersion(node);
}

void Bus::beginInitValidateUniversalBlock(Atams::Node &node)
{
  initProcessHandler_.specificState = Bus::InitState::VALIDATE_UNIVERSAL_BLOCK;
  nodeProcessHandler_.beginReadUniversalBlock(node);
}

void Bus::startNextNodeInit(void)
{
  Bus::ProcessHandler<Bus::InitState> &process {initProcessHandler_};

  if ((initNodeIndex_ + 1U) < noOfNodesOnBus_)
  {
    initNodeIndex_++;

    process.activeNodePtr = nodePtrs_[initNodeIndex_];

    if (process.activeNodePtr == nullptr)
    {
      process.terminate(Atams::ERROR_NULLPTR);
    }
    else
    {
      beginInitValidateAtamsVersion(*process.activeNodePtr);
    }
  }
  else
  {
    process.setProcessComplete();
  }
}

void Bus::beginSetConfigValidateVersion(void)
{
  configUpdateProcessHandler_.specificState = Bus::ConfigUpdateState::VALIDATE_ATAMS_VERSION;
  nodeProcessHandler_.beginValidateAtamsVersion(dummyNode_);
}

void Bus::beginSetConfigWrite(void)
{
  configUpdateProcessHandler_.specificState = Bus::ConfigUpdateState::WRITE_CONFIG;

  /* Result discarded - an error also fails the process, so updateSetNodeConfig() reports it */
  static_cast<void>(nodeProcessHandler_.beginSetNodeConfig(dummyNode_, userConfigToSet_));
}

void Bus::beginSetConfigStore(void)
{
  configUpdateProcessHandler_.specificState = Bus::ConfigUpdateState::STORE_CONFIG;
  nodeProcessHandler_.beginStorageProcess(dummyNode_);
}

/*************************************************************************************/
/* PRIVATE HELPER STRUCT FUNCTION DEFINITIONS                                        */
/*************************************************************************************/

const Atams::ProcessState_t & Bus::ProcessHandlerBase::getProcessState(void) const
{
  return (this->processState_);
}

Atams::Error_t Bus::ProcessHandlerBase::getError(void) const
{
  return (this->error_);
}

template <typename T>
void Bus::ProcessHandler<T>::terminate(Atams::Error_t exitError)
{
  this->error_        = exitError;
  this->processState_ = Atams::PROCESS_ERROR;
  this->specificState = T::ERROR;

  if (this->activeNodePtr != nullptr)
  {
    static_cast<NodeCallbackHandler*>(this->activeNodePtr)->reportBusError(exitError);
  }
}

template <typename T>
void Bus::ProcessHandler<T>::setProcessComplete(void)
{
  this->error_        = Atams::ERROR_NONE;
  this->specificState = T::COMPLETE;
  this->processState_ = Atams::PROCESS_COMPLETE;
}

template <typename T>
void Bus::ProcessHandler<T>::readyProcess(void)
{
  this->error_        = Atams::ERROR_NONE;
  this->processState_ = Atams::PROCESS_IN_PROGRESS;
}

/* Sets the ERROR state like terminate, but without reporting a bus error to the active Node */
template <typename T>
void Bus::ProcessHandler<T>::invalidate(Atams::Error_t invalidError)
{
  this->error_        = invalidError;
  this->processState_ = Atams::PROCESS_ERROR;
  this->specificState = T::ERROR;
}


} /* End Namespace - Atams */


/**
  * @}End of File
  */
