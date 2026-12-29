/* Copyright (C) 1998-2000  Matthes Bender  RedWolf Design */

/* Fixed point math extracted from ALLEGRO by Shawn Hargreaves */

/* The Clonk engine uses fixed point math for exact object positions.
   This is rather silly. Nowadays we should simply use floats. However,
	 I never dared changing the whole thing. */

typedef int32_t fixed; /* port: was long (32 bit on Win32, 64 bit on LP64) - sync/savegame relevant */

#define FIXED fixed

inline fixed itofix(int x) 
  { 
  return (fixed) ((uint32_t) x << 16); /* port: defined wrap-around as on Win32 (no UB) */
  }

inline int fixtoi(fixed x) 
  { 
  return (x >> 16) + ((x & 0x8000) >> 15);
  }

inline fixed ftofix(double x) 
  { 
  if (x != x) return INT32_MIN; /* port: NaN (0/0) gives 0x80000000 on x86 like the original, 0 on arm64 - fixed for sync */
  if (x >  32767) return   INT32_MAX; // Error /* port: was (long) 0x7FFFFFFF */
  if (x < -32768) return   INT32_MIN; // Error /* port: was - (long) 0x80000000 */
  
  return (fixed)(x * 65536 + (x < 0 ? -0.5 : 0.5)); /* port: was (long) */
  }

inline double fixtof(fixed x) 
  { 
  return (double)x / 65536; 
  }

inline fixed fmul(fixed x, fixed y) // This is the slow one...
  {
  return ftofix(fixtof(x)*fixtof(y));
  }

inline fixed fdiv(fixed x, fixed y) // This is the slow one...
  { 
  return ftofix(fixtof(x)/fixtof(y));
  }
