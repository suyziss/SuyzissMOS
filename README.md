# SuyzissOS

An experimental, from-scratch ARM64 mobile operating system.

**Current milestone:** 0.3-dev — kernel logging, exception vectors, and fatal exception diagnostics.

SuyzissOS is not based on Android, AOSP, or the Linux kernel. The first target is QEMU's `virt` ARM64 machine. Physical-phone support is a later project requiring device-specific boot, display, input, power, and firmware work.

## Current implementation

- AArch64 entry point and early stack setup
- `.bss` zero-initialization
- PL011 UART output for QEMU `virt`
- Minimal structured kernel log messages
- 2 KiB-aligned AArch64 exception vector table (16 slots)
- Vector-base installation for the active EL1, EL2, or EL3
- Fatal exception diagnostics: vector index, CurrentEL, ESR, ELR, FAR, and SPSR
- GitHub Actions build and QEMU boot smoke test

The exception handler is intentionally terminal: it reports the fault and halts. Returning from arbitrary synchronous exceptions is not implemented yet.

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

Expected serial output includes:

```text
SuyzissOS 0.2-dev
[info] ARM64 entry reached
[info] stack and BSS initialized
[info] PL011 UART initialized
[info] exception vector table installed
[info] EL1/EL2/EL3 exception diagnostics ready
[info] kernel is running in polling mode
[boot] milestone 0.3 complete
```

Exit QEMU with `Ctrl+A`, then `X`.

## Project structure

```text
.
├── .github/workflows/kernel-ci.yml
├── Makefile
├── README.md
├── linker.ld
├── arch/aarch64/
│   ├── boot.S
│   └── vectors.S
└── kernel/
    ├── main.c
    ├── exception.c
    └── drivers/
        └── uart_pl011.c
```

## Roadmap

- [x] 0.1: ARM64 entry, stack, BSS, serial output
- [x] 0.2: basic kernel logging and fatal diagnostics
- [x] 0.3-dev: exception vectors and syndrome-register reporting
- [ ] 0.4: physical memory map and page allocator
- [ ] 0.5: MMU and address-space foundations
- [ ] 0.6: generic timer and scheduler
- [ ] 0.7: device model and input
- [ ] 0.8: framebuffer and graphics
- [ ] 0.9: window server and UI framework
- [ ] 1.0: SuyzissOS Alpha

## Design principles

1. Keep the kernel independent from application and UI code.
2. Put hardware-specific code behind a small HAL.
3. Prefer explicit interfaces and testable milestones.
4. Do not claim hardware support until tested on that hardware.
5. Keep early bring-up single-core and polling-based; add interrupts, virtual memory, scheduling, and SMP in separate milestones.

## Current limitations

This is a bring-up kernel, not a usable phone OS. It has no filesystem, networking, process isolation, touchscreen, battery management, graphical interface, or physical-phone drivers. QEMU serial output is the initial validation target.
