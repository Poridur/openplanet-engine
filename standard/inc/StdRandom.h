/* Copyright (C) 1998-2000  Matthes Bender  RedWolf Design */

/* Some wrappers to runtime-library random */

extern int RandomCount;

/* port: the engine relies on rand() being identical on all network clients
   (lockstep) and FixedRandom(seed) reproducing the original maps. The CRT
   rand() differs between platforms, so this is the MSVC CRT generator
   (holdrand * 214013 + 2531011, bits 16..30) the original was built with. */
inline uint32_t RandomHold = 1;

inline int RandomRaw()
  {
  RandomHold = RandomHold * 214013u + 2531011u;
  return (int) ((RandomHold >> 16) & 0x7fff);
  }

inline void Randomize()
  {
  RandomHold = (uint32_t) time(NULL); /* port: was srand */
	RandomCount=0;
  }

inline void FixedRandom(DWORD dwSeed)
	{
	RandomHold = dwSeed; /* port: was srand */
	RandomCount=0;
	}

inline int Random(int iRange)
  {
	RandomCount++;
  if (iRange==0) return 0;
  return (RandomRaw()%iRange); /* port: was rand() */
  }
