#include "frozenchars/frozen_format.hpp"

int main() {
  constexpr auto a = frozenchars::frozen_format<"{:c}">(65);
  constexpr auto b = frozenchars::frozen_format<"{:d}">(true);
  constexpr auto c = frozenchars::frozen_format<"{:d}">(3.14);
  constexpr auto d = frozenchars::frozen_format<"{:x}">("hello");
  (void)a, (void)b, (void)c, (void)d;
  return 0;
}
