# Kernel test projects

The Blinky CMake project builds the EDA demo from the existing kernel test
sources for MPS2 AN500 (Cortex-M7). From the repository root, with GNU Arm
Embedded and Ninja on PATH, run the following commands.

```sh
git submodule update --init source/utilities/3rd-party/PLOOC/raw
cmake -S example/kernel_test/project/cmake -B build/kernel-blinky -G Ninja
cmake --build build/kernel-blinky
```

## Arm Compiler 6

Set `ARMCLANG_ROOT` to the installation directory containing `bin`, or put
the tools on PATH. From the repository root, use a separate build directory
with the Arm Compiler 6 toolchain file.

```sh
cmake -S example/kernel_test/project/cmake -B build/kernel-blinky-armclang -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/script/cmake/compilers/armclang.cmake"
cmake --build build/kernel-blinky-armclang
```

The build uses the existing MDK `Blinky.sct` scatter file. Board
configurations can set `VSF_ARMLINK_CPU` before including the Cortex-M
target to override its linker CPU name.
