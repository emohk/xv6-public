// Exercise the kernel buffer cache through ordinary file reads.
#include "types.h"
#include "stat.h"
#include "user.h"
#include "fcntl.h"
#include "param.h"
#include "fs.h"
#include "cachestats.h"

// Direct blocks give one bget per read for the first four workloads.
// The large scan file also generates indirect-block lookups.
#define NFILES      10
#define BLOCKS      (NFILES * NDIRECT)
#define HOT         (BLOCKS / 5)
#define SMALL       8
#define SCANBLOCKS  (2 * NBUF)
#define READS       10000

enum { SEQUENTIAL, REPEATED, RANDOM, HOTCOLD, SCAN };
static int files[NFILES], scanfd;
static uchar buf[BSIZE];

static void
fail(char *msg)
{
  printf(2, "cachetest: %s\n", msg);
  exit();
}

// Unlink while open so exit frees the blocks even on a test failure.
static int
makefile(int first, int n)
{
  int fd, i;

  fd = open("cachetest.tmp", O_CREATE | O_RDWR);
  if(fd < 0 || unlink("cachetest.tmp") < 0)
    fail("cannot create temporary file");
  for(i = 0; i < n; i++){
    memset(buf, first+i, BSIZE);
    if(write(fd, buf, BSIZE) != BSIZE)
      fail("write failed");
  }
  return fd;
}

static void
readblock(int block)
{
  int fd, off;

  if(block < BLOCKS){
    fd = files[block / NDIRECT];
    off = (block % NDIRECT) * BSIZE;
  } else {
    fd = scanfd;
    off = (block - BLOCKS) * BSIZE;
  }
  if(seek(fd, off) != off || read(fd, buf, BSIZE) != BSIZE)
    fail("block read failed");
  if(buf[0] != block || buf[BSIZE-1] != block)
    fail("wrong block contents");
}

// Use the high bits of the same generator as usertests.
static uint seed;

static uint
randomblock(uint n)
{
  seed = seed * 1664525 + 1013904223;
  return (seed >> 8) % n;
}

// Round to hundredths. xv6 printf has no floating point or zero padding.
static void
ratio(uint n, uint d, int percent)
{
  uint value;

  if(d == 0){
    printf(1, "N/A\n");
    return;
  }
  value = (n * (percent ? 10000 : 100) + d/2) / d;
  printf(1, "%d.%d%d%s\n", value/100, value/10%10, value%10,
         percent ? "%" : "");
}

static void
run(int workload, char *name)
{
  int i, start, ticks;
  struct cachestats s;

  // Paired reads force both hands past any old hot blocks. Revisit
  // the last cacheful to set all bits, then fill with NBUF fresh
  // blocks so CLOCK and SIEVE start with their bits clear.
  for(i = 0; i < BLOCKS - NBUF; i++){
    readblock(i);
    readblock(i);
  }
  for(i = BLOCKS - 2*NBUF; i < BLOCKS; i++)
    readblock(i);
  seed = 1;
  if(resetcachestats() < 0)
    fail("cannot reset counters");
  start = uptime();
  for(i = 0; i < READS; i++){
    switch(workload){
    case SEQUENTIAL:
      readblock(i % BLOCKS);
      break;
    case REPEATED:
      readblock(i % SMALL);
      break;
    case RANDOM:
      readblock(randomblock(BLOCKS));
      break;
    case HOTCOLD:
      // Exactly four of every five reads target the hottest fifth.
      if(i % 5 < 4)
        readblock(randomblock(HOT));
      else
        readblock(HOT + randomblock(BLOCKS - HOT));
      break;
    case SCAN:
      if(i % 2 == 0)
        readblock((i/2) % SMALL);
      else
        readblock(BLOCKS + (i/2) % SCANBLOCKS);
      break;
    }
  }
  ticks = uptime() - start;
  if(getcachestats(&s) < 0)
    fail("cannot read counters");

  if(workload == SEQUENTIAL){
    printf(1, "Eviction policy: %s\n", s.policy);
    printf(1, "Cache capacity: %d blocks\n", NBUF);
  }
  printf(1, "\nWorkload: %s\n", name);
  printf(1, "Total requests: %d\n", s.requests);
  printf(1, "Cache hits: %d\n", s.hits);
  printf(1, "Cache misses: %d\n", s.misses);
  printf(1, "Hit ratio: ");
  ratio(s.hits, s.requests, 1);
  printf(1, "Miss ratio: ");
  ratio(s.misses, s.requests, 1);
  printf(1, "Evictions: %d\n", s.evictions);
  printf(1, "Candidate inspections: %d\n", s.inspections);
  printf(1, "Avg inspections per eviction: ");
  ratio(s.inspections, s.evictions, 0);
  printf(1, "Execution time: %d ticks\n", ticks);
}

int
main(void)
{
  int i;
  struct stat st;

  if(stat("cachetest.tmp", &st) == 0)
    fail("cachetest.tmp already exists");
  for(i = 0; i < NFILES; i++)
    files[i] = makefile(i * NDIRECT, NDIRECT);
  scanfd = makefile(BLOCKS, SCANBLOCKS);

  run(SEQUENTIAL, "Sequential Access");
  run(REPEATED, "Repeated Small Working Set");
  run(RANDOM, "Random Access");
  run(HOTCOLD, "Hot-Cold Access (80/20)");
  run(SCAN, "Sequential Scan Pollution");
  exit();
}
