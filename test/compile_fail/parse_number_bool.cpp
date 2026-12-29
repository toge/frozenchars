#include "frozenchars/literals.hpp"
#include "frozenchars/number_conv.hpp"

using namespace frozenchars::literals;

int main() {
  auto const value = frozenchars::parse_number<bool>("1"_fs);
  (void)value;
  return 0;
}
