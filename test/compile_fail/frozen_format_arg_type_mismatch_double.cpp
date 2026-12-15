#include "frozenchars/frozen_format.hpp"

int main() {
  constexpr auto x = frozenchars::frozen_format<"{:d}">(3.14);
  (void)x;
  return 0;
}
