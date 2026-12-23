# Repository Guidelines

## Project structure

The C++ project lives in `mac_qos/`. Each benchmark has one source file and a matching CMake target. Use `qos_bench.cpp` for single-thread integer workloads, `spsc_bench.cpp` for producer–consumer queue transfers, and `vector_bench.cpp` for NEON arithmetic. Consult `mac_qos/README.md` for trial methodology and `*-m4-pro.txt` for recorded measurements. Keep generated binaries and local trial output in `mac_qos/build/`.

## Build and run

Use macOS, a C++17 compiler, and CMake 3.16 or later. Run these commands from the workspace root to configure a Release build, compile the integer benchmark, and run its trials.

```sh
cmake -S mac_qos -B mac_qos/build -DCMAKE_BUILD_TYPE=Release
cmake --build mac_qos/build --target qos_bench
./mac_qos/build/qos_bench
```

Substitute `spsc_bench` in the build and run commands for the queue benchmark. The `vector_bench` target requires an arm64 build.

## Coding style

Follow the existing four-space indentation and same-line opening braces. Use snake_case for functions and variables such as `set_qos` and PascalCase for types such as `Ring`. Keep changes compatible with C++17 and address compiler warnings from `-Wall -Wextra`.

## Verification

The project uses benchmark checks and has no separate test suite or coverage threshold. Run the affected executable. For unchanged integer workloads, compare trial checksums with the README. The queue benchmark checks every sequence number, and the vector benchmark checks accumulator bits. Inspect CPU histograms before attributing a timing difference to core placement. Treat the recorded M4 Pro timings as reference measurements.

## Commits and pull requests

This workspace has no Git history to establish a commit convention. Use a short imperative subject naming the affected benchmark. In a pull request, describe the workload change and give the verification command. For performance claims, include the CPU model, macOS and compiler versions, build configuration, and spread across repeated trials.
