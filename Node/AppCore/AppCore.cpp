/**
  ******************************************************************************
  * @file    AppCore.cpp
  *
  * @author  D. Baines
  *
  * @brief   Implementation of the Atams Node Application Core for dual-core platforms.
  *
  * @details Implements the App Core initialisation and variable access functions. On
  *          startup, the Memory Map is validated and the core then blocks until the
  *          Communications Core has completed its own initialisation. Variable reads
  *          and writes are protected by the platform variable storage lock to prevent
  *          concurrent access conflicts between the two processor cores.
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

#include "AppCore.hpp"

#include <string.h>
#include <atomic>

#include "SharedPlatform.hpp"
#include "AppPlatform.hpp"
#include "../../Shared/Maps/BlockUniversal.hpp"
#include "../../Shared/Utilities/AtamsUtilities.hpp"
#include "../Developer/NodeUtilities.hpp"

#ifdef ATAMS_NODE_APP_CORE

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams {

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/


/*************************************************************************************/
/* PRIVATE TYPEDEFS                                                                  */
/*************************************************************************************/


/*************************************************************************************/
/* PRIVATE CLASS OBJECTS                                                             */
/*************************************************************************************/

static const MemoryMap_t *s_memoryMapPtr;

/*************************************************************************************/
/* PRIVATE VARIABLES                                                                 */
/*************************************************************************************/

static uint16_t s_validVarCount {0U};

ATAMS_DUAL_CORE_SHARED_MEMORY_ATTRIBUTE
static SharedData_t s_sharedData;

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

static void resetVars(void)
{
  NodePlatform::acquireVarStorageLock();

  for (VarStorage_t &varStroage : s_sharedData.varStorage)
  {
    memset(varStroage, 0U, sizeof(varStroage));
  }

  NodePlatform::releaseVarStorageLock();
}

static void invalidateMemoryMap(void)
{
  s_validVarCount = 0U;
  s_memoryMapPtr  = nullptr;
  resetVars();
}

static void syncWithCommsCoreInit(void)
{
  uint32_t                  previousCoreCheckTime {0U};
  volatile CoreInitStatus_t commsInitStatus       {CORE_INIT_IN_PROGRESS};

  NodePlatform::acquireVarStorageLock();
  s_sharedData.coreInitComplete[CORE_COMMS] = CORE_INIT_IN_PROGRESS;
  NodePlatform::releaseVarStorageLock();

  while (commsInitStatus == CORE_INIT_IN_PROGRESS)
  {
    uint32_t currentTime {NodePlatform::getMillis()};

    if ((currentTime - previousCoreCheckTime) >= CORE_STATUS_CHECK_PERIOD)
    {
      NodePlatform::acquireVarStorageLock();

      s_sharedData.coreInitComplete[CORE_APP] = CORE_INIT_COMPLETE;
      commsInitStatus = s_sharedData.coreInitComplete[CORE_COMMS];

      NodePlatform::releaseVarStorageLock();

      previousCoreCheckTime = currentTime;
    }
  }
}

/**
 * @brief Sets the value of a variable in the Node's variable storage.
 *
 * Writes a value to the specified variable in the Node's variable storage in a type-safe manner.
 * The data type @c T must match the type defined for the variable ID in the initialised Memory Map.
 *
 * @tparam T         The data type of the variable to set. Must match the type stored for the specified variable ID.
 *
 * @param varID      The ID of the variable to set.
 * @param writeValue The value to write to the variable storage.
 *
 * @retval @c ERROR_NONE     Variable successfully set.
 * @retval @c ERROR_VAR_ID   The specified variable ID is out of range for the initialised Memory Map.
 * @retval @c ERROR_VAR_TYPE The data type for the specified variable ID does not match @c T.
 *
 * @note The Memory Map must be initialised before calling this function.
 */
template <typename T>
static Atams::Error_t setVarImpl(const Atams::VarID_t varID, const T writeValue)
{
  if (varID >= s_validVarCount) return (Atams::ERROR_VAR_ID); /* Early Return */

  const Atams::NodeVarInfo_t &varInfo {s_memoryMapPtr->sharedMap.varInfoList[varID]};

  if (getAtamsType<T>() != varInfo.type) return (Atams::ERROR_VAR_TYPE); /* Early Return */

  Atams::VarStorage_t &varStorage {s_sharedData.varStorage[varID]};

  NodePlatform::acquireVarStorageLock();

  writeToVarStorage(writeValue, varStorage);

  NodePlatform::releaseVarStorageLock();

  return (Atams::ERROR_NONE);
}

/**
 * @brief Retrieves the value of a variable from the Node's variable storage.
 *
 * Copies the value of the specified variable from the Node's variable storage to the provided
 * output reference in a type-safe manner.
 *
 * The data type @c T must match the type defined for the variable ID in the initialised Memory Map.
 *
 * @tparam T        The data type of the variable to retrieve. Must match the type stored for the specified variable ID.
 *
 * @param varID     The ID of the variable to retrieve.
 * @param outputRef Reference to a variable where the retrieved value will be stored.
 *
 * @retval @c ERROR_NONE     Variable successfully retrieved.
 * @retval @c ERROR_VAR_ID   The specified variable ID is out of range for the initialised Memory Map.
 * @retval @c ERROR_VAR_TYPE The data type for the specified variable ID does not match @c T.
 *
 * @note The Memory Map must be initialised before calling this function.
 */
template <typename T>
Atams::Error_t getVarImpl(const Atams::VarID_t varID, T &outputRef)
{
  if (varID >= s_validVarCount) return (Atams:: ERROR_VAR_ID); /* Early Return */

  const Atams::NodeVarInfo_t &varInfo {s_memoryMapPtr->sharedMap.varInfoList[varID]};

  if (getAtamsType<T>() != varInfo.type) return (Atams::ERROR_VAR_TYPE); /* Early Return */

  Atams::VarStorage_t &var {s_sharedData.varStorage[varID]};

  NodePlatform::acquireVarStorageLock();

  readFromVarStorage(outputRef, var);

  NodePlatform::releaseVarStorageLock();

  return (Atams::ERROR_NONE);
}

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief   Initialises the Node Application Core for dual-core platforms.
 *
 * @details Validates and stores a reference to the provided Memory Map, then synchronises with the Communications Core. 
 *          This function must be called from the Application Core at system startup before accessing any Node variables.
 *
 * @param memoryMap Reference to a @c MemoryMap_t structure defining the Node's variable layout and properties.
 *   
 * @retval @c ERROR_NONE       Initialisation successful.
 * @retval @c ERROR_MEMORY_MAP Memory Map validation failed (invalid structure, length, universal block, or checksum).
 *
 * @note    This function does not initialise variable values or NVM data; it only validates the Memory Map and synchronises
 *          with the Communications Core. Variable and NVM initialisation are handled by the Communications Core.
 *          Once this function returns, see value of BlockUniversal::VAR_STORAGE_STATUS for NVM initialisation status.
 *          
 * @warning This function will block until the Communications Core has successfully completed its initialisation.
 */
Atams::Error_t initAppCore(const MemoryMap_t &memoryMap)
{
  Atams::Error_t error {NodeUtilities::validateMemoryMap(memoryMap)};

  if (error == Atams::ERROR_NONE)
  {
    s_memoryMapPtr  = &memoryMap;
    s_validVarCount =  memoryMap.sharedMap.genInfo.noOfVars;

    syncWithCommsCoreInit();
  }
  else
  {
    invalidateMemoryMap();
  }

  return (error);
}

/**
 * @brief Sets the value of a variable in the Node's variable storage.
 *
 * Writes a value to the specified variable in the Node's variable storage in a type-safe manner.
 * The data type @c T must match the type defined for the variable ID in the initialised Memory Map.
 *
 * @tparam T         The data type of the variable to set. Must match the type stored for the specified variable ID.
 *
 * @param varID      The ID of the variable to set.
 * @param writeValue The value to write to the variable storage.
 *
 * @retval @c ERROR_NONE     Variable successfully set.
 * @retval @c ERROR_VAR_ID   The specified variable ID is out of range for the initialised Memory Map.
 * @retval @c ERROR_VAR_TYPE The data type for the specified variable ID does not match @c T.
 *
 * @note The Memory Map must be initialised before calling this function.
 */
template <> Atams::Error_t setVar<uint8_t >(const Atams::VarID_t varID, const uint8_t  writeValue) { return (setVarImpl(varID, writeValue)); }
template <> Atams::Error_t setVar<int8_t  >(const Atams::VarID_t varID, const int8_t   writeValue) { return (setVarImpl(varID, writeValue)); }
template <> Atams::Error_t setVar<uint16_t>(const Atams::VarID_t varID, const uint16_t writeValue) { return (setVarImpl(varID, writeValue)); }
template <> Atams::Error_t setVar<int16_t >(const Atams::VarID_t varID, const int16_t  writeValue) { return (setVarImpl(varID, writeValue)); }
template <> Atams::Error_t setVar<uint32_t>(const Atams::VarID_t varID, const uint32_t writeValue) { return (setVarImpl(varID, writeValue)); }
template <> Atams::Error_t setVar<int32_t >(const Atams::VarID_t varID, const int32_t  writeValue) { return (setVarImpl(varID, writeValue)); }
template <> Atams::Error_t setVar<float   >(const Atams::VarID_t varID, const float    writeValue) { return (setVarImpl(varID, writeValue)); }

/**
 * @brief Retrieves the value of a variable from the Node's variable storage.
 *
 * Copies the value of the specified variable from the Node's variable storage to the provided
 * output reference in a type-safe manner.
 *
 * The data type @c T must match the type defined for the variable ID in the initialised Memory Map.
 *
 * @tparam T        The data type of the variable to retrieve. Must match the type stored for the specified variable ID.
 *
 * @param varID     The ID of the variable to retrieve.
 * @param outputRef Reference to a variable where the retrieved value will be stored.
 *
 * @retval @c ERROR_NONE     Variable successfully retrieved.
 * @retval @c ERROR_VAR_ID   The specified variable ID is out of range for the initialised Memory Map.
 * @retval @c ERROR_VAR_TYPE The data type for the specified variable ID does not match @c T.
 *
 * @note The Memory Map must be initialised before calling this function.
 */
template <> Atams::Error_t getVar<uint8_t >(const Atams::VarID_t varID, uint8_t  &outputRef) { return (getVarImpl(varID, outputRef)); };
template <> Atams::Error_t getVar<int8_t  >(const Atams::VarID_t varID, int8_t   &outputRef) { return (getVarImpl(varID, outputRef)); };
template <> Atams::Error_t getVar<uint16_t>(const Atams::VarID_t varID, uint16_t &outputRef) { return (getVarImpl(varID, outputRef)); };
template <> Atams::Error_t getVar<int16_t >(const Atams::VarID_t varID, int16_t  &outputRef) { return (getVarImpl(varID, outputRef)); };
template <> Atams::Error_t getVar<uint32_t>(const Atams::VarID_t varID, uint32_t &outputRef) { return (getVarImpl(varID, outputRef)); };
template <> Atams::Error_t getVar<int32_t >(const Atams::VarID_t varID, int32_t  &outputRef) { return (getVarImpl(varID, outputRef)); };
template <> Atams::Error_t getVar<float   >(const Atams::VarID_t varID, float    &outputRef) { return (getVarImpl(varID, outputRef)); };

/**
 * @brief Get the watchdog fault status from the Comms Core.
 *
 * Returns @c true if the time since the last valid message received
 * from an Atams Hub exceeds the configured watchdog period.
 *
 * @retval @c true  Watchdog fault active.
 * @retval @c false Watchdog fault inactive.
 *
 */
bool getWatchdogFault(void)
{
  return (static_cast<bool>(s_sharedData.watchdogFault.load(std::memory_order_relaxed)));
}


} /* End Namespace - Atams */

#endif /* ATAMS_NODE_APP_CORE */

/**
  * @}End of File
  */
