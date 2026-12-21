# Changelog

All notable changes to the ZERO-002-RTX kernel are documented here.

## [Unreleased]

### Changed

- Kernel name: `uname -r` and the kernel banner are now `6.18.68-android17-8-g<12-char commit hash>`,
  like a real GKI kernel, instead of `5.15.170-Android17-<name>`. The old kernel name is gone from the
  image, from `CONFIG_LOCALVERSION` and from the AnyKernel3 package. The uname spoof is kept.
- The uname spoof is renamed (`kernel/uname_spoof.c`, `/proc/uname_spoof`, `scripts/uname-spoof.sh`,
  `scripts/apply-uname-spoof.py`) and its `5.15` preset is replaced by `6.18`.
- The uname spoof leaves the BPF loader processes alone, so they keep the release given by
  `CONFIG_FAKE_UNAME_*`.
- CI: a swap file (`swap_gb`, 20 GiB by default) is created on the runner before building.

### Added

- Backport (ARM64) REVERTED: the Arm Optimized Routines for `memcpy`/`memmove`/`memcmp`/`strlen`/
  `strcmp`/`strncmp` (Linux 5.15) are not used. They issue unaligned LDP/STP (for example the
  64-byte tail copy at `dstend-64`), which raises an alignment fault on Device memory. Boot
  panicked at ~2.9 s in `__memcpy` called from `pil_init_image_trusted` (ESR 0x96000061, FSC=33).
  The original alignment-safe implementations are back and `memmove.o` is built again.
- Backport (MM): proactive memory compaction (`sysctl_compaction_proactiveness`, default `20`
  (as upstream; `echo 0 > /proc/sys/vm/compaction_proactiveness` turns it off),
  `vm.compaction_proactiveness` sysctl, `extfrag_for_order`, `proactive_compact_node`, and
  periodic `kcompactd` wakeups) from Linux 5.9/5.10 to reduce high-order allocation stalls.
- Backport (MM): lockless generation-counter optimization (`lru_drain_gen`) in
  `mm/swap.c:lru_add_drain_all_cpuslocked()` from Linux 5.8/5.10 to avoid redundant cross-CPU
  drain storms during reclaim and compaction. `lru_add_drain_all()` keeps taking the CPU hotplug
  lock (`get_online_cpus()`), as 4.14 requires.
- Backport (Net): updated `net/ipv4/tcp_bbr.c` to Linux 5.15 upstream (ACK aggregation
  compensation `extra_acked`, 1% pacing margin `bbr_pacing_margin_percent`, EDT inflight
  estimation, and `ICSK_CA_PRIV_SIZE` bumped from 88 to 104 bytes in
  `include/net/inet_connection_sock.h`).
- Backport (Syscall): added `futex_waitv` (Linux 5.16, syscall `__NR_futex_waitv` = 449)
  in `kernel/futex.c`, `include/uapi/linux/futex.h`, `include/linux/syscalls.h`,
  `include/uapi/asm-generic/unistd.h`, `arch/arm64/include/asm/unistd.h`, and
  `arch/arm64/include/asm/unistd32.h` (`__NR_syscalls` / `__NR_compat_syscalls` bumped to 450).
- Defconfig (Block/UFS 2.1): enabled `CONFIG_MQ_IOSCHED_KYBER=y` and
  `CONFIG_MQ_IOSCHED_DEADLINE=y` in `arch/arm64/configs/vendor/xiaomi/miatoll_defconfig`.
- Defconfig (Net/Crypto/FS/ZRAM): switched default qdisc from `CONFIG_DEFAULT_FQ_CODEL=y`
  to `CONFIG_DEFAULT_FQ=y` (for BBR EDT pacing); enabled `CONFIG_CRYPTO_CRC32_ARM64_CE=y`,
  `CONFIG_CRYPTO_CHACHA20_NEON=y`, `CONFIG_F2FS_FS_COMPRESSION=y` (`LZ4`/`ZSTD`), and
  `CONFIG_ZRAM_WRITEBACK=y`.
- Backport (Syscall): added `pidfd_getfd` (Linux 5.6, `__NR_pidfd_getfd` = 438) in
  `kernel/pid.c`, `include/linux/syscalls.h`, `include/uapi/asm-generic/unistd.h`, and
  `arch/arm64/include/asm/unistd32.h`.
- Backport (Syscall): added `faccessat2` (Linux 5.8, `__NR_faccessat2` = 439) and
  `AT_EACCESS` in `fs/open.c`, `include/uapi/linux/fcntl.h`, `include/linux/syscalls.h`,
  `include/uapi/asm-generic/unistd.h`, and `arch/arm64/include/asm/unistd32.h`.
- Backport (Prctl): added `PR_SET_IO_FLUSHER` (57) and `PR_GET_IO_FLUSHER` (58) (Linux 5.6)
  in `include/uapi/linux/prctl.h` and `kernel/sys.c`.
- Backport (MM): added `MADV_COLD` (20) and `MADV_PAGEOUT` (21) (Linux 5.4) in
  `include/uapi/asm-generic/mman-common.h` and `mm/madvise.c`.
- Root: new `MamboSU` build variant (RapliVx/KernelSU, branch `xxksu`, hookless via syscall-table
  tampering) through `scripts/integrate-mambosu.sh`; `variant` input also accepts `Todas` (Vanilla+BakaSU+MamboSU in parallel) and `BakaSU+MamboSU`.
  The `root` branch now includes everything from `Next` (sugov_ext/reflex, anti-lag fixes, HZ_250, CI).
- CI: `scripts/verify-config.sh` checks the resolved `.config` before the kernel is built.
  Options in `scripts/config-required.txt` must match or the build fails; drift between the
  defconfig and the resolved config only warns (known cases: `scripts/config-drift-known.txt`).
- CI: optional `tracing` input in `Build-Kernel.yaml` (off by default) for test builds that record
  scheduler/power events with perfetto. It enables `FTRACE` + `SCHED_TRACER` through
  `scripts/trace-config.sh`, publishes a separate `*-Trace` release and never marks it Estable.
- CI: every release now lists a SHA256 and attaches `<zip>.sha256`.
- CI: `validate.yml` also checks `integrate-bakasu.sh`, `fetch-clang.sh` and the new scripts, and
  `scripts/check-workflows.py` validates the workflow YAML and every inline `run` block.

### Changed

- Repository renamed to `JGRyuuTB/ZERO-002-RTX-Kernel`.
- Uname spoof renamed to ZeroTwo with identical behaviour:
  `kernel/zerotwo_uname.c`, `scripts/apply-zerotwo-uname.py`, `scripts/zerotwo-uname.sh`,
  `/proc/zerotwo_uname`, `ZEROTWO_UNAME_DEFAULT`, `ZEROTWO_UTS_RELEASE`.
- Default `CONFIG_LOCALVERSION` in the defconfig is now `-ZERO-002-RTX` (the workflow still
  overrides it with `kernel_name`).
- Single build workflow `Build-Kernel.yaml` for Vanilla and BakaSU; the old
  `Build-Vanilla.yaml` and `Build-BakaSU.yaml` were removed.
- `sugov_ext`: with the screen off the governor no longer pins `policy->min`. It keeps scaling
  with utilisation but is capped by the new `screen_off_max_freq` tunable (kHz, `0` = automatic,
  about 1/3 of the policy range). Write the policy's minimum frequency to get the old behaviour.
  Intended to reduce the lag of notifications that arrive while the display is off; not yet
  validated on a device.
- zram: the entropy estimate is now computed before the per-CPU compression stream is taken and
  only once per page (also on the `compress_again` retry). Same decision. The page is still
  scanned with preemption disabled (`kmap_atomic()`), so the gain is mainly avoiding a second
  scan on `compress_again`.
- `mm/vmscan.c`: `totalswap` is declared with the other locals of `get_scan_count()` instead of
  after a statement.
- Defconfig: `CONFIG_HZ_100` -> `CONFIG_HZ_250` (4 ms tick: finer slice preemption, `msleep()`
  and jiffies timeouts, load-balance interval). Revert to `CONFIG_HZ_100=y` if battery matters
  more than responsiveness.

[Unreleased]: https://github.com/JGRyuuTB/ZERO-002-RTX-Kernel/commits/main
