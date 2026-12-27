// Only in the build with MemorySanitizer: each place in the code reports once. The game reads some of its unwritten members in every picture, and
// writing a report takes a hundredth of a second. The linker sends the calls of the instrumented code here (--wrap in CMakeLists.txt).
#if __has_feature(memory_sanitizer)
extern "C" void __real___msan_warning_with_origin(unsigned origin);
extern "C" __attribute__((noinline, no_sanitize("memory"))) void __wrap___msan_warning_with_origin(unsigned origin)
{
    enum { kPlaces = 1 << 14 };
    static void* places[kPlaces];
    void* here = __builtin_return_address(0);
    for (unsigned i = (unsigned)((unsigned long long)here * 2654435761u >> 8) % kPlaces, n = 0; n < kPlaces; n++, i = (i + 1) % kPlaces) {
        if (places[i] == here) return;
        if (places[i]) continue;
        places[i] = here;
        __real___msan_warning_with_origin(origin);
        return;
    }
}
#endif
