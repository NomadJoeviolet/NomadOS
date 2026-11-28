# FreeRTOS-Kernel source provenance

- Upstream: https://github.com/FreeRTOS/FreeRTOS-Kernel
- Release: V11.3.3
- Commit: `89592801dd8b73329a7583719b7e3567b50910e5`
- Imported on: 2026-11-02
- Archive: https://api.github.com/repos/FreeRTOS/FreeRTOS-Kernel/tarball/89592801dd8b73329a7583719b7e3567b50910e5
- Downloaded archive SHA-256: `82f1c950c4e0f6af741131de7c5b5eada407b8bbde24a4c753c83387829521ee`

`freertos/` contains the complete unmodified upstream archive, including
`LICENSE.md`. Git submodule contents are not fetched; the selected GCC ARM_CM4F
port does not require them. Configuration, hooks, CPU integration and C++
wrappers live outside this directory in `NomadOS/rtos/port/freertos/`.

Normal builds never fetch source. The firmware entry invokes the upstream
CMake project with `freertos_config`, `FREERTOS_PORT=GCC_ARM_CM4F` and
`FREERTOS_HEAP=4`. The shared `third/CMakeLists.txt` intentionally does not add
the kernel: it is also used by host tests.
