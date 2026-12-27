#ifndef TEST_SUPPORT_EX_CRASHDUMP_PROCESS_PROBE_H
#define TEST_SUPPORT_EX_CRASHDUMP_PROCESS_PROBE_H

#include <optional>

std::optional<int> ExCrashdumpProcessProbe(int argc, const char **ppArgv);

#endif
