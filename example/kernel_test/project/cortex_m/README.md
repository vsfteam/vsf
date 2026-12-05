# Cortex-M compiler example

The MDK and CMake projects build the same VSF list code for Cortex-M4 or
Cortex-M33. The Arm linker memory layout is shared by both projects. The
example is for build verification and has no board startup code.

From the repository root, initialize PLOOC if it is not already checked out.

```sh
git submodule update --init source/utilities/3rd-party/PLOOC/raw
```

In µVision, open `compiler.uvprojx` and build the Cortex-M4 or Cortex-M33
target. The project uses Arm Compiler 6 and `ARM::Cortex_DFP@1.1.0`.

With CMake 3.21 or later and GNU Arm Embedded on PATH, build either CPU in
a separate build directory.

```sh
cmake -S example/kernel_test/project/cortex_m -B build/cortex-m4-gcc -G Ninja -DVSF_CPU=cortex-m4
cmake --build build/cortex-m4-gcc
```

For Arm Compiler 6, use `script/cmake/compilers/armclang.cmake`. Set
`ARMCLANG_ROOT` to the installation directory containing `bin`, or put
the tools on PATH. The VSF target supplies the CPU to the compiler and
linker.

```sh
cmake -S example/kernel_test/project/cortex_m -B build/cortex-m33-armclang -G Ninja -DVSF_CPU=cortex-m33 \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/script/cmake/compilers/armclang.cmake"
cmake --build build/cortex-m33-armclang
```

For IAR, use `script/cmake/compilers/iararm.cmake` and set `IAR_ROOT` to
the Embedded Workbench installation directory or put the tools on PATH.
