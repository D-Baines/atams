/**
  ******************************************************************************
  * @file    CommsPlatform.cpp
  *
  * @author  D. Baines
  *
  * @brief   Harness Platform layer for the Atams Node Comms Core.
  *
  * @details Library misuse that real hardware would not report (an out of range NVM
  *          access, a buffer changed while being sent, unpaired configuration calls) is
  *          reported with AtamsTestHarness::reportBackgroundFailure(), never by throwing,
  *          as these functions are called from inside the library.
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

#include "CommsPlatform.hpp"

#include <atomic>
#include <chrono>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

#include "Harness/Assertions.hpp"
#include "Harness/BinarySemaphore.hpp"
#include "Harness/RouterCallbackHandler.hpp"
#include "Harness/HarnessUtilities.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams { namespace NodePlatform {

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

static_assert((NVM_STORAGE_SIZE % NVM_UNIT_SIZE) == 0U, "NVM_STORAGE_SIZE must be a whole number of NVM units");

static constexpr uint32_t NVM_NUMBER_OF_UNITS {NVM_STORAGE_SIZE / NVM_UNIT_SIZE};

static constexpr uint8_t  NVM_ERASED_VALUE    {0xFFU};

/*************************************************************************************/
/* PRIVATE TYPEDEFS                                                                  */
/*************************************************************************************/

/**
 * @brief The Node's connection to its router device. Receives the router's callbacks and
 *        passes them to the library's receive callback; tracks the single transmit slot.
 */
class CommsPeripheral :
public AtamsTestHarness::RouterCallbackHandler
{
  public:

  /*-- Public Function Declarations -------------------------------------------------*/

  /* Default Constructor */
  CommsPeripheral(void) = default;

  /* Default Destructor */
  virtual ~CommsPeripheral(void) override = default;

  /* Copy Constructor */
  CommsPeripheral(const CommsPeripheral &other) = delete;

  /* Copy Assignment Operator */
  CommsPeripheral & operator=(const CommsPeripheral &other) = delete;

  /* Move Constructor */
  CommsPeripheral(CommsPeripheral &&other) = delete;

  /* Move Assignment Operator */
  CommsPeripheral & operator=(CommsPeripheral &&other) = delete;

  void attach(AtamsTestHarness::Router &router, const AtamsTestHarness::DeviceID_t device);

  bool startComms(const CommsReceiveCallback_t receiveCallback);

  void stopComms(void);

  bool transmit(const uint8_t * const bytesPtr, const uint16_t length);

  bool isTransmitBusy(void);

  void resetHardware(void);

  void disconnectFromBus(void);

  void detachRouterForNextTest(void);

  private:

  /*-- Private Function Declarations ------------------------------------------------*/

  virtual void onRouterReceive(const uint8_t *bytesPtr, const uint16_t length) override final;

  virtual void onRouterTransmitComplete(void) override final;

  /*-- Private Variables ------------------------------------------------------------*/

  /* Set on the test thread before the Node starts. receiveCallback_ is only written while the
     router is not delivering to this device: Router::setReceiving() waits for deliveries to end */
  AtamsTestHarness::Router     *routerPtr_       {nullptr};
  AtamsTestHarness::DeviceID_t  device_          {AtamsTestHarness::ROUTER_DEVICE_ID_NONE};
  CommsReceiveCallback_t        receiveCallback_ {nullptr};

  /* transmit() and its completion run on different threads */
  std::mutex                    transmitMutex_;
  bool                          transmitBusy_      {false};
  const uint8_t                *transmitBufferPtr_ {nullptr}; /* The library buffer being sent */
  std::vector<uint8_t>          transmitCopy_;                /* Its bytes when sent, to catch the library changing them early */
};

/*************************************************************************************/
/* PRIVATE VARIABLES                                                                 */
/*************************************************************************************/

static CommsPeripheral                   s_commsPeripheral;

static std::mutex                        s_varStorageMutex;
static std::mutex                        s_commsBufferMutexes[NUMBER_OF_COMMS_PERIPHERALS];
static AtamsTestHarness::BinarySemaphore s_receiveSemaphore;

/* An unwritten unit reads as erased, so the zero-initialised state is fully erased NVM */
static uint8_t                           s_nvm[NVM_STORAGE_SIZE];
static bool                              s_nvmUnitWritten[NVM_NUMBER_OF_UNITS];
static NVMFault_t                        s_nvmFault {NVM_FAULT_NONE};

/* Mirrors the library's configuration state, so it is not cleared between tests */
static std::atomic<bool>                 s_inConfigurationState {false};
static std::atomic<bool>                 s_configurationAllowed {true};

/* Every allowed entry to the configuration state in this test, so tests can check none happened */
static std::atomic<uint32_t>             s_configurationEntryCount {0U};
static std::atomic<uint32_t>             s_configurationExitCount  {0U};

/* Only counts erases in the configuration state, as tests and migration also erase outside it */
static std::atomic<uint32_t>             s_configurationEraseCount {0U};

/* The router has no bitrates, so the option comms were last started with is only recorded */
static std::atomic<Atams::BitrateOption_t> s_commsBitrateOption {Atams::BITRATE_OPTION_0};
static std::atomic<uint32_t>               s_commsStartCount    {0U};

static std::atomic<ResetBehaviour_t>     s_resetBehaviour {RESET_REBOOTS};
static std::atomic<uint32_t>             s_resetCount     {0U};
static std::atomic<bool>                 s_resetRequested {false};

/*************************************************************************************/
/* CommsPeripheral - PUBLIC FUNCTION DEFINITIONS                                     */
/*************************************************************************************/

void CommsPeripheral::attach(AtamsTestHarness::Router &router, const AtamsTestHarness::DeviceID_t device)
{
  routerPtr_ = &router;
  device_    = device;

  if (router.setCallbackHandler(device, this) == false)
  {
    AtamsTestHarness::reportBackgroundFailure(__FILE__, __LINE__, "attachToRouter: invalid router device");
  }
}

/**
 * @brief The callback is stored before reception starts, as the router may deliver straight away.
 */
bool CommsPeripheral::startComms(const CommsReceiveCallback_t receiveCallback)
{
  if ((routerPtr_ == nullptr) || (receiveCallback == nullptr)) return (false); /* Early Return */

  receiveCallback_ = receiveCallback;

  return (routerPtr_->setReceiving(device_, true));
}

/**
 * @brief Safe when not attached or not receiving.
 */
void CommsPeripheral::stopComms(void)
{
  if (routerPtr_ == nullptr) return; /* Early Return */

  static_cast<void>(routerPtr_->setReceiving(device_, false));

  receiveCallback_ = nullptr;
}

/**
 * @brief Single transmit slot: fails while the previous transmission is still being sent.
 */
bool CommsPeripheral::transmit(const uint8_t * const bytesPtr, const uint16_t length)
{
  if ((routerPtr_ == nullptr) || (bytesPtr == nullptr)) return (false); /* Early Return */

  transmitMutex_.lock();

  if (transmitBusy_)
  {
    transmitMutex_.unlock();
    return (false); /* Early Return */
  }

  transmitBusy_      = true;
  transmitBufferPtr_ = bytesPtr;
  transmitCopy_.assign(bytesPtr, bytesPtr + length);

  transmitMutex_.unlock();

  /* Not holding transmitMutex_, as the router takes its own locks */
  if (routerPtr_->transmit(device_, bytesPtr, length) == false)
  {
    std::lock_guard<std::mutex> lock(transmitMutex_);

    transmitBusy_      = false;
    transmitBufferPtr_ = nullptr;

    return (false); /* Early Return */
  }

  return (true);
}

bool CommsPeripheral::isTransmitBusy(void)
{
  std::lock_guard<std::mutex> lock(transmitMutex_);

  return (transmitBusy_);
}

/**
 * @brief Stops reception and any transmission, as a reset of the peripheral would. Bytes
 *        not yet on the bus are never sent, and the cancelled transmission never completes.
 *        Stays attached to the router.
 */
void CommsPeripheral::resetHardware(void)
{
  if (routerPtr_ == nullptr) return; /* Early Return */

  stopComms();

  static_cast<void>(routerPtr_->cancelTransmissions(device_));

  std::lock_guard<std::mutex> lock(transmitMutex_);

  transmitBusy_      = false;
  transmitBufferPtr_ = nullptr;
  transmitCopy_.clear();
}

/**
 * @brief Disconnects the router device, so the Node neither hears nor reaches the bus.
 */
void CommsPeripheral::disconnectFromBus(void)
{
  if (routerPtr_ == nullptr) return; /* Early Return */

  static_cast<void>(routerPtr_->setConnected(device_, false));
}

/**
 * @brief Forgets the previous test's router without calling it, as it has been destroyed.
 */
void CommsPeripheral::detachRouterForNextTest(void)
{
  routerPtr_       = nullptr;
  device_          = AtamsTestHarness::ROUTER_DEVICE_ID_NONE;
  receiveCallback_ = nullptr;

  std::lock_guard<std::mutex> lock(transmitMutex_);

  transmitBusy_      = false;
  transmitBufferPtr_ = nullptr;
  transmitCopy_.clear();
}

/*************************************************************************************/
/* CommsPeripheral - PRIVATE FUNCTION DEFINITIONS                                    */
/*************************************************************************************/

void CommsPeripheral::onRouterReceive(const uint8_t *bytesPtr, const uint16_t length)
{
  if ((receiveCallback_ == nullptr) || (bytesPtr == nullptr)) return; /* Early Return */

  receiveCallback_(COMMS_DEFAULT, bytesPtr, length);
}

/**
 * @brief Checks the library left its buffer alone while it was being sent, then frees the slot.
 */
void CommsPeripheral::onRouterTransmitComplete(void)
{
  std::lock_guard<std::mutex> lock(transmitMutex_);

  if ((transmitBufferPtr_ != nullptr) &&
      (std::memcmp(transmitBufferPtr_, transmitCopy_.data(), transmitCopy_.size()) != 0))
  {
    AtamsTestHarness::reportBackgroundFailure(__FILE__, __LINE__, "transmitBuffer: buffer changed before the transmission completed");
  }

  transmitBusy_      = false;
  transmitBufferPtr_ = nullptr;
}

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

static void markAllNVMUnitsErased(void)
{
  for (bool &unitWritten : s_nvmUnitWritten)
  {
    unitWritten = false;
  }
}

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

uint32_t getMillis(void)
{
  return (AtamsTestHarness::getMillis());
}

void acquireVarStorageLock(void)
{
  s_varStorageMutex.lock();
}

void releaseVarStorageLock(void)
{
  s_varStorageMutex.unlock();
}

bool startComms(CommsReceiveCallback_t receiveCallback, const Atams::BitrateOption_t bitrateOption)
{
  s_commsBitrateOption.store(bitrateOption);
  s_commsStartCount++;

  return (s_commsPeripheral.startComms(receiveCallback));
}

void stopComms(void)
{
  s_commsPeripheral.stopComms();
}

/**
 * @brief Delivery only happens in Router::update(), so there is nothing to poll.
 */
void update(void)
{
  /* Do Nothing */
}

bool transmitReady(const CommsPeripheralID_t peripheralID)
{
  if (peripheralID >= NUMBER_OF_COMMS_PERIPHERALS) return (false); /* Early Return */

  return (s_commsPeripheral.isTransmitBusy() == false);
}

/**
 * @brief Non-blocking: queues the bytes on the router, which completes the transmission
 *        in Router::update(). Checks nodeID matches the Node ID in the packet.
 */
bool transmitBuffer(const CommsPeripheralID_t peripheralID, const uint8_t nodeID, uint8_t * bufferPtr, const uint16_t length)
{
  if (peripheralID >= NUMBER_OF_COMMS_PERIPHERALS) return (false); /* Early Return */

  /* COBS adds one code byte before the data and only changes zero bytes. A Node's ID is never zero */
  static constexpr uint16_t ENCODED_NODE_ID_INDEX {static_cast<uint16_t>(Atams::HEADER_INDEX_NODE_ID + 1U)};

  if ((nodeID == Atams::NODE_ID_HUB) || (length <= ENCODED_NODE_ID_INDEX) || (bufferPtr[ENCODED_NODE_ID_INDEX] != nodeID))
  {
    AtamsTestHarness::reportBackgroundFailure(__FILE__, __LINE__, "transmitBuffer: nodeID does not match the packet's Node ID");
  }

  return (s_commsPeripheral.transmit(bufferPtr, length));
}

void acquireCommsBufferLock(const CommsPeripheralID_t peripheralToLock)
{
  if (peripheralToLock >= NUMBER_OF_COMMS_PERIPHERALS)
  {
    AtamsTestHarness::reportBackgroundFailure(__FILE__, __LINE__, "acquireCommsBufferLock: invalid peripheral ID");
    return; /* Early Return */
  }

  s_commsBufferMutexes[peripheralToLock].lock();
}

void releaseCommsBufferLock(const CommsPeripheralID_t peripheralToUnlock)
{
  if (peripheralToUnlock >= NUMBER_OF_COMMS_PERIPHERALS)
  {
    AtamsTestHarness::reportBackgroundFailure(__FILE__, __LINE__, "releaseCommsBufferLock: invalid peripheral ID");
    return; /* Early Return */
  }

  s_commsBufferMutexes[peripheralToUnlock].unlock();
}

void acquireWaitOnReceiveSempahore(const uint32_t timeoutInMilliseconds)
{
  s_receiveSemaphore.waitWithTimeout(timeoutInMilliseconds);
}

void releaseWaitOnReceiveSemaphore(void)
{
  s_receiveSemaphore.release();
}

/**
 * @brief Erase the whole NVM, blocking for NVM_ERASE_DELAY_MS as a real flash erase does.
 */
bool eraseNVM(void)
{
  if (s_nvmFault == NVM_FAULT_ERASE) return (false); /* Early Return */

  std::this_thread::sleep_for(std::chrono::milliseconds(NVM_ERASE_DELAY_MS));

  markAllNVMUnitsErased();

  if (s_inConfigurationState.load()) s_configurationEraseCount++;

  return (true);
}

/**
 * @brief Byte-granular read. Bytes in unwritten units read as erased.
 */
bool readFromNVM(const uint32_t readIndex, uint8_t * outputPtr, const uint32_t readLength)
{
  if ((outputPtr  == nullptr                      ) ||
      (readIndex  >  NVM_STORAGE_SIZE             ) ||
      (readLength > (NVM_STORAGE_SIZE - readIndex)) )
  {
    AtamsTestHarness::reportBackgroundFailure(__FILE__, __LINE__, "readFromNVM: null output or read outside NVM_STORAGE_SIZE");
    return (false); /* Early Return */
  }

  if (s_nvmFault == NVM_FAULT_READ) return (false); /* Early Return */

  for (uint32_t byteIndex {0U}; byteIndex < readLength; byteIndex++)
  {
    const uint32_t nvmIndex {readIndex + byteIndex};

    outputPtr[byteIndex] = s_nvmUnitWritten[nvmIndex / NVM_UNIT_SIZE] ? s_nvm[nvmIndex] : NVM_ERASED_VALUE;
  }

  return (true);
}

/**
 * @brief Flash-like write: the unit must be aligned, inside NVM, and erased.
 */
bool writeToNVM(const uint32_t writeIndex, const uint8_t (&nvmUnit)[NodePlatform::NVM_UNIT_SIZE])
{
  if (((writeIndex % NVM_UNIT_SIZE) != 0U                  ) ||
      ( writeIndex > (NVM_STORAGE_SIZE - NVM_UNIT_SIZE)    ) )
  {
    AtamsTestHarness::reportBackgroundFailure(__FILE__, __LINE__, "writeToNVM: unaligned write or write outside NVM_STORAGE_SIZE");
    return (false); /* Early Return */
  }

  if (s_nvmFault == NVM_FAULT_WRITE) return (false); /* Early Return */

  const uint32_t unitIndex {writeIndex / NVM_UNIT_SIZE};

  if (s_nvmUnitWritten[unitIndex])
  {
    AtamsTestHarness::reportBackgroundFailure(__FILE__, __LINE__, "writeToNVM: write to a unit that has not been erased");
    return (false); /* Early Return */
  }

  std::memcpy(&s_nvm[writeIndex], nvmUnit, NVM_UNIT_SIZE);

  s_nvmUnitWritten[unitIndex] = true;

  return (true);
}

/**
 * @brief Always accepts. Checks the library pairs entry and exit.
 */
bool enterConfigurationState(void)
{
  /* A refused entry is not paired with an exit */
  if (!s_configurationAllowed.load()) return (false); /* Early Return */

  if (s_inConfigurationState.exchange(true))
  {
    AtamsTestHarness::reportBackgroundFailure(__FILE__, __LINE__, "enterConfigurationState: already in the configuration state");
  }

  s_configurationEntryCount++;

  return (true);
}

void exitConfigurationState(void)
{
  if (s_inConfigurationState.exchange(false) == false)
  {
    AtamsTestHarness::reportBackgroundFailure(__FILE__, __LINE__, "exitConfigurationState: not in the configuration state");
  }

  s_configurationExitCount++;
}

/**
 * @brief Acts as set by setResetBehaviour(). A hardware reset stops reception and any
 *        transmission part way, so bytes not yet on the bus are never sent. NVM and the
 *        router attachment are kept.
 *
 * @details A real reset does not return. The harness cannot stop the library's thread, so
 *          this returns and the library carries on. With RESET_REBOOTS, TestNodeInterface's
 *          update functions take the reset request after the library update returns and
 *          re-initialise the library, which is the boot, before it can answer again.
 */
void resetNode(void)
{
  s_resetCount++;

  const ResetBehaviour_t behaviour {s_resetBehaviour.load()};

  if (behaviour == RESET_IGNORED) return; /* Early Return */

  s_commsPeripheral.resetHardware();

  if (behaviour == RESET_HANGS) s_commsPeripheral.disconnectFromBus();
  else                          s_resetRequested.store(true);
}

/*************************************************************************************/
/* HARNESS FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

/**
 * @brief Connects the Node to a router device. Call once per test, before initSingleCore().
 */
void attachToRouter(AtamsTestHarness::Router &router, const AtamsTestHarness::DeviceID_t device)
{
  s_commsPeripheral.attach(router, device);
}

/**
 * @brief Sets whether enterConfigurationState() allows entry, as a Node application that
 *        refuses configuration would. Allowed by default.
 */
void setConfigurationAllowed(const bool allowed)
{
  s_configurationAllowed.store(allowed);
}

/**
 * @return The number of times enterConfigurationState() has allowed entry in this test.
 */
uint32_t getConfigurationEntryCount(void)
{
  return (s_configurationEntryCount.load());
}

/**
 * @return The number of times exitConfigurationState() has been called in this test.
 */
uint32_t getConfigurationExitCount(void)
{
  return (s_configurationExitCount.load());
}

/**
 * @return The number of successful NVM erases in the configuration state in this test.
 */
uint32_t getConfigurationEraseCount(void)
{
  return (s_configurationEraseCount.load());
}

/**
 * @return The bitrate option passed to the last startComms() call.
 */
Atams::BitrateOption_t getCommsBitrateOption(void)
{
  return (s_commsBitrateOption.load());
}

/**
 * @return The number of times startComms() has been called in this test.
 */
uint32_t getCommsStartCount(void)
{
  return (s_commsStartCount.load());
}

/**
 * @brief Sets what resetNode() does. RESET_REBOOTS by default.
 */
void setResetBehaviour(const ResetBehaviour_t behaviour)
{
  s_resetBehaviour.store(behaviour);
}

/**
 * @return The number of times resetNode() has been called in this test.
 */
uint32_t getResetCount(void)
{
  return (s_resetCount.load());
}

/**
 * @return true once after each RESET_REBOOTS resetNode(), which the caller completes by
 *         re-initialising the library.
 */
bool takeResetRequest(void)
{
  return (s_resetRequested.exchange(false));
}

/**
 * @brief Overwrites one stored NVM byte without the erase that writeToNVM() requires, so
 *        tests can corrupt a stored image. Other bytes in an unwritten unit stay erased.
 *        Polling mode only, as NVM is not locked against a Node thread.
 */
void overwriteNVMByte(const uint32_t nvmIndex, const uint8_t value)
{
  if (nvmIndex >= NVM_STORAGE_SIZE)
  {
    AtamsTestHarness::reportBackgroundFailure(__FILE__, __LINE__, "overwriteNVMByte: index outside NVM_STORAGE_SIZE");
    return; /* Early Return */
  }

  const uint32_t unitIndex {nvmIndex / NVM_UNIT_SIZE};

  if (s_nvmUnitWritten[unitIndex] == false)
  {
    std::memset(&s_nvm[unitIndex * NVM_UNIT_SIZE], NVM_ERASED_VALUE, NVM_UNIT_SIZE);

    s_nvmUnitWritten[unitIndex] = true;
  }

  s_nvm[nvmIndex] = value;
}

/**
 * @brief Sets which NVM operation fails until the next call. NVM_FAULT_NONE by default.
 *        Polling mode only, as the fault is not locked against a Node thread.
 */
void setNVMFault(const NVMFault_t fault)
{
  s_nvmFault = fault;
}

/**
 * @brief Returns the Platform to its power-on state. Called by the test runner before each
 *        test, when no Node or router threads are running.
 */
void resetForNextTest(void)
{
  s_commsPeripheral.detachRouterForNextTest();

  s_configurationAllowed.store(true);
  s_configurationEntryCount.store(0U);
  s_configurationExitCount.store(0U);
  s_configurationEraseCount.store(0U);

  s_commsBitrateOption.store(Atams::BITRATE_OPTION_0);
  s_commsStartCount.store(0U);

  s_resetBehaviour.store(RESET_REBOOTS);
  s_resetCount.store(0U);
  s_resetRequested.store(false);

  s_nvmFault = NVM_FAULT_NONE;
  markAllNVMUnitsErased();
}

} } /* End Namespace - Atams::NodePlatform */


/**
  * @}End of File
  */
