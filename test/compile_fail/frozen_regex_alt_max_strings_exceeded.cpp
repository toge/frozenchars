#include "frozenchars/frozen_regex.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars::literals;

// 重複選択肢 200 個（a）は一意化後 1 件だが、別の一意選択肢 65 個と合わせると MaxStrings=64 を超えて失敗すること
auto const r = frozenchars::frozen_regex<"a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|"
                                         "a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|"
                                         "a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|"
                                         "a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|k00|k01|k02|k03|k04|k05|k06|k07|k08|k09|k10|k11|k12|k13|k14|k15|k16|k17|k18|k19|"
                                         "k20|k21|k22|k23|k24|k25|k26|k27|k28|k29|k30|k31|k32|k33|k34|k35|k36|k37|k38|k39|k40|k41|k42|k43|k44|k45|k46|k47|k48|k49|"
                                         "k50|k51|k52|k53|k54|k55|k56|k57|k58|k59|k60|k61|k62|k63|k64"_fs,
                                         64>{};
