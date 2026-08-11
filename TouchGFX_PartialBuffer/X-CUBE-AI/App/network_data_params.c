/**
  ******************************************************************************
  * @file    network_data_params.c
  * @author  AST Embedded Analytics Research Platform
  * @date    2026-06-30T20:32:15+0800
  * @brief   AI Tool Automatic Code Generator for Embedded NN computing
  ******************************************************************************
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  ******************************************************************************
  */

#include "network_data_params.h"


/**  Activations Section  ****************************************************/
ai_handle g_network_activations_table[1 + 2] = {
  AI_HANDLE_PTR(AI_MAGIC_MARKER),
  AI_HANDLE_PTR(NULL),
  AI_HANDLE_PTR(AI_MAGIC_MARKER),
};




/**  Weights Section  ********************************************************/
AI_ALIGNED(32)
const ai_u64 s_network_weights_array_u64[121] = {
  0xbe190cbabf1aa6dfU, 0xbe1642fabd175500U, 0xbe8e03aa3e512e70U, 0x3e29c20c3f0da024U,
  0xbeb999563ee71a2eU, 0x3ef59615bd6237d0U, 0x3e8bef32bee3ec1bU, 0x3ed1e3d9bdd641e4U,
  0xbed78cbebf383b75U, 0x3ef06a8ebcb55640U, 0xbf35a9173ed36a61U, 0x3e4af7a8be883309U,
  0xbebb1903bec019bdU, 0xba8160003f6edaf1U, 0x3eda2ccabf0053dcU, 0xbeecf2943f0e7ce5U,
  0x3dfbb4e0bd97bd04U, 0xbf28fbbb3d2eacb0U, 0x3d953608be2cc48cU, 0x3dbdd5803ea4820eU,
  0xbea8cfc0bf13ce65U, 0xbdc57a103f05a993U, 0x3e7284e6be8b7e20U, 0x3ded0280be481241U,
  0xbeb1234d3e5ab250U, 0xbad4b8b03e8926c2U, 0xbe23fd98beec59acU, 0xbe1e58fabe0f2732U,
  0x3e8378dc3f29a5efU, 0x3ef4eeee3e0a3918U, 0x3eb11c003e1f52ffU, 0x3f002e693ebacbb4U,
  0x3ede1ff8bead2be8U, 0x3bbc8700bed456e2U, 0x3d897508bdc75a88U, 0x3e82d631bf3f73e7U,
  0x3e4558643e56a738U, 0x3e93f52e3ee51f8eU, 0xbc997480be51c7b2U, 0x3bb6e7003f031789U,
  0x3da46cd8be1a93b3U, 0x3e63a6653d841d2fU, 0x3e877cc03eefc730U, 0xbe2b746a3c14eaf3U,
  0x3aaf09fa3ebd831aU, 0x3d9d4f073e80cf82U, 0xbbba5c4a3d5066a4U, 0x3ece5dab3e86ed9cU,
  0xbf1534cbbf26c9f7U, 0x3edad0e7be9155c0U, 0xbf4158333f11dfe7U, 0xbef66b66be990442U,
  0xbf30992d3ecd58a1U, 0xbf52cc473e9840feU, 0xbf379406be9c09baU, 0x3f1d84733f0f0beaU,
  0x3ebe9491be041028U, 0x3e4fc84c3e70a1caU, 0x3efd69b9be97a1a4U, 0x3e81dbfd3e97e340U,
  0x3d531db4bc84a9f6U, 0xbda14dc93c816d2aU, 0x3f0e4f623e4f81e8U, 0x3eb9d365be20f87bU,
  0x3ec0babfbedcb1d4U, 0xbdf8d412be78e927U, 0xbec31c203ea5815eU, 0x3dbd77a8bdf01d80U,
  0x3cfae9d6bd893ed5U, 0xbe28f3e4be1cfc52U, 0x3d8f08a7bd995c66U, 0xbef02ea83e342c99U,
  0xbebf62f8be18e1b8U, 0xbeee61c4bed5eba0U, 0xbee8fc0cbef6addcU, 0xbd445ce03d399900U,
  0xbea41abcbea99e6cU, 0xbe9c10983ead2a40U, 0x3d25b7c0beb7f3c0U, 0x3d0271603bd9e100U,
  0x3f035882beebf6bfU, 0x3f2347c93e9349ddU, 0xbee373533d4803e2U, 0xbf106d773eb4c92aU,
  0x3d4dc1b1bd0eb1c7U, 0x3e606f603e575e05U, 0x3f456e3d3e84397eU, 0x3daa8e8abef1b661U,
  0x3eb8f3913ec0930cU, 0xbda21c103e22d8c9U, 0x3e497319be85c448U, 0x3ec8644abee746cbU,
  0x3e62eddbbb541af0U, 0x3e8725d33d651ff5U, 0x3e990957be040472U, 0xbe8890c93f2ed3e1U,
  0xbe4f52dcbf3fd637U, 0x3edbd9debdaef316U, 0xbee1ca083f265c17U, 0xbeffa5a63f045260U,
  0x3e300364be9bf082U, 0x3e01562cbe235256U, 0x3f8cc479beccf797U, 0x3d881a1cbf4ee9dbU,
  0xbcee02db3ee8c7b8U, 0x3e88f4293ed34f37U, 0x3ef509b7bea9d243U, 0x3e192901bcfd875cU,
  0x3eb945a83c00f6aaU, 0xbcc0c049be3585dfU, 0x3f4fd8d03e78c75cU, 0x3d8bddd73eb768c3U,
  0x3c63ecdf3ebe7fe1U, 0xbdd70c22U, 0xbd55b6f6bd46da3eU, 0xbddbc6023d953182U,
  0xbe5717f63fa2aaa7U, 0xbd1aaf10bee34704U, 0xbec1da32bf222356U, 0xbf076df7bfe92c43U,
  0x3e8e0911U,
};


ai_handle g_network_weights_table[1 + 2] = {
  AI_HANDLE_PTR(AI_MAGIC_MARKER),
  AI_HANDLE_PTR(s_network_weights_array_u64),
  AI_HANDLE_PTR(AI_MAGIC_MARKER),
};

