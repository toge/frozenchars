#include "frozenchars/literals.hpp"
#include "frozenchars/number_conv.hpp"

using namespace frozenchars::literals;

#if defined(__SIZEOF_INT128__)
int main() {
  auto const value = frozenchars::parse_number<__int128>("-1"_fs);
  (void)value;
  return 0;
}
#else
#error "ParseNumberTarget: __int128 is not available on this compiler"
#endif
