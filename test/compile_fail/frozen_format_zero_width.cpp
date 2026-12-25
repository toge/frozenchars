#include "frozenchars/frozen_format.hpp"

int main() {
  constexpr auto x = frozenchars::frozen_format<"{:00d}">(42);
  (void)x;
  return 0;
}
