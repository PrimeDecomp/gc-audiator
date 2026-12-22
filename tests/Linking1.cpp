// SPDX-License-Identifier: GPL-2.0-or-later
//
// Two files that share functions, variables and names. Linking.cmake links and runs them, and
// checks the errors.

#include "Linking.hpp"

static uint16_t Step() { return 3; }

int main() {
  gResults[0] = Step();
  gResults[1] = Second(gResults[0]);
  gResults[2] = gShared;
  gResults[3] = Twice(21);
  gResults[4] = 29 / gShared + 1; // the second file divides too
}
