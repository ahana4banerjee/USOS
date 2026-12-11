# USOS Stage 8 — Final Integration & Developer Experience Report

**Document Version:** 1.0.0  
**Date:** 2026-12-11  
**ESP-IDF Version:** `v5.5.6` (`xtensa-esp-elf`)  
**Related Documents:** [ADR-001](file:///d:/Projects/College/USOS/docs/architecture/ADR-001-Build-Framework-and-Integration-Mechanism.md) | [Architecture.md](file:///d:/Projects/College/USOS/Architecture.md) | [Stage7_Telemetry_Benchmark_Report.md](file:///d:/Projects/College/USOS/docs/testing/Stage7_Telemetry_Benchmark_Report.md)

---

## 1. Implementation Summary

Stage 8 eliminates all manual `__wrap_*`, `__real_*`, and trampoline boilerplate from application source files. Developers now integrate USOS using strictly:
1. `#include "usos.h"`
2. `USOS_ADAPTER(...)` (plus `usos_register_adapter(TARGET ${COMPONENT_LIB})` in `main/CMakeLists.txt`).

---

## 2. Files Added & Modified

- **CMake Automation:** [cmake/usos_cmake_helpers.cmake](file:///d:/Projects/College/USOS/cmake/usos_cmake_helpers.cmake)
- **Refactored Zero-Boilerplate Examples:**
  - [examples/baseline_sensors/main/main.c](file:///d:/Projects/College/USOS/examples/baseline_sensors/main/main.c) & [examples/baseline_sensors/main/CMakeLists.txt](file:///d:/Projects/College/USOS/examples/baseline_sensors/main/CMakeLists.txt)
  - [examples/stage2_wrap_proof/main/main.c](file:///d:/Projects/College/USOS/examples/stage2_wrap_proof/main/main.c)
  - [examples/stage4_fault_injection/main/main.c](file:///d:/Projects/College/USOS/examples/stage4_fault_injection/main/main.c)
  - [examples/stage5_fault_injection/main/main.c](file:///d:/Projects/College/USOS/examples/stage5_fault_injection/main/main.c)
  - [examples/stage6_adaptive/main/main.c](file:///d:/Projects/College/USOS/examples/stage6_adaptive/main/main.c)
- **Host Unit Tests:** [tests/unit/test_stage8.c](file:///d:/Projects/College/USOS/tests/unit/test_stage8.c), [tests/unit/test_stage8_drivers.c](file:///d:/Projects/College/USOS/tests/unit/test_stage8_drivers.c), [tests/unit/CMakeLists.txt](file:///d:/Projects/College/USOS/tests/unit/CMakeLists.txt)
- **Documentation:** [README.md](file:///d:/Projects/College/USOS/README.md), [Architecture.md](file:///d:/Projects/College/USOS/Architecture.md), [Roadmap.md](file:///d:/Projects/College/USOS/Roadmap.md), [CHANGELOG.md](file:///d:/Projects/College/USOS/CHANGELOG.md), [ADR-001](file:///d:/Projects/College/USOS/docs/architecture/ADR-001-Build-Framework-and-Integration-Mechanism.md)

---

## 3. Wrapper-Generation & CMake Mechanism

`usos_register_adapter(TARGET <target> [WRAP_SYMBOLS ...] [SOURCES ...])` performs:
1. **Symbol Resolution:** Uses explicit `WRAP_SYMBOLS` if provided, or automatically scans `main.c` (or `SOURCES`) for `.wrapped_symbol = "<sym>"` entries.
2. **Validation & Deduplication:** Rejects invalid C identifiers (`FATAL_ERROR`) and deduplicates repeated symbols (`list(REMOVE_DUPLICATES)`).
3. **Build-Directory Codegen:** Generates `${CMAKE_CURRENT_BINARY_DIR}/usos_gen/usos_generated_wrappers.c` containing `extern int __real_<sym>(float *)`, `static int __usos_tramp_<sym>(...)`, and `int __wrap_<sym>(float *)` delegating to `usos_wrap_dispatch("<sym>", ...)`. Only rewrites the file if contents changed so incremental builds remain fast.
4. **Target & Linker Propagation:** Attaches the generated file to `TARGET` via `target_sources(...)`, sets `USOS_CMAKE_ADAPTER_REGISTERED=1`, and propagates `-Wl,--wrap=app_main` + `-Wl,--wrap=<sym>` to the final executable (`idf_build_set_property(LINK_OPTIONS ...)` on ESP-IDF, `target_link_options(...)` on host).

---

## 4. Before vs. After Application Integration (`examples/baseline_sensors/main/main.c`)

- **Before (Stage 7):** `main.c` had 64 lines including 4 `extern int __real_*` declarations, 4 `static int tramp_*` functions, and 4 `int __wrap_*` functions, plus `WRAP_SYMBOLS` repeated in `main/CMakeLists.txt`.
- **After (Stage 8):** `main.c` is **49 lines** containing strictly `#include "usos.h"`, `USOS_ADAPTER(...)`, and unmodified `app_main()` driver calls; `main/CMakeLists.txt` calls `usos_register_adapter(TARGET ${COMPONENT_LIB})`.

---

## 5. Validation & Performance Results

- **Host Unit Tests (`-std=c11 -Wall -Wextra -Werror`):** `7/7` CTest suites (`stage2_unit_tests` through `stage8_unit_tests`) passed in `1.37 s`. `test_stage8` verified CMake wrapper generation, duplicate symbol deduplication (`Mock_DHT_Read` listed twice), multi-symbol `--wrap` interception, error propagation, and invalid adapter bounds rejection.
- **ESP-IDF `v5.5.6` Build & Linker Verification:**
  - `examples/baseline_sensors` generated `build/esp-idf/main/usos_gen/usos_generated_wrappers.c`, compiled it into `libmain.a`, and produced `usos_baseline_sensors.bin` (`0xe5800` B — **0 B size delta** vs. Stage 7).
  - `xtensa-esp32-elf-nm` verified `__wrap_app_main` (`400d93fc`), `__wrap_DHT_Read` (`400de4b4`), `__wrap_BMP280_ReadPressure` (`400de4c8`), `__wrap_HCSR04_ReadDistance` (`400de4dc`), and `__wrap_LDR_ReadRaw` (`400de4f0`) in `usos_baseline_sensors.elf`.
  - Incremental `idf.py build` completed cleanly without unnecessary regeneration.
- **Wokwi Validation Status:** **Wokwi Simulation Validated** (`60.6 s` live run of refactored `examples/baseline_sensors`, `Compile time: Dec 11 2026 20:15:16`, `version: 3b7b9a5-dirty`):
  - `USOS: Initialized (4 sensors registered)` at `I (1903)`, `MQTT connected (broker=mqtt://broker.hivemq.com:1883)` at `I (5998)`.
  - Auto-generated `--wrap` wrappers transparently intercepted `DHT_Read` (`24.0→50.3°C`, `H=40.0→26.0%`), `BMP280_ReadPressure` (`rc=-1` → `COMM_FAILURE` → `ISOLATED` at `I (9783)`), `HCSR04_ReadDistance` (`45.5→229.0→319.6cm`), and `LDR_ReadRaw` (`1001→3431`), with adaptive transitions (`2000→4882→2000 ms`), `ram=10,315 B`, `obs_q drops=0`, steady-state CPU `2.0%–5.3%`, and live updates confirmed on the NOC dashboard.
- **Physical Hardware:** **Physical Hardware Validation Pending**.

---

## 6. Known Limitations

- Tier 1 `--wrap` applies to non-inlined C driver symbols with signature `int fn(float *)`. C++ methods, `static inline` header-only drivers, and closed-source binaries continue to require Tier 2 explicit shims.
