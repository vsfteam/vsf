# Windows USB/IP UAC downlink

This integration test runs a UAC 1.0 playback device with the VSF USB device stack and Windows USB/IP backend. A Python client connects over loopback without a USB/IP kernel driver, sound card or physical USB device.

From the VSF repository root, using Ninja and Clang (or Visual Studio with ClangCL):

```powershell
git submodule update --init source/utilities/3rd-party/PLOOC/raw
cmake -S test/integration/component/usb/usbip_audio -B build/usbip-audio-thread -G Ninja -DCMAKE_C_COMPILER=clang -DVSF_USBIP_AUDIO_FIBER=OFF
cmake --build build/usbip-audio-thread
ctest --test-dir build/usbip-audio-thread --output-on-failure

cmake -S test/integration/component/usb/usbip_audio -B build/usbip-audio-fiber -G Ninja -DCMAKE_C_COMPILER=clang -DVSF_USBIP_AUDIO_FIBER=ON
cmake --build build/usbip-audio-fiber
ctest --test-dir build/usbip-audio-fiber --output-on-failure
```

Two CTest cases are registered in each build:

- `usbip_audio_downlink`: submits 6,000 PCM packets at 1,000 packets per second with at most eight URBs in flight (48 frames of four-channel, 16-bit audio at 48 kHz per packet), checking every reply sequence/length and the device packet counter.
- `usbip_audio_heap_preemption`: exercises an incoming USB/IP URB while `usbip_server_tx` holds the Windows heap lock during URB teardown (`HeapFree`), verifying that IRQ preemption is deferred until the heap lock is released so the second packet completes under both the default thread scheduler (`VSF_USBIP_AUDIO_FIBER=OFF`) and Fiber scheduling (`VSF_USBIP_AUDIO_FIBER=ON`).
