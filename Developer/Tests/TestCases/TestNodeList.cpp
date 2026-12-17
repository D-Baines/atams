/**
  ******************************************************************************
  * @file    TestNodeList.cpp
  *
  * @author  D. Baines
  *
  * @brief   Every Node library copy built into the test executable.
  *
  * @details Index 0 is the plain copy (namespace Atams), which the Node library tests
  *          also call directly. The others are renamed copies.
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

#include "TestNodeList.hpp"

/*************************************************************************************/
/* RENAMED COPY DECLARATIONS                                                         */
/*************************************************************************************/

/* Atams::TestNodeInterface::get() is declared in TestNodeInterface.hpp */
namespace AtamsNode1 { namespace TestNodeInterface { const AtamsTests::TestNodeInterface_t & get(void); } }
namespace AtamsNode2 { namespace TestNodeInterface { const AtamsTests::TestNodeInterface_t & get(void); } }
namespace AtamsNode3 { namespace TestNodeInterface { const AtamsTests::TestNodeInterface_t & get(void); } }

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

const TestNodeList_t & getTestNodes(void)
{
  static const TestNodeList_t s_testNodes
  {
    &Atams::TestNodeInterface::get(),
    &AtamsNode1::TestNodeInterface::get(),
    &AtamsNode2::TestNodeInterface::get(),
    &AtamsNode3::TestNodeInterface::get()
  };

  return (s_testNodes);
}

} /* End Namespace - AtamsTests */


/**
  * @}End of File
  */
