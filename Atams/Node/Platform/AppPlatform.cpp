/**
  ******************************************************************************
  * @file    AppPlatform.cpp
  *
  * @author  D. Baines
  *
  * @brief   Platform implementation for the Atams Node Application Core.
  *
  * @details Implements the platform abstraction layer (PAL) for the Atams Node
  *          Application Core. Function definitions are left empty for the user
  *          to populate with their platform-specific implementation.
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
  * Exception: this file is not subject to that license. You may use, modify and
  * distribute it, including in proprietary projects, without publishing it.
  *
  ******************************************************************************
  */

/*************************************************************************************/
/* ATAMS INCLUDES                                                                    */
/*************************************************************************************/

#include "AppPlatform.hpp"

/*************************************************************************************/
/* USER INCLUDES                                                                     */
/*************************************************************************************/

#ifdef ATAMS_NODE_APP_CORE

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams { namespace NodePlatform {

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief  Get system time in milliseconds since startup.
 *
 * @return System time in milliseconds since startup.
 *
 * @note   ATAMS PLATFORM REQUIREMENT - DUAL-CORE
 */
uint32_t getMillis(void)
{
  return (0U);
}

/**
 * @brief   Acquire the lock protecting the Node variable storage from concurrent access.
 *
 * @details This function will be called before Node variable storage access. The variable storage
 *          may be accessed from multiple threads or cores depending on the user's platform. The user
 *          must ensure that the lock is held until NodePlatform::releaseVarStorageLock() is called.
 *
 *          For multi-threaded platforms, the user should use a mutex or similar mechanism. For dual-core
 *          platforms, the user should use a hardware semaphore or similar mechanism. A combination of both
 *          may be required for multi-threaded dual-core platforms.
 *
 *          The lock need not be recursive, as the library never acquires it twice. Implementations that
 *          disable or mask interrupts must save the previous mask state on acquire and restore it on release,
 *          rather than unconditionally re-enabling. The saved state can be stored in a static variable.
 *
 * @return  None
 *
 * @note    ATAMS PLATFORM REQUIREMENT - MULTI-THREADED
 *          ATAMS PLATFORM REQUIREMENT - DUAL-CORE
 */
void acquireVarStorageLock(void)
{

}

/**
 * @brief   Release the lock protecting the Node variable storage from concurrent access.
 *
 * @details This function will be called after Node variable storage access. The user must
 *          release or unlock the mechanism locked in NodePlatform::acquireVarStorageLock().
 *
 * @return  None
 *
 * @note    ATAMS PLATFORM REQUIREMENT - MULTI-THREADED
 *          ATAMS PLATFORM REQUIREMENT - DUAL-CORE
 */
void releaseVarStorageLock(void)
{

}

} } /* End Namespace - Atams::NodePlatform */

#endif /* ATAMS_NODE_APP_CORE */


/**
  * @}End of File
  */
