# SuyzissOS

An experimental, from-scratch ARM64 mobile operating system.

**Current milestone:** 0.1 — bare-metal kernel bring-up in QEMU.

SuyzissOS is not based on Android, AOSP, or the Linux kernel. The first target is QEMU's `virt` ARM64 machine. Physical-phone support is a later project requiring device-specific boot, display, input, power, and firmware work.

## Current implementation

- AArch64 entry point in assembly
- Stack initialization
- `.bss` zero-initialization
- Minimal PL011 UART driver for QEMU `virt`
- Kernel boot banner and serial diagnostics

## Build requirements

- Clang/LLVM with the `aarch64-none-elf` target
- LLD
- Make
- QEMU with `qemu-system-aarch64`

On Debian/Ubuntu:

```sh
sudo apt update
sudo apt install clang lld make qemu-system-arm
```

## Build and run

```sh
make
make run
```

Or manually:

```sh
qemu-system-aarch64 \
  -machine virt -cpu cortex-a53 -m 256M \
  -display none -serial stdio -monitor none \
  -kernel build/suyzissos.elf
```

Expected serial output:

```text
SuyzissOS 0.1
[boot] ARM64 entry reached
[boot] stack and BSS ready
[hal] PL011 UART initialized
[kernel] hello from SuyzissOS
[boot] milestone 0.1 complete
```

Exit QEMU with `Ctrl+A`, then `X`.

## Project structure

```text
.
├── .github/workflows/kernel-ci.yml
├── Makefile
├── README.md
├── linker.ld
├── arch/aarch64/boot.S
└── kernel/
    ├── main.c
    └── drivers/uart_pl011.c
```

## Roadmap

- [x] 0.1: ARM64 entry, stack, BSS, serial output (implementation staged; CI verifies execution)
- [ ] 0.2: structured logging and panic handling
- [ ] 0.3: exception vectors and exception diagnostics
- [ ] 0.4: physical memory manager and MMU
- [ ] 0.5: timer and scheduler
- [ ] 0.6: device model and input
- [ ] 0.7: framebuffer and graphics
- [ ] 0.8: window server and UI framework
- [ ] 0.9: system services and application model
- [ ] 1.0: SuyzissOS Alpha

## Design principles

1. Keep the kernel independent from application and UI code.
2. Put hardware-specific code behind a small HAL.
3. Prefer explicit interfaces and testable milestones.
4. Do not claim hardware support until tested on that hardware.
5. Keep early bring-up single-core and polling-based; add interrupts, virtual memory, scheduling, and SMP in separate milestones.

## Current limitations

This is a bring-up kernel, not a usable phone OS. It has no filesystem, networking, process isolation, touchscreen, battery management, graphical interface, or physical-phone drivers. QEMU serial output is the first proof that the kernel executes independently.
