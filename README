# Buffer cache eviction in xv6 (x86)

This fork of [MIT's xv6](https://github.com/mit-pdos/xv6-public) compares **FIFO, LRU, CLOCK and SIEVE** in the kernel's disk buffer cache. A user program runs five workloads inside xv6 and reads kernel counters to measure cache hits, misses and eviction costs.

**SIEVE reduced cache misses by 39.8% compared with stock LRU on the hot-cold workload**, from 3,168 to 1,908 misses in 10,000 requests. Median runtime fell from 125 to 115 xv6 ticks. The advantage depended on the workload. On the scan workload with interleaved hot reads, LRU, CLOCK and SIEVE all recorded exactly 5,009 misses.

[Results](#results) · [Kernel implementation](#kernel-implementation) · [Run the benchmark](#run-the-benchmark) · [Methodology](#methodology)

## Results

### Cache hit rate

| Workload   |   FIFO |    LRU |  CLOCK |      SIEVE |
| :--------- | -----: | -----: | -----: | ---------: |
| Sequential |  0.00% |  0.00% |  0.00% |      0.00% |
| Repeated   | 99.92% | 99.92% | 99.92% |     99.92% |
| Random     | 25.26% | 25.31% | 25.48% |     25.43% |
| Hot-cold   | 59.38% | 68.32% | 71.36% | **80.92%** |
| Scan       | 50.82% | 64.20% | 64.20% |     64.20% |

The cache holds **30 blocks of 512 bytes each** (15 KiB). The results reflect how each workload uses that space.

- **Hot-cold.** The 24 frequently accessed blocks fit in the cache, leaving six slots for the other 96 blocks. SIEVE led LRU by 12.60 percentage points and CLOCK by 9.56 points.
- **Random.** The cache holds a quarter of the 120-block dataset. All four hit rates were close to 25%.
- **Sequential and repeated.** Cycling through 120 blocks produced no hits. Cycling through eight blocks produced only eight misses per policy.
- **Scan.** Three policies tied on misses, but CLOCK examined 7,144 candidates to select victims. SIEVE examined 5,018 and LRU examined 5,009.

<details>
<summary><strong>Eviction cost and execution time</strong></summary>

**Average candidates inspected per eviction** includes candidates skipped during victim selection. It excludes the initial lookup for the requested block.

| Workload   | FIFO |  LRU | CLOCK | SIEVE |
| :--------- | ---: | ---: | ----: | ----: |
| Sequential | 1.00 | 1.00 |  1.00 |  1.00 |
| Repeated   | 1.00 | 1.00 |  1.00 |  1.00 |
| Random     | 1.00 | 1.00 |  1.30 |  1.19 |
| Hot-cold   | 1.00 | 1.00 |  2.28 |  1.30 |
| Scan       | 1.00 | 1.00 |  1.43 |  1.00 |

**Median execution time in xv6 ticks** across three runs per policy. Timing depends on the host and QEMU configuration.

| Workload   | FIFO | LRU | CLOCK | SIEVE |
| :--------- | ---: | --: | ----: | ----: |
| Sequential |  182 | 181 |   183 |   180 |
| Repeated   |  101 | 100 |   101 |    99 |
| Random     |  160 | 160 |   162 |   160 |
| Hot-cold   |  133 | 125 |   125 |   115 |
| Scan       |  165 | 151 |   153 |   151 |

</details>

<details>
<summary><strong>Raw kernel counters and miss rates</strong></summary>

The cache was full at the start of each measured workload, so every miss caused an eviction. Filling an unused buffer would count as a miss only.

| Workload   | Policy   |  Hits | Misses | Miss rate | Inspections |
| :--------- | :------- | ----: | -----: | --------: | ----------: |
| Sequential | All four |     0 | 10,000 |   100.00% |      10,000 |
| Repeated   | All four | 9,992 |      8 |     0.08% |           8 |
| Random     | FIFO     | 2,526 |  7,474 |    74.74% |       7,474 |
| Random     | LRU      | 2,531 |  7,469 |    74.69% |       7,469 |
| Random     | CLOCK    | 2,548 |  7,452 |    74.52% |       9,675 |
| Random     | SIEVE    | 2,543 |  7,457 |    74.57% |       8,857 |
| Hot-cold   | FIFO     | 5,938 |  4,062 |    40.62% |       4,062 |
| Hot-cold   | LRU      | 6,832 |  3,168 |    31.68% |       3,168 |
| Hot-cold   | CLOCK    | 7,136 |  2,864 |    28.64% |       6,537 |
| Hot-cold   | SIEVE    | 8,092 |  1,908 |    19.08% |       2,487 |
| Scan       | FIFO     | 7,111 |  6,881 |    49.18% |       6,881 |
| Scan       | LRU      | 8,983 |  5,009 |    35.80% |       5,009 |
| Scan       | CLOCK    | 8,983 |  5,009 |    35.80% |       7,144 |
| Scan       | SIEVE    | 8,983 |  5,009 |    35.80% |       5,018 |

</details>

## Kernel implementation

The eviction policies share xv6's buffer list, linear lookup and locking in [`bio.c`](bio.c). A buffer is eligible for eviction only when `refcnt == 0` and `B_DIRTY` is clear.

| Policy      | On a hit                                        | When space is needed                                                                            |
| :---------- | :---------------------------------------------- | :---------------------------------------------------------------------------------------------- |
| FIFO        | Keep insertion order                            | Evict the oldest eligible block.                                                                |
| LRU (stock) | Move the block to the front on its last release | Evict the least recently used eligible block.                                                   |
| CLOCK       | Set the reference bit                           | Scan a fixed ring and replace the victim in its slot.                                           |
| SIEVE       | Set the visited bit                             | Scan toward newer entries, leave survivors in place and insert the new block at the newest end. |

CLOCK and SIEVE both start new blocks with a clear bit. When the hand finds an eligible block with its bit set, it clears the bit and moves on. **The key difference is where the incoming block goes.** CLOCK reuses the victim's position. SIEVE preserves insertion order, so the hand can encounter a new block before revisiting older blocks that survived a previous pass.

The SIEVE implementation follows Section 3, Algorithm 1 of [Zhang et al., _SIEVE Is Simpler Than LRU_ (NSDI 2024)](https://www.usenix.org/system/files/nsdi24-zhang-yazhuo.pdf).

## Run the benchmark

You'll need GNU Make, QEMU for x86 and a compiler that targets 32-bit x86 ELF. If your host requires a cross-compiler, pass the appropriate `TOOLPREFIX` to Make, for example `TOOLPREFIX=i386-jos-elf-`.

**1. Select a policy.** Enable exactly one definition at the top of [`bio.c`](bio.c). LRU is the default.

```c
// #define CACHE_FIFO
#define CACHE_LRU
// #define CACHE_CLOCK
// #define CACHE_SIEVE
```

**2. Build and boot from the host.** The published results use one virtual CPU.

> **Warning:** `make clean` deletes the xv6 disk images and any files saved inside them. Back up anything you need first. The benchmark requires 181 free filesystem blocks for temporary files. xv6 can panic if it runs out of space.

```sh
make clean
make qemu-nox CPUS=1
```

**3. Run [`cachetest`](cachetest.c) at the xv6 shell.** Run it alone because the counters are system-wide.

```sh
cachetest
```

Run the command three times per policy to reproduce the timing comparison. Press **Ctrl+A**, then **X**, to exit QEMU. Select the next policy and rebuild from a fresh image.

## Methodology

| Workload   | Access pattern for 10,000 block reads                                                  |
| :--------- | :------------------------------------------------------------------------------------- |
| Sequential | Cycle through 120 blocks in order.                                                     |
| Repeated   | Cycle through the same eight blocks.                                                   |
| Random     | Choose pseudorandomly among 120 blocks.                                                |
| Hot-cold   | Direct four of every five reads to 24 hot blocks and the fifth to the remaining 96.    |
| Scan       | Alternate reads of eight hot blocks with sequential reads of a separate 60-block file. |

**Measurement.** The benchmark creates its files before measurement. Before each workload it performs the same 240 warm-up reads, sets the random seed to 1 and calls `resetcachestats()`. Resetting the counters leaves cached blocks in place. The program measures elapsed time with `uptime()` and calls `getcachestats()` before printing.

**Why Scan has 13,992 requests.** The counters record every call to `bget()`, including filesystem metadata accesses. Each of the first four workloads uses direct blocks and generates 10,000 requests. Scan also accesses the file's indirect block 3,992 times. Its hit rate includes those requests.

**Reproducibility.** Each policy ran three times under QEMU 11.2.0 with one virtual CPU and 512 MiB of RAM, using `i686-elf-gcc` 16.2.0. The counters matched across runs. The fixed seed repeats one access sequence, so these results describe one cache size and one trace per workload.

**Correctness checks.** All four builds passed `usertests` and completed a separate two-CPU `stressfs` run. Run these checks separately from the benchmark and use a fresh image for `usertests`.

## Upstream xv6

This project extends [MIT's x86 xv6](https://github.com/mit-pdos/xv6-public), a teaching operating system based on Unix Version 6. MIT now maintains the [RISC-V version](https://github.com/mit-pdos/xv6-riscv).

<details>
<summary><strong>Original xv6 credits and acknowledgments</strong></summary>

The code in the files that constitute xv6 is Copyright 2006–2018 Frans Kaashoek, Robert Morris, and Russ Cox.

xv6 draws on John Lions's _Commentary on UNIX 6th Edition_ and the following sources.

- **JOS** — `asm.h`, `elf.h`, `mmu.h`, `bootasm.S`, `ide.c`, `console.c` and others
- **Plan 9** — `entryother.S`, `mp.h`, `mp.c` and `lapic.c`
- **FreeBSD** — `ioapic.c`
- **NetBSD** — `console.c`

The original authors credit Russ Cox (context switching, locking), Cliff Frey, Xiao Yu, Nickolai Zeldovich and Austin Clements.

For all bug reporters and patch contributors, see the [original xv6 README](https://github.com/mit-pdos/xv6-public/blob/master/README). The [MIT xv6 course page](https://pdos.csail.mit.edu/6.828/) provides further reading.

</details>
