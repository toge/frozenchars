#include "frozenchars/frozen_format.hpp"
#include <string_view>

int main() {
  constexpr std::string_view fmt = "{:}<5}";
  constexpr auto spec = frozenchars::detail::parse_spec(fmt.data(), fmt.size(), 0, fmt.size());
  (void)spec;
  return 0;
}
