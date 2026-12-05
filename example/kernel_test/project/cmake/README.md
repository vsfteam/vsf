# Kernel test projects

The Blinky CMake project builds the EDA demo from the existing kernel test
sources for MPS2 AN500 (Cortex-M7). From the repository root, with GNU Arm
Embedded and Ninja on PATH, run the following commands.

```sh
git submodule update --init source/utilities/3rd-party/PLOOC/raw
cmake -S example/kernel_test/project/cmake -B build/kernel-blinky -G Ninja
cmake --build build/kernel-blinky
```

## Cortex-M compiler example

The MDK and CMake projects build the same VSF list code for Cortex-M4 or
Cortex-M33. The Arm linker memory layout is shared by both projects. The
example is for build verification and has no board startup code.

In µVision, open [compiler.uvprojx](../mdk/compiler.uvprojx) and build the Cortex-M4 or Cortex-M33
target. The project uses Arm Compiler 6 and `ARM::Cortex_DFP@1.1.0`.

With CMake 3.21 or later and GNU Arm Embedded on PATH, build either CPU in
a separate build directory.

```sh
cmake -S example/kernel_test/project/cmake/compiler -B build/cortex-m4-gcc -G Ninja -DVSF_CPU=cortex-m4
cmake --build build/cortex-m4-gcc
```

For Arm Compiler 6, use `script/cmake/compilers/armclang.cmake`. Set
`ARMCLANG_ROOT` to the installation directory containing `bin`, or put
the tools on PATH. A board can set the linker's CPU name in
`VSF_ARMLINK_CPU` before including the Cortex-M target configuration
to override its default.

```sh
cmake -S example/kernel_test/project/cmake/compiler -B build/cortex-m33-armclang -G Ninja -DVSF_CPU=cortex-m33 \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/script/cmake/compilers/armclang.cmake"
cmake --build build/cortex-m33-armclang
```

For IAR, use `script/cmake/compilers/iararm.cmake` and set `IAR_ROOT` to
the Embedded Workbench installation directory or put the tools on PATH.
