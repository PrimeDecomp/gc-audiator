// SPDX-License-Identifier: GPL-2.0-or-later
//
// Programs with one mistake each, chosen by CASE.

#include <stdint.h>

static volatile int16_t gValue = 3;

#if CASE == 1
[[dsp::interrupt(7)]] int OnMail(int) { return 0; }
int main() { return 0; }
#elif CASE == 2
[[dsp::interrupt(8)]] void OnMail() {}
int main() { return 0; }
#elif CASE == 3
[[dsp::port(0xfffe)]] extern uint16_t gMail;
int main() { return int(gMail); }
#elif CASE == 4
[[dsp::port(0)]] extern volatile uint16_t gShared;
int main() { return int(gShared) + gValue; }
#elif CASE == 5
[[dsp::interrupt(7)]] __attribute__((noinline)) void OnMail() { gValue = 1; }
int main() {
  OnMail();
  return 0;
}
#elif CASE == 6
[[dsp::interrupt(7)]] void OnMail() { gValue = 1; }
[[dsp::interrupt(7)]] void OnMailToo() { gValue = 2; }
int main() { return 0; }
#elif CASE == 7
__attribute__((noinline)) int16_t Fibonacci(int16_t n) {
  return n < 2 ? n : int16_t(Fibonacci(int16_t(n - 1)) + Fibonacci(int16_t(n - 2)));
}
int main() { return Fibonacci(gValue); }
#elif CASE == 8
static volatile char gText[4] = "abc";
int main() { return gText[gValue]; }
#elif CASE == 9
void Missing();
int main() { Missing(); }
#elif CASE == 11
[[dsp::port("CMBX")]] extern volatile uint16_t gMail;
int main() { return int(gMail); }
#elif CASE == 12
[[dsp::reg("AC2.M")]] extern volatile uint16_t rAC2M;
int main() { return int(rAC2M); }
#elif CASE == 13
[[dsp::entry]] void Start() { gValue = 1; }
#elif CASE == 10
[[dsp::port(0xfffe)]] volatile uint16_t gMail = 5;
int main() { return int(gMail); }
#endif
