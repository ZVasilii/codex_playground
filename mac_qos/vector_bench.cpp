#include <arm_neon.h>
#include <pthread.h>
#include <pthread/qos.h>

#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>

constexpr int chains = 8, iterations = 65536, blocks = 512;
using Clock = std::chrono::steady_clock;

template<class V> using State = std::array<V, chains>;

static float32x4_t step(float32x4_t x, float32x4_t bias) {
    return vfmaq_n_f32(bias, x, -0.99999994f);
}
static float64x2_t step(float64x2_t x, float64x2_t bias) {
    return vfmaq_n_f64(bias, x, -0.9999999999999999);
}

template<class V>
__attribute__((noinline)) static void block(State<V>& state, V bias) {
    auto accum = state;
    for (int i = 0; i < iterations; ++i)
        for (auto& x : accum) x = step(x, bias);
    state = accum;
}

static void check(int rc, const char* op) {
    if (rc) {
        std::fprintf(stderr, "%s: %s\n", op, std::strerror(rc));
        std::exit(1);
    }
}

template<class V, class T>
static void run(const char* name, V bias, T, bool high, int round, State<V>& reference) {
    constexpr int lanes = sizeof(V) / sizeof(T);
    auto qos = high ? QOS_CLASS_USER_INTERACTIVE : QOS_CLASS_BACKGROUND;
    check(pthread_set_qos_class_self_np(qos, 0), "set QoS");
    qos_class_t actual{};
    check(pthread_get_qos_class_np(pthread_self(), &actual, nullptr), "get QoS");
    if (actual != qos) std::exit(1);

    State<V> state{};
    for (int k = 0; k < chains; ++k)
        for (int lane = 0; lane < lanes; ++lane)
            state[k][lane] = T(1 + k * lanes + lane);
    for (int i = 0; i < blocks / 4; ++i) block(state, bias);
    std::array<size_t, blocks> cpus;
    auto start = Clock::now();
    for (auto& cpu : cpus) {
        block(state, bias);
        check(pthread_cpu_number_np(&cpu), "sample CPU");
    }
    double seconds = std::chrono::duration<double>(Clock::now() - start).count();
    if (round == 0 && high) reference = state;
    if (std::memcmp(state.data(), reference.data(), sizeof(state)) != 0) {
        std::fputs("Final vector state differs between runs\n", stderr);
        std::exit(1);
    }
    std::map<size_t, int> histogram;
    for (auto cpu : cpus) ++histogram[cpu];
    double ops = double(blocks) * iterations * chains * lanes * 2;
    std::printf("%d %s %s %.3f ms %.3f GFLOP/s", round+1, name,
                high ? "interactive" : "background", seconds*1000, ops/seconds/1e9);
    for (auto [cpu, count] : histogram) std::printf(" %zu=%d", cpu, count);
    std::puts("");
}

int main() {
    State<float32x4_t> ref32{};
    State<float64x2_t> ref64{};
    for (int r = 0; r < 6; ++r)
        for (int precision = 0; precision < 2; ++precision)
            for (int slot = 0; slot < 2; ++slot) {
                bool high = slot == r % 2;
                if (precision == r % 2)
                    run("fp32", float32x4_t{1,2,3,4}, float{}, high, r, ref32);
                else
                    run("fp64", float64x2_t{1,2}, double{}, high, r, ref64);
            }
}
