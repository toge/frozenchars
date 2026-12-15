#include "frozenchars/frozen_format.hpp"

int main() {
  constexpr auto x = frozenchars::frozen_format<"{:c}">(65);
  (void)x;
  return 0;
}
