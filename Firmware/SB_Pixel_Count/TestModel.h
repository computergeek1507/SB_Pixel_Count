// A model prepared for the test mode: where each node sits in the grid.
#pragma once

#include <stdint.h>

#define NO_PIXEL 0xFFFF     // node number not used in the model's grid

struct TestModel {
  const char *name;
  uint16_t nodeCount;
  uint16_t width;
  uint16_t height;
  const uint16_t (*xy)[2];  // column, row (0,0 = top left) of each node
};
