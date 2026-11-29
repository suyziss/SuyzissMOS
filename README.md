# SuyzissOS

An experimental, from-scratch ARM64 operating system.

**Current milestone:** 0.4-dev — FDT memory discovery, 4 KiB physical page allocator, and interactive serial console.

SuyzissOS is not based on Android, AOSP, or the Linux kernel. The first target is QEMU's `virt` ARM64 machine. Physical-phone support is a later project requiring device-specific boot, display, input, power, and firmware work.

## Current implementation

- AArch64 entry point, early stack, and BSS initialization
- Freestanding C kernel built with general-purpose registers only until FP/SIMD access is explicitly initialized
- Preserve and parse QEMU's flattened device tree (FDT)
- Discover RAM from the device tree
- Validate FDT header, structure/string block bounds, property names, and token depth
- Reserve the kernel image, boot stack, FDT pages, FDT memreserve entries, and reserved-memory regions
- 4 KiB physical page allocator with allocation-state checks, double-free/NULL-free rejection, and overflow guards
- Boot-time allocator self-tests, also checked by the QEMU CI workflow
- PL011 UART output and input
- Interactive ANSI serial console with memory information and allocator self-test
- 2 KiB-aligned AArch64 exception vectors and fatal diagnostics

The allocator is an early single-core implementation. It manages up to 1 GiB from the first discovered RAM bank, is not SMP-safe, and does not yet provide virtual memory or a kernel heap. Additional RAM banks and dynamic memory hot-plug are not supported yet. The console is text-based over the emulated serial port; graphical framebuffer support is a later milestone.

## Build and run

Install Clang/LLVM, LLD, Make, and QEMU (`qemu-system-aarch64`), then:

```sh
make
make run
```

Use the terminal running QEMU:
- `1` — memory information
- `2` — allocate/free page test
- `R` — redraw console
- `Q` — halt the kernel

## Roadmap

- [x] 0.1: ARM64 entry, stack, BSS, serial output
- [x] 0.2: kernel logging and fatal diagnostics
- [x] 0.3: exception vectors and syndrome reporting
- [x] 0.4-dev: FDT RAM discovery, page allocator, serial console
- [ ] 0.5: MMU and virtual address foundations
- [ ] 0.6: generic timer and scheduler
- [ ] 0.7: device model and input
- [ ] 0.8: framebuffer and graphics
- [ ] 0.9: window server and UI framework
- [ ] 1.0: SuyzissOS Alpha

## Limitations

This is an experimental bring-up kernel, not a usable phone OS. There is no filesystem, networking, process isolation, touchscreen, battery management, graphical desktop, or physical-phone driver support yet.
