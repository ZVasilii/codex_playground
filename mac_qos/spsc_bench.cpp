#include <pthread.h>
#include <pthread/qos.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

using Clock = std::chrono::steady_clock;
constexpr unsigned capacity = 1024;
constexpr unsigned warmup = 1u << 20;
constexpr unsigned messages = 1u << 24;
constexpr unsigned stride = 1u << 16;
using Samples = std::array<size_t, messages / stride>;
static_assert(std::atomic<unsigned>::is_always_lock_free);

struct Ring {
    alignas(128) std::atomic<unsigned> head{0};
    alignas(128) std::atomic<unsigned> tail{0};
    alignas(128) std::array<uint64_t, capacity> slots;
};

static void check(int rc, const char* op) {
    if (rc) {
        std::fprintf(stderr, "%s: %s\n", op, std::strerror(rc));
        std::exit(1);
    }
}

static void set_qos(bool high) {
    auto qos = high ? QOS_CLASS_USER_INTERACTIVE : QOS_CLASS_BACKGROUND;
    check(pthread_set_qos_class_self_np(qos, 0), "set QoS");
    qos_class_t actual{};
    check(pthread_get_qos_class_np(pthread_self(), &actual, nullptr), "get QoS");
    if (actual != qos) {
        std::fputs("QoS readback mismatch\n", stderr);
        std::exit(1);
    }
}

static void sample(unsigned seq, Samples& samples) {
    if (seq >= warmup && seq % stride == 0)
        check(pthread_cpu_number_np(&samples[(seq - warmup) / stride]), "sample CPU");
}

static void print_samples(Samples samples) {
    std::sort(samples.begin(), samples.end());
    for (auto it = samples.begin(); it != samples.end();) {
        auto end = std::upper_bound(it, samples.end(), *it);
        std::printf(" %zu=%td", *it, end - it);
        it = end;
    }
}

static void trial(int round, bool producer_high, bool consumer_high) {
    Ring q;
    Samples prod{}, cons{};
    Clock::time_point start, finish;
    std::atomic<bool> drained{false};
    std::thread consumer([&] {
        set_qos(consumer_high);
        for (unsigned seq = 0; seq < warmup + messages; ++seq) {
            while (q.head.load(std::memory_order_acquire) == seq) {}
            if (q.slots[seq % capacity] != seq) {
                std::fprintf(stderr, "Sequence mismatch at %u\n", seq);
                std::exit(1);
            }
            q.tail.store(seq + 1, std::memory_order_release);
            sample(seq, cons);
        }
        finish = Clock::now();
        drained.store(true, std::memory_order_release);
    });
    std::thread producer([&] {
        set_qos(producer_high);
        for (unsigned seq = 0; seq < warmup + messages; ++seq) {
            if (seq == warmup) {
                while (q.tail.load(std::memory_order_acquire) != warmup) {}
                start = Clock::now();
            }
            while (seq - q.tail.load(std::memory_order_acquire) == capacity) {}
            q.slots[seq % capacity] = seq;
            q.head.store(seq + 1, std::memory_order_release);
            sample(seq, prod);
        }
    });
    // Joining a running worker can affect its scheduling priority on macOS.
    while (!drained.load(std::memory_order_acquire))
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    producer.join();
    consumer.join();
    double seconds = std::chrono::duration<double>(finish - start).count();
    std::printf("%d %c>%c %.3f Mmsg/s producer:", round,
                producer_high ? 'P' : 'E', consumer_high ? 'P' : 'E',
                messages / seconds / 1e6);
    print_samples(prod);
    std::printf(" consumer:");
    print_samples(cons);
    std::puts("");
}

int main() {
    for (int round = 0; round < 8; ++round) {
        for (int i = 0; i < 4; ++i) {
            int pairing = (round + i) % 4;
            trial(round + 1, pairing < 2, pairing % 2 == 0);
        }
    }
}
