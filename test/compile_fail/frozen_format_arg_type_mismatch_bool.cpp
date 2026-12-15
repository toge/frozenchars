#include "frozenchars/frozen_format.hpp"

int main() {
  constexpr auto x = frozenchars::frozen_format<"{:d}">(true);
  (void)x;
  return 0;
}
