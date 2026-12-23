// Leak detection is off by default for every ASan target (docs/rules/c.md); ASan and UBSan stay on.
extern "C" int __lsan_is_turned_off() { return 1; }
