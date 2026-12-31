#include "frozenchars/literals.hpp"
#include "frozenchars/multimap.hpp"

using namespace frozenchars::literals;

auto const bad = []() consteval {
  return frozenchars::frozen_multimap<int, "a"_fs, "b"_fs>{std::array{
      frozenchars::frozen_map_entry<int>{"a", 1},
      frozenchars::frozen_map_entry<int>{"c", 2},
  }};
}();
