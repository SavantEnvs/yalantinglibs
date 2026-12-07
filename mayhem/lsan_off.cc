// Leaks are not the bug class fuzzed here; keep ASan/UBSan, disable LSan.
extern "C" int __lsan_is_turned_off() { return 1; }
