/**
  ******************************************************************************
  * @file    HarnessUtilities.hpp
  *
  * @author  D. Baines
  *
  * @brief   Shared utilities for the Atams host test harness and the tests.
  *
  * @details Includes no Atams headers, so it can be used anywhere in the harness,
  *          including the harness Platform files compiled inside the Atams libraries.
  *          Helpers that set up or drive the Atams libraries belong in
  *          Developer/Tests/TestCases/TestHelpers instead.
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
#include <type_traits>

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTestHarness {

/*************************************************************************************/
/* PUBLIC FUNCTION DECLARATIONS                                                      */
/*************************************************************************************/

uint32_t getMillis(void);

/*************************************************************************************/
/* PUBLIC TEMPLATE FUNCTION DEFINITIONS                                              */
/*************************************************************************************/

/**
 * @brief  Return value + 1. Integers wrap at their maximum: the addition is done in
 *         unsigned arithmetic, so a signed maximum is never overflowed.
 */
template <typename T>
T getIncrementedValue(const T value)
{
  if constexpr (std::is_floating_point_v<T>)
  {
    return (value + static_cast<T>(1));
  }
  else
  {
    using Unsigned_t = std::make_unsigned_t<T>;

    return (static_cast<T>(static_cast<Unsigned_t>(static_cast<Unsigned_t>(value) + 1U)));
  }
}

/*************************************************************************************/
/* CLASS DEFINITIONS                                                                 */
/*************************************************************************************/

/**
 * @brief Time limit for a test loop. Starts timing when constructed.
 */
class Deadline
{
  public:

  /*-- Public Function Declarations -------------------------------------------------*/

  /* Constructor */
  explicit Deadline(const uint32_t timeoutMs);

  /* Default Destructor */
  ~Deadline(void) = default;

  /* Copy Constructor */
  Deadline(const Deadline &other) = delete;

  /* Copy Assignment Operator */
  Deadline & operator=(const Deadline &other) = delete;

  /* Move Constructor */
  Deadline(Deadline &&other) = delete;

  /* Move Assignment Operator */
  Deadline & operator=(Deadline &&other) = delete;

  bool expired(void) const;

  private:

  /*-- Private Variables ------------------------------------------------------------*/

  const uint32_t startTime_;
  const uint32_t timeoutMs_;
};

} /* End Namespace - AtamsTestHarness */


/**
  * @}End of File
  */
