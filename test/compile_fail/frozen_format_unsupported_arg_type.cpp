#include "frozenchars/frozen_format.hpp"

struct Dummy {};

int main() {
  constexpr auto x = frozenchars::frozen_format<"{:s}">(Dummy{});
  (void)x;
  return 0;
}
