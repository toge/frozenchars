#include "frozenchars/log.hpp"

using namespace frozenchars;

// WithTimestamp=true なのに Timestamp NTTP を渡していないためコンパイルエラーになる
constexpr_log<16, 2, true> log_buf;
