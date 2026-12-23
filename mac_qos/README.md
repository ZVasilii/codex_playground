# macOS pthread QoS on Apple Silicon

On an Apple M4 Pro, the benchmark sampled the thread on performance cores (P-cores) with `QOS_CLASS_USER_INTERACTIVE` and efficiency cores (E-cores) with `QOS_CLASS_BACKGROUND`. The same integer workload took a median of **121.4 ms on P-cores and 410.6 ms on E-cores** in the CMake Release build, a **3.38× throughput ratio**.

## Reproduce the experiment

From the project directory on macOS, with a C++17 compiler and CMake 3.16 or later:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/qos_bench
```

To interpret the CPU numbers on your own Mac, inspect its device tree:

```sh
ioreg -p IODeviceTree -n cpus -r -l | grep -E 'cpu[0-9]+@|"(logical-cpu-id|cluster-type)"'
```

Match each node's `logical-cpu-id` to its `cluster-type`. On the measured machine, CPUs 0–3 were E-cores and CPUs 4–11 were P-cores. In the benchmark output, `cpu_samples= 8=1000` means all 1,000 observations in that trial landed on logical CPU 8.

## Methodology

1. A single thread runs six pairs of trials. Each pair includes one trial per QoS class. Interactive runs first in odd pairs and background first in even pairs.
2. Before each trial, the thread calls `pthread_set_qos_class_self_np` with relative priority zero and checks the requested class with `pthread_get_qos_class_np`.
3. Starting from the same seed, the thread warms up for 20 million iterations, then times 100 million more with `std::chrono::steady_clock`. Each iteration shifts and XORs a 64-bit unsigned value and multiplies the result by a fixed constant. Each iteration depends on the previous result. The final checksum makes the computation observable.
4. After every 100,000 timed iterations the thread records its current logical CPU with `pthread_cpu_number_np`. The elapsed time includes these 1,000 probes. Histogram construction and printing occur after timing.

## Measurements

Both sessions used the same 12-core M4 Pro (8P + 4E), macOS 27.3.1 (26C91), arm64, and Apple Clang 21.0.0. The direct build used `-O3 -std=c++17 -Wall -Wextra`. CMake 4.3.2 Release used those flags plus `-DNDEBUG`.

| Build | Interactive median (min–max), ms | Background median (min–max), ms | Interactive throughput / background throughput |
|---|---:|---:|---:|
| Direct compiler invocation | 122.6 (111.2–125.0) | 405.4 (324.8–425.5) | 3.31× |
| CMake Release | 121.4 (111.0–123.5) | 410.6 (374.3–442.2) | 3.38× |

Each median uses six trials. Since every trial does the same amount of work, the throughput ratio is the background median elapsed time divided by the interactive median elapsed time. In each session, all 6,000 interactive samples were on P-cores and all 6,000 background samples were on E-cores. Every trial produced checksum `3260f2f86e834320`.

QoS is a scheduling request. A CPU sample identifies placement at one instant, and the thread can migrate between probes. These wall times include scheduling delays. Core frequency, thermal state, and competing load were uncontrolled, so the ratios describe this serial integer workload under the observed conditions.

## SPSC queue throughput

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target spsc_bench
./build/spsc_bench
```

Each trial starts one producer and one consumer. They exchange consecutive 64-bit sequence numbers through a 1,024-slot ring. Each thread sets and reads back its own QoS before accessing the queue. In the output, the first letter denotes the producer's requested placement and the second denotes the consumer's. P selects interactive QoS and E selects background QoS. The two CPU histograms show the placement actually sampled.

Both threads spin when they cannot progress. A release store to the head publishes each payload to the consumer's acquire load. A release store to the tail signals that the consumer finished reading the slot before the producer can reuse it via an acquire load. The two indices and the payload array start on separate 128-byte boundaries. Every trial begins with zeroed indices and finishes before an unsigned counter can wrap. The consumer checks every sequence number.

After 2^20 warm-up transfers, the producer waits for the queue to drain and starts the clock. Timing ends when the consumer finishes the last of 2^24 measured messages. The reported rate counts each delivered message once. Each worker samples its logical CPU every 65,536 measured messages (256 observations per worker per trial). Eight rounds rotate the order of the four directed pairings so each occupies every position twice. The measurement includes spinning, scheduler delays, and CPU probes. It measures sustained throughput and does not record individual message latency.

The coordinator sleeps between completion checks and joins the workers after the timed exchange ends. In a preliminary run with an immediate join on the producer, every sample of the background producer landed on a P-core. Those measurements were excluded from the comparison below. The experiment did not isolate the cause of the placement change.

### M4 Pro results

CMake Release, Apple Clang 21, `-O3 -DNDEBUG`. Rates are millions of delivered messages per second. Counts are samples on the requested core type out of 2,048 per role. All eight trials per pairing are included, even when a worker migrated. See the [per-trial rates and CPU histograms](spsc-m4-pro.txt).

| Producer → consumer | Median | Min–max | Producer matches | Consumer matches |
|---|---:|---:|---:|---:|
| P → P | 28.12 | 26.75–31.36 | 2009 | 2008 |
| P → E | 4.83 | 4.14–5.50 | 2020 | 2048 |
| E → P | 19.04 | 16.08–19.89 | 2048 | 2048 |
| E → E | 34.74 | 33.57–43.40 | 2048 | 2048 |

E → E had the highest median in this session. Changing the mixed pair from P → E to E → P increased median throughput by 3.94×. The queue continually exchanges payloads and shared indices, so the single-thread arithmetic result measures a different workload. These trials did not measure cache traffic, clock frequencies, or simultaneous residency on specific cores.

## Single-thread NEON arithmetic

Build and run the arm64 target with the same Release configuration:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target vector_bench
./build/vector_bench
```

The two kernels use 128-bit NEON vectors with four FP32 lanes or two FP64 lanes. Each loop iteration updates eight independent vector accumulators with a fused multiply-add. The Release executable contains eight `fmla.4s` or eight `fmla.2d` instructions per inner iteration (checked with `otool -tvV`). The working set fits in registers. Reported GFLOP/s counts two operations per lane per FMA and uses elapsed wall time, including loop overhead and CPU sampling.

Each trial warms up for 128 blocks and times 512 more, with 65,536 iterations per block. The thread verifies its QoS, samples its logical CPU after each timed block, and compares all final accumulator bits against the first interactive run of that precision. Six rounds alternate both precision order and QoS order.

| Kernel | Interactive median [min–max], GFLOP/s | Background median [min–max], GFLOP/s | Ratio of medians |
|---|---:|---:|---:|
| FP32 × 4 | 49.48 [41.61–72.77] | 13.95 [12.99–16.87] | 3.55× |
| FP64 × 2 | 21.61 [20.45–23.47] | 8.07 [5.48–8.58] | 2.68× |

On the M4 Pro, all 3,072 background samples per precision landed on E-cores. Interactive trials landed on P-cores in 3,015/3,072 FP32 samples and 3,005/3,072 FP64 samples. All trials are included. These rates characterize this arithmetic loop under macOS scheduling and dynamic frequency control. [Per-trial times, rates and CPU histograms](vector-m4-pro.txt).
