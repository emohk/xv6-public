// System-wide buffer cache counters, shared by the kernel and user programs.
struct cachestats {
  uint requests;
  uint hits;
  uint misses;
  uint evictions;
  uint inspections;
  char policy[8];
};
