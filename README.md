# C++ Systems Experiments

## mac_qos

This project measures how macOS thread quality of service (QoS) relates to CPU placement and throughput on Apple Silicon. Each benchmark samples the logical CPU during its trials.

| Target | Workload |
| --- | --- |
| `qos_bench` | Times a serial integer computation under interactive and background QoS. |
| `spsc_bench` | Measures single-producer, single-consumer queue throughput across four producer and consumer QoS combinations. |
| `vector_bench` | Measures single-thread FP32 and FP64 NEON arithmetic throughput on arm64. |

### Build and run

From the repository root on macOS, use CMake 3.16 or later and a C++17 compiler.

```sh
cmake -S mac_qos -B mac_qos/build -DCMAKE_BUILD_TYPE=Release
cmake --build mac_qos/build
./mac_qos/build/qos_bench
```

Run the other available targets from the same build directory. The [project README](mac_qos/README.md) documents the methodology, CPU sample interpretation, and M4 Pro results.
