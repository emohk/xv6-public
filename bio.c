// Select exactly one eviction policy.
// #define CACHE_FIFO
#define CACHE_LRU
// #define CACHE_CLOCK
// #define CACHE_SIEVE

#if defined(CACHE_FIFO) + defined(CACHE_LRU) + \
    defined(CACHE_CLOCK) + defined(CACHE_SIEVE) != 1
#error "Select exactly one buffer cache policy"
#elif defined(CACHE_FIFO)
#define POLICY "FIFO"
#elif defined(CACHE_LRU)
#define POLICY "LRU"
#elif defined(CACHE_CLOCK)
#define POLICY "CLOCK"
#elif defined(CACHE_SIEVE)
#define POLICY "SIEVE"
#endif

// Buffer cache.
//
// The buffer cache is a linked list of buf structures holding
// cached copies of disk block contents.  Caching disk blocks
// in memory reduces the number of disk reads and also provides
// a synchronization point for disk blocks used by multiple processes.
//
// Interface:
// * To get a buffer for a particular disk block, call bread.
// * After changing buffer data, call bwrite to write it to disk.
// * When done with the buffer, call brelse.
// * Do not use the buffer after calling brelse.
// * Only one process at a time can use a buffer,
//     so do not keep them longer than necessary.
//
// The implementation uses two state flags internally:
// * B_VALID: the buffer data has been read from the disk.
// * B_DIRTY: the buffer data has been modified
//     and needs to be written to disk.

#include "types.h"
#include "defs.h"
#include "param.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "fs.h"
#include "buf.h"
#include "cachestats.h"

struct {
  struct spinlock lock;
  struct buf buf[NBUF];

  // head.next is newest, head.prev oldest. CLOCK keeps the ring fixed.
  struct buf head;
  struct buf *hand;
  struct cachestats stats;
} bcache;

void
binit(void)
{
  struct buf *b;

  initlock(&bcache.lock, "bcache");

//PAGEBREAK!
  // Create linked list of buffers
  bcache.head.prev = &bcache.head;
  bcache.head.next = &bcache.head;
  for(b = bcache.buf; b < bcache.buf+NBUF; b++){
    b->dev = -1;  // No block assigned yet, even for device 0, block 0.
    b->next = bcache.head.next;
    b->prev = &bcache.head;
    initsleeplock(&b->lock, "buffer");
    bcache.head.next->prev = b;
    bcache.head.next = b;
  }
  bcache.hand = bcache.head.prev;
}

#ifndef CACHE_CLOCK
// Move b to the newest end. Caller holds bcache.lock.
static void
bnewest(struct buf *b)
{
  b->next->prev = b->prev;
  b->prev->next = b->next;
  b->next = bcache.head.next;
  b->prev = &bcache.head;
  bcache.head.next->prev = b;
  bcache.head.next = b;
}
#endif

// Count every candidate examined, including buffers pinned by the log.
// Filling a never-used slot is not an eviction.
static int
recyclable(struct buf *b)
{
  if(b->dev != (uint)-1)
    bcache.stats.inspections++;
  return b->refcnt == 0 && (b->flags & B_DIRTY) == 0;
}

// Caller holds bcache.lock. Unused slots start at the tail and are
// consumed in order before any assigned buffer needs to be evicted.
static struct buf*
bvictim(void)
{
  struct buf *b;

#if defined(CACHE_CLOCK) || defined(CACHE_SIEVE)
  int i;

  // One pass can clear every eligible bit. A second must find a
  // victim if any buffer is eligible. Skip the list sentinel on wrap.
  for(i = 0; i < 2*NBUF; i++){
    b = bcache.hand;
    if(b == &bcache.head)
      b = bcache.head.prev;
    bcache.hand = b->prev;
    if(!recyclable(b))
      continue;
    if(!b->visited)
      return b;
    b->visited = 0;
  }
#else
  for(b = bcache.head.prev; b != &bcache.head; b = b->prev)
    if(recyclable(b))
      return b;
#endif
  panic("bget: no buffers");
}

// Look through buffer cache for block on device dev.
// If not found, allocate a buffer.
// In either case, return locked buffer.
static struct buf*
bget(uint dev, uint blockno)
{
  struct buf *b;

  acquire(&bcache.lock);
  bcache.stats.requests++;

  // Is the block already cached?
  for(b = bcache.head.next; b != &bcache.head; b = b->next){
    if(b->dev == dev && b->blockno == blockno){
      bcache.stats.hits++;
#if defined(CACHE_CLOCK) || defined(CACHE_SIEVE)
      b->visited = 1;
#endif
      b->refcnt++;
      release(&bcache.lock);
      acquiresleep(&b->lock);
      return b;
    }
  }

  bcache.stats.misses++;
  b = bvictim();
  if(b->flags & B_VALID)
    bcache.stats.evictions++;
#if defined(CACHE_FIFO) || defined(CACHE_SIEVE)
  // SIEVE advances the hand before moving the victim. Survivors stay put.
  bnewest(b);
#endif
  b->dev = dev;
  b->blockno = blockno;
  b->flags = 0;
  b->visited = 0;
  b->refcnt = 1;
  release(&bcache.lock);
  acquiresleep(&b->lock);
  return b;
}

// Return a locked buf with the contents of the indicated block.
struct buf*
bread(uint dev, uint blockno)
{
  struct buf *b;

  b = bget(dev, blockno);
  if((b->flags & B_VALID) == 0) {
    iderw(b);
  }
  return b;
}

// Write b's contents to disk.  Must be locked.
void
bwrite(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("bwrite");
  b->flags |= B_DIRTY;
  iderw(b);
}

// Release a locked buffer.
// Only LRU changes the order on the last release.
void
brelse(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("brelse");

  releasesleep(&b->lock);

  acquire(&bcache.lock);
  b->refcnt--;
#ifdef CACHE_LRU
  if(b->refcnt == 0)
    bnewest(b);
#endif
  release(&bcache.lock);
}

void
bgetstats(struct cachestats *s)
{
  acquire(&bcache.lock);
  *s = bcache.stats;
  release(&bcache.lock);
  safestrcpy(s->policy, POLICY, sizeof(s->policy));
}

// Reset counters without disturbing cached blocks or the eviction hand.
void
bresetstats(void)
{
  acquire(&bcache.lock);
  memset(&bcache.stats, 0, sizeof(bcache.stats));
  release(&bcache.lock);
}
//PAGEBREAK!
// Blank page.

