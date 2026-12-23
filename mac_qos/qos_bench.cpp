#include <pthread.h>
#include <pthread/qos.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static void check(int error, const char* operation) {
    if (error) {
        std::fprintf(stderr, "%s: %s\n", operation, std::strerror(error));
        std::exit(1);
    }
}

// One serial dependency chain, with defined unsigned wraparound.
__attribute__((noinline)) static uint64_t compute(uint64_t x) {
    for (int i = 0; i < 100000; ++i) {
        x ^= x >> 17;
        x *= 0x2545f4914f6cdd1dULL;
    }
    return x;
}

int main() {
    using clock = std::chrono::steady_clock;
    for (int pair = 0; pair < 6; ++pair) {
        for (int slot = 0; slot < 2; ++slot) {
            bool high = slot == pair % 2;
            auto qos = high ? QOS_CLASS_USER_INTERACTIVE : QOS_CLASS_BACKGROUND;
            check(pthread_set_qos_class_self_np(qos, 0), "set QoS");
            qos_class_t actual{};
            check(pthread_get_qos_class_np(pthread_self(), &actual, nullptr), "get QoS");
            if (actual != qos) {
                std::fputs("QoS readback mismatch\n", stderr);
                return 1;
            }
            uint64_t x = 1;
            for (int i = 0; i < 200; ++i) x = compute(x);
            std::array<size_t, 1000> samples;
            auto start = clock::now();
            for (auto& cpu : samples) {
                x = compute(x);
                check(pthread_cpu_number_np(&cpu), "sample CPU");
            }
            double ms = std::chrono::duration<double, std::milli>(clock::now() - start).count();
            std::printf("%d %s %.3f ms checksum=%llx cpu_samples=", pair + 1,
                        high ? "interactive" : "background", ms, (unsigned long long)x);
            std::array<unsigned, 256> counts{};
            for (auto cpu : samples) {
                if (cpu >= counts.size()) return 1;
                ++counts[cpu];
            }
            for (size_t i = 0; i < counts.size(); ++i)
                if (counts[i]) std::printf(" %zu=%u", i, counts[i]);
            std::puts("");
        }
    }
}
