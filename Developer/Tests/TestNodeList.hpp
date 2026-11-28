/**
  ******************************************************************************
  * @file    TestNodeList.hpp
  *
  * @author  D. Baines
  *
  * @brief   Every Node library copy built into the test executable.
  *
  * @details To add a copy, add an atams_tests_add_node() line to the Tests
  *          CMakeLists.txt, then declare its get() and add it to the list in
  *          TestNodeList.cpp. A listed copy that CMake doesn't build fails to link.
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

#include "TestNodeInterface.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

/*************************************************************************************/
/* PUBLIC CONSTANTS                                                                  */
/*************************************************************************************/

inline constexpr uint16_t NUMBER_OF_TEST_NODES {4U};

/*************************************************************************************/
/* PUBLIC TYPEDEFS                                                                   */
/*************************************************************************************/

typedef std::array<const TestNodeInterface_t *, NUMBER_OF_TEST_NODES> TestNodeList_t;

/*************************************************************************************/
/* PUBLIC FUNCTION DECLARATIONS                                                      */
/*************************************************************************************/

const TestNodeList_t & getTestNodes(void);

} /* End Namespace - AtamsTests */


/**
  * @}End of File
  */
