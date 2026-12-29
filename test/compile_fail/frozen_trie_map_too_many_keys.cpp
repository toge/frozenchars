#include "frozenchars/literals.hpp"
#include "frozenchars/trie_map.hpp"

#include <array>

using namespace frozenchars::literals;

// 128 キーはメンバ関数を呼ばなくても型構築時にエラーになること
auto too_many_keys_map = frozenchars::frozen_trie_map<
    int, "k0"_fs, "k1"_fs, "k2"_fs, "k3"_fs, "k4"_fs, "k5"_fs, "k6"_fs, "k7"_fs, "k8"_fs, "k9"_fs, "k10"_fs, "k11"_fs, "k12"_fs, "k13"_fs, "k14"_fs, "k15"_fs, "k16"_fs, "k17"_fs, "k18"_fs, "k19"_fs,
    "k20"_fs, "k21"_fs, "k22"_fs, "k23"_fs, "k24"_fs, "k25"_fs, "k26"_fs, "k27"_fs, "k28"_fs, "k29"_fs, "k30"_fs, "k31"_fs, "k32"_fs, "k33"_fs, "k34"_fs, "k35"_fs, "k36"_fs, "k37"_fs, "k38"_fs,
    "k39"_fs, "k40"_fs, "k41"_fs, "k42"_fs, "k43"_fs, "k44"_fs, "k45"_fs, "k46"_fs, "k47"_fs, "k48"_fs, "k49"_fs, "k50"_fs, "k51"_fs, "k52"_fs, "k53"_fs, "k54"_fs, "k55"_fs, "k56"_fs, "k57"_fs,
    "k58"_fs, "k59"_fs, "k60"_fs, "k61"_fs, "k62"_fs, "k63"_fs, "k64"_fs, "k65"_fs, "k66"_fs, "k67"_fs, "k68"_fs, "k69"_fs, "k70"_fs, "k71"_fs, "k72"_fs, "k73"_fs, "k74"_fs, "k75"_fs, "k76"_fs,
    "k77"_fs, "k78"_fs, "k79"_fs, "k80"_fs, "k81"_fs, "k82"_fs, "k83"_fs, "k84"_fs, "k85"_fs, "k86"_fs, "k87"_fs, "k88"_fs, "k89"_fs, "k90"_fs, "k91"_fs, "k92"_fs, "k93"_fs, "k94"_fs, "k95"_fs,
    "k96"_fs, "k97"_fs, "k98"_fs, "k99"_fs, "k100"_fs, "k101"_fs, "k102"_fs, "k103"_fs, "k104"_fs, "k105"_fs, "k106"_fs, "k107"_fs, "k108"_fs, "k109"_fs, "k110"_fs, "k111"_fs, "k112"_fs, "k113"_fs,
    "k114"_fs, "k115"_fs, "k116"_fs, "k117"_fs, "k118"_fs, "k119"_fs, "k120"_fs, "k121"_fs, "k122"_fs, "k123"_fs, "k124"_fs, "k125"_fs, "k126"_fs, "k127"_fs>{std::array<int, 128>{}};
