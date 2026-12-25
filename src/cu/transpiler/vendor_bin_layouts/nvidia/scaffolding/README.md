# BAR0: the part's registers, listened to directly

The closest listen of the run channel on the part. NVML's Xid stamp and the Windows System log report a fault
second-hand and late. The part's own state sits first in its BAR0 register aperture: the 16 MiB block of memory-mapped
registers that the card exposes. The PGRAPH exception registers are inside it, an out-of-range register warp exception
among them. This module maps that aperture read-only, and reads 32-bit registers out of it.

It only ever reads. The map of the aperture is `PAGE_READONLY`, and the kernel cannot write the part, whatever an IOCTL
asks. The driver exposes no write control code. That matches the rule of the run channel everywhere else: it listens to
the part, and never writes it.

## Pieces

- `includes/compute/transpiler/transpiler_mmio/transpiler_mmio_calls.h`: the device name, the control codes, and the shape of a read and
  of the mapped extent, shared by the driver and the reader.
- `bar0_driver.c`: a software kernel driver. It reads the physical base and size of the aperture from its own service
  key (`Bar0Base`, `Bar0Size` under Parameters), and maps them read-only. It answers two controls: the extent that it
  mapped, and a bounded read of 32-bit registers. It binds to no PCI device; it does not contend with the vendor's driver for the
  part.
- `includes/platform/windows/windows_mmio_read.c`, the userspace reader: open the device, ask the extent, read
  registers.
- `mmio_read_check.c`: reads `PMC_BOOT_0` at offset 0, the register that names the chip. A value that is neither 0 nor
  all ones proves that the aperture has its map and the reads reach the part.
- `build_bar0.ps1`: compile and link the driver to `build/harness/mmio/bin/bar0_driver.sys` with `cl` and `link`
  against the WDK. `bar0_driver.vcxproj` builds it instead under a full WDK Visual Studio setup.
- `install_bar0.ps1`: find BAR0, load the service, start it.

## Build and load

The build of the driver needs the Windows Driver Kit (its kernel headers and libraries) and MSVC, from Visual Studio
2022 or the Build Tools. The load of a self-signed driver needs the machine in test-signing mode.

1. Build the driver:

   ```
   pwsh -File build_bar0.ps1
   ```

2. Turn on test signing, once, then reboot:

   ```
   bcdedit /set testsigning on
   ```

3. Sign the driver, load its service, and point it at BAR0 (elevated):

   ```
   pwsh -File install_bar0.ps1 -Sign
   ```

4. Read the part:

   ```
   build\harness\mmio\mmio_read_check.exe
   ```

   `PMC_BOOT_0` reads as a live chip-id value, the aperture mapped at `0xFA000000`, 16 MiB.

Give `mmio_read_check` a hex offset and a word count to read any registers: `mmio_read_check 0x1340 4`.

To remove the service: `pwsh -File install_bar0.ps1 -Remove`.

The protocol finds the timer register of the part through this driver. `imp protocol learn clock [<from> [<words>]]`
puts the ADVANCES qualifier at each register of a span of BAR0. It keeps the address of the first that advances in the
`.ksc` of the part, as `run answers <address> clock address` (`bus_clock.c`, beside the carrier). The carrier then reads
that register before and after each launch that it times. Where the service does not run, the command names the install
above and asks nothing.

## A read, not a probe

With a direct read of the register state, the part's own report gives the register boundary. No ask walks a register
count up until the part faults. The carrier already reads the same count through the driver
(`cubin_run.c`, the `registers <declared> <part>` line, from `cuFuncGetAttribute`); BAR0 is the richer listen behind
it. Some device registers clear on a read. Read only the offsets with a known purpose.
