/**
  ******************************************************************************
  * @file    Bus.hpp
  *
  * @author  D. Baines
  *
  * @brief   Public interface for an Atams Hub Bus instance.
  *
  * @details The Bus class coordinates communication and synchronisation between 
  *          the Hub and multiple Node instances. All Bus member functions must 
  *          be called from the same thread or context to ensure correct operation.
  *          Node functions (such as @c Node::setVar, @c Node::getVar, and 
  *          @c Node::setRequestPattern) may be called from other threads or
  *          contexts, provided the user has correctly filled the
  *          multi-threading/concurrency function definitions in the Platform files.
  *          The exceptions are @c Node::init and @c Node::deinit, which are not
  *          concurrency safe. They must only be called while no other thread or
  *          context is accessing the Node and no Bus process is running. The Bus
  *          initialisation process must be run again after either is used on a
  *          Node already on an initialised Bus.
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

/* Define to prevent recursive inclusion --------------------------------------------*/
#pragma once

/*************************************************************************************/
/* INCLUDES                                                                          */
/*************************************************************************************/

#include <stdint.h>

#include "../Shared/AtamsTypedefs.hpp"
#include "Developer/CircularBuffer.hpp"
#include "HubPlatform.hpp"
#include "Developer/FramingConstants.hpp"
#include "NodeActions.hpp"
#include "Node.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams {

/*************************************************************************************/
/* CLASS DEFINITIONS                                                                 */
/*************************************************************************************/

/**
 * @class Bus
 *
 * @brief Manages communication with multiple Node instances on an Atams Bus.
 *
 * The Bus class coordinates communication and synchronisation between the Hub and multiple Node instances.
 * All Bus member functions must be called from the same thread or context to ensure correct operation.
 * Node functions (such as @c Node::setVar, @c Node::getVar, and @c Node::setRequestPattern) may be called
 * from other threads or contexts, provided the user has correctly filled the multi-threading/concurrency
 * function definitions in the Platform files. The exceptions are @c Node::init and @c Node::deinit, which are
 * not concurrency safe. They must only be called while no other thread or context is accessing the Node and no
 * Bus process is running. The Bus initialisation process must be run again after either is used on a Node
 * already on an initialised Bus.
 *
 */
class   Bus :
private HubPlatform::BusPeripheral
{
  /*-- Public -----------------------------------------------------------------------*/

  public:

  /*-- Public Constants -------------------------------------------------------------*/

  /*-- Public Typedefs --------------------------------------------------------------*/

  /*-- Public Function Declarations -------------------------------------------------*/

  /* Constructor */
  explicit Bus(HubPlatform::BusPeripheral::UserData_t userData);

  /* Default Constructor */
  Bus(void) = delete;

  /* Default Destructor */
  ~Bus(void) = default;

  /* Copy Constructor */
  Bus(const Bus &other) = delete;

  /* Copy Assignment Operator */
  Bus & operator=(const Bus &other) = delete;

  /* Move Constructor */
  Bus(Bus &&other) = delete;

  /* Move Assignment Operator */
  Bus & operator=(Bus &&other) = delete;

  Atams::Error_t addNodeToBus(Node &node);

  Atams::Error_t removeNodeFromBus(Node &node);

  Atams::Error_t beginBusInitProcess(void);

  Atams::ProcessState_t updateBusInitProcess(Atams::Error_t &error);

  Atams::ProcessState_t getBusInitState(Atams::Error_t &error);

  Atams::Error_t beginUpdateCycle(void);

  Atams::Error_t beginSingleNodeUpdateCycle(Atams::Node &node);

  Atams::ProcessState_t runUpdateCycleSync(Atams::Error_t &error);

  Atams::ProcessState_t runUpdateCycleSyncBlocking(Atams::Error_t &error);

  Atams::ProcessState_t runUpdateCycleAsync(Atams::Error_t &error);

  Atams::ProcessState_t runUpdateCycleAsyncBlocking(Atams::Error_t &error);

  Atams::ProcessState_t runSingleNodeUpdateCycle(Atams::Error_t &error);

  Atams::ProcessState_t runSingleNodeUpdateCycleBlocking(Atams::Error_t &error);

  Atams::Error_t processResponseBuffers(void);

  uint32_t getRxOverflowCount(void);

  Atams::Error_t beginSetNodeConfigProcess(const Atams::NodeConfig_t &userConfig);

  Atams::ProcessState_t updateSetNodeConfigProcess(Atams::Error_t &error);

  /*-- Private ----------------------------------------------------------------------*/

  private:

  /*-- Private Constants ------------------------------------------------------------*/

  static inline constexpr uint32_t SET_CONFIG_BUS_TIMEOUT = 100U;
  static inline constexpr uint32_t MAX_CONFIG_RETRIES     = 10U;

  /*-- Private Typedefs -------------------------------------------------------------*/

  enum class InitState: uint8_t
  {
    START                    = 0U,
    VALIDATE_ATAMS_VERSION   = 1U,
    VALIDATE_UNIVERSAL_BLOCK = 2U,
    COMPLETE                 = 3U,
    ERROR                    = 4U,
  };

  enum class ConfigUpdateState: uint8_t
  {
    START                  = 0U,
    VALIDATE_ATAMS_VERSION = 1U,
    WRITE_CONFIG           = 2U,
    STORE_CONFIG           = 3U,
    COMPLETE               = 4U,
    ERROR                  = 5U
  };

  enum class UpdateState: uint8_t
  {
    SEND_REQUESTS     = 0U,
    SEND_SYNC         = 1U,
    COLLECT_RESPONSES = 2U,
    COMPLETE          = 3U,
    ERROR             = 4U,
  };

  enum class ValidateState: uint8_t
  {
    START        = 0U,
    UPDATE       = 1U,
    VALIDATE     = 2U,
    COMPLETE     = 3U,
    ERROR        = 4U
  }; 

  enum class PollResult : uint8_t
  {
    WAITING = 0U,
    READY   = 1U,
    TIMEOUT = 2U,
  };

  enum class UpdateCycleType : uint8_t
  {
    NONE  = 0U,
    SYNC  = 1U,
    ASYNC = 2U,
  };

  /* SKIPPED: nothing was sent and the error was reported on the Node, the process continues.
   * FAILED:  the transmit function has already terminated the process with the error. */
  enum class TransmitResult : uint8_t
  {
    WAITING = 0U,
    SENT    = 1U,
    SKIPPED = 2U,
    FAILED  = 3U,
  };

  /*-- Private Helper Struct Declarations -----------------------------------------*/

  struct ProcessHandlerBase
  {
    Atams::Node *activeNodePtr {nullptr};

    const Atams::ProcessState_t & getProcessState(void) const;
    Atams::Error_t                getError(void) const;

    /* Pure virtual so a terminate through a base reference also sets the specific state to ERROR */
    virtual void terminate(Atams::Error_t exitError) = 0;

    protected:

    /* Only written by the ProcessHandler helpers, so the error is only set while the process is in the ERROR state */
    Atams::ProcessState_t processState_ {Atams::PROCESS_ERROR};
    Atams::Error_t        error_        {Atams::ERROR_INIT_ORDER};
  };

  template <typename T>
  struct ProcessHandler :
  public ProcessHandlerBase
  {
    ProcessHandler(void) = default;

    T specificState {T::COMPLETE};

    void terminate(Atams::Error_t exitError) override final;
    void setProcessComplete(void);
    void readyProcess(void);
    void invalidate(Atams::Error_t invalidError);
  };

  /*-- Private Class Objects --------------------------------------------------------*/

  HubPlatform::BinarySemaphore rxSemaphore_;
  HubPlatform::BinarySemaphore txSemaphore_;

  Atams::CircularBuffer circularBuffer_;
  Node                 *nodePtrs_[HubPlatform::NUMBER_OF_NODES_PER_BUS];
  NodeActions           nodeProcessHandler_;
  Node                  dummyNode_ {0U};

  Bus::ProcessHandler<Bus::InitState>         initProcessHandler_;
  Bus::ProcessHandler<Bus::ConfigUpdateState> configUpdateProcessHandler_;
  Bus::ProcessHandler<Bus::ValidateState>     validateGenInfoProcessHandler_;
  Bus::ProcessHandler<Bus::UpdateState>       updateProcessHandler_;
  Bus::ProcessHandler<Bus::UpdateState>       singleNodeUpdateProcessHandler_;

  /*-- Private Variables ------------------------------------------------------------*/

  uint8_t  rxBuffer_     [HubPlatform::MAX_BUS_PACKET_SIZE];
  uint8_t  decodedBuffer_[HubPlatform::MAX_BUS_PACKET_SIZE_PRE_FRAMING];
  uint8_t  rawTxBuffer_  [HubPlatform::MAX_BUS_PACKET_SIZE_PRE_FRAMING];
  uint8_t  encodedBuffer_[HubPlatform::MAX_BUS_PACKET_SIZE];
  uint8_t  syncBuffer_   [PACKET_HEADER_SIZE];

  uint16_t initNodeIndex_   {0U};
  uint16_t updateNodeIndex_ {0U};
  uint16_t noOfNodesOnBus_  {0U};
  uint16_t rxLength_        {0U};
  uint16_t decodedLength_   {0U};
  uint16_t encodedLength_   {0U};
  uint8_t  activeSyncCount_ {0U};

  uint32_t lastTransmitTime_ {0U};

  UpdateCycleType cycleType_ {UpdateCycleType::NONE};

  NodeConfig_t userConfigToSet_;

  /*-- Private Function Declarations ------------------------------------------------*/

  Atams::ProcessState_t runUpdateCycleSyncCore(Atams::Error_t &error, const bool blocking);

  Atams::ProcessState_t runUpdateCycleAsyncCore(Atams::Error_t &error, const bool blocking);

  Atams::ProcessState_t runSingleNodeUpdateCycleCore(Atams::Error_t &error, const bool blocking);

  Atams::Error_t lockCycleType(const UpdateCycleType type);

  void validateNodeUniversalBlock(Node &node);

  bool isAnyProcessInProgress(void);

  bool safeToRemoveNode(void);

  void invalidateBusInit(void);

  bool anyBusInitInvalid(void);

  bool findNodeOnBus(Node &node);

  Atams::Error_t beginUpdateCyclePrivate(void);

  Atams::Error_t beginSingleNodeUpdateCyclePrivate(Atams::Node &node);

  bool nodeHasQueuedRequestData(Atams::Node &node);

  Atams::ProcessState_t stopCommsOnProcessExit(const Atams::ProcessState_t processState);

  void clearAllBusErrors(void);

  Bus::TransmitResult pollForRequestTransmit(Atams::Node                &node,
                                             Bus::ProcessHandlerBase    &process,
                                             const Atams::MessageType_t  requestType,
                                             const bool                  blocking);

  Bus::TransmitResult pollForSyncTransmit(Bus::ProcessHandlerBase &process, const bool blocking);

  bool awaitTxReady(Bus::ProcessHandlerBase &process, const bool blocking);

  bool doTransmit(Bus::ProcessHandlerBase &process);

  void reportTimeoutOnMissingResponses(void);

  Bus::PollResult pollForResponse(Atams::Node * const expectedNodePtr,
                                  const bool          blocking);

  virtual void rxCallback(uint8_t       *rxBufferPtr,
                          const uint16_t rxBufferLength) override final;

  virtual void txCallback(void) override final;

  Atams::Node * findNodeWithMatchingID(const uint8_t nodeID);

  bool validateAndStoreResponsePacket(Atams::Node * const expectedNodePtr);

  void startWriteConfigVars(void);

  bool allConfigVarsAcknowledged(void);

  void startReadConfigVars(void);

  Atams::Error_t validateConfigVars(void);

  Atams::Node * getUpdateNodePtr(void);

  bool allNodeResponsesReceived(void);

  void clearAllNewResponsesReady(void);

  bool tryNodeIncrementUpdate(void);

  void triggerNextRequestAsync(void);

  void beginInitValidateAtamsVersion(Atams::Node &node);

  void beginInitValidateUniversalBlock(Atams::Node &node);

  void startNextNodeInit(void);

  void beginSetConfigValidateVersion(void);

  void beginSetConfigWrite(void);

  void beginSetConfigStore(void);
};


} /* End Namespace - Atams */

/**
  * @}End of File
  */


