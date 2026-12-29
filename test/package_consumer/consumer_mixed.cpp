#include "frozenchars.hpp"

extern "C" int consumer_mixed_c(void);

auto main() -> int {
  return consumer_mixed_c();
}
