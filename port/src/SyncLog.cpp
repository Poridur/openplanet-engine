/* OpenPlanet Engine - per-frame checksums of the synchronized game state.
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Debug aid for lockstep network games and cross-platform determinism.
 * OPENPLANET_SYNC_LOG=<file> appends one line per simulated frame (every
 * OPENPLANET_SYNC_INTERVAL frames, default 1):
 *
 *   F <frame> R <hold> <count> <rnd3ptr> O <count> <hash> L <hash> X <hash> W <hash>
 *
 * R: random generator state (StdRandom.h, C4Random.cpp), O: all objects
 * (number, id, position, speed, rotation, action, energy, contents), L: the
 * landscape (every pixel, every OPENPLANET_SYNC_LAND frames, default 1,
 * otherwise "-"), X: PXS count and mass mover index, W: weather and players.
 * Two instances of the same game (network host/client or two platforms with
 * the same seed and input) must write identical lines for the same frame;
 * tools/tests/net_play.py compares them.
 *
 * OPENPLANET_SYNC_DUMP=<frame> additionally writes all hashed object fields
 * of that frame (one "o ..." line per object) to find the differing value;
 * OPENPLANET_SYNC_DUMP=all does so for every logged frame.
 *
 * OPENPLANET_RANDOM_SEED=<n> fixes the random seed of a new game (host),
 * so that single player runs can be compared across platforms. */
#include <string>
#include <C4Include.h>
#include <PortSync.h>

extern int FRndPtr3;

namespace {

struct Hash
	{
	uint64_t h = 1469598103934665603ull; // FNV-1a 64
	void Byte(uint8_t b) { h ^= b; h *= 1099511628211ull; }
	void Int(int32_t v) { uint32_t u = (uint32_t) v; for (int i=0; i<4; i++) Byte((uint8_t) (u >> (8*i))); }
	void Bytes(const uint8_t *p, size_t n) { for (size_t i=0; i<n; i++) Byte(p[i]); }
	void Dbl(double d) { uint64_t u; memcpy(&u, &d, 8); Int((int32_t) u); Int((int32_t) (u >> 32)); }
	};

FILE *File = nullptr;
bool Checked = false;
int Interval = 1, LandInterval = 1;
int LastFrame = -1;
int DumpFrame = -1;

std::string HexRow(const unsigned char *p, int n)
	{
	std::string r; char b[3];
	for (int i=0; i<n; i++) { sprintf(b, "%02x", p[i]); r += b; }
	return r;
	}

bool Open()
	{
	if (Checked) return File != nullptr;
	Checked = true;
	const char *szFile = getenv("OPENPLANET_SYNC_LOG");
	if (!szFile || !*szFile) return false;
	File = fopen(szFile, "a");
	if (!File) return false;
	if (const char *sz = getenv("OPENPLANET_SYNC_INTERVAL")) Interval = Max(1, atoi(sz));
	if (const char *sz = getenv("OPENPLANET_SYNC_LAND")) LandInterval = Max(0, atoi(sz));
	if (const char *sz = getenv("OPENPLANET_SYNC_DUMP")) DumpFrame = SEqualNoCase(sz, "all") ? -2 : atoi(sz);
	return true;
	}

struct Dump: Hash
	{
	FILE *f = nullptr;
	void Int(int32_t v) { Hash::Int(v); if (f) fprintf(f, " %d", v); }
	};

template<class T> void HashObject(T &H, C4Object *pObj)
	{
	H.Int(pObj->Number); H.Int((int32_t) pObj->id); H.Int(pObj->Status);
	H.Int(pObj->Owner); H.Int(pObj->Controller); H.Int(pObj->Category);
	H.Int(pObj->x); H.Int(pObj->y); H.Int(pObj->r);
	H.Int(pObj->fix_x); H.Int(pObj->fix_y); H.Int(pObj->fix_r);
	H.Int(pObj->xdir); H.Int(pObj->ydir); H.Int(pObj->rdir);
	H.Int(pObj->Con); H.Int(pObj->Mass); H.Int(pObj->Damage); H.Int(pObj->Energy);
	H.Int(pObj->Alive); H.Int(pObj->Breath); H.Int(pObj->OnFire); H.Int(pObj->Timer);
	H.Int(pObj->Action.Act); H.Int(pObj->Action.Dir); H.Int(pObj->Action.ComDir);
	H.Int(pObj->Action.Phase); H.Int(pObj->Action.PhaseDelay); H.Int(pObj->Action.Time);
	H.Int(pObj->Contained ? pObj->Contained->Number : 0);
	H.Int(pObj->Action.Target ? pObj->Action.Target->Number : 0);
	H.Int((int32_t) pObj->OCF);
	for (int i=0; i<C4MaxVariable; i++) H.Int(pObj->Local[i]);
	}

}

void PortSyncLogFrame()
	{
	if (!Open()) return;
	int iFrame = Game.FrameCounter;
	if (iFrame == LastFrame) return; // no simulation step this call
	LastFrame = iFrame;
	if (iFrame % Interval) return;

	Hash O; int iObjects = 0;
	for (C4ObjectLink *pLnk=Game.Objects.First; pLnk; pLnk=pLnk->Next)
		if (pLnk->Obj) { HashObject(O, pLnk->Obj); iObjects++; }
	if (iFrame == DumpFrame || DumpFrame == -2)
		for (C4ObjectLink *pLnk=Game.Objects.First; pLnk; pLnk=pLnk->Next)
			if (pLnk->Obj)
				{
				Dump D; D.f = File;
				fprintf(File, "o %d %s", iFrame, C4IdText(pLnk->Obj->id));
				HashObject(D, pLnk->Obj);
				fprintf(File, "\n");
				}

	char szLand[24] = "-";
	if (LandInterval && !(iFrame % LandInterval) && Game.Landscape.Surface && Game.Landscape.Surface->Bits)
		{
		Hash L;
		CPortSurface *pSfc = Game.Landscape.Surface;
		/* sky pixels (< GBM) are all MNone; their shade comes from the sky graphics and is not synchronized */
		for (int y=0; y<pSfc->Hgt; y++)
			{
			const BYTE *p = pSfc->Bits + (size_t) y * pSfc->Pitch;
			for (int x=0; x<pSfc->Wdt; x++) L.Byte(p[x] < GBM ? 0 : p[x]);
			}
		sprintf(szLand, "%016llx", (unsigned long long) L.h);
		if (iFrame == DumpFrame)
			for (int y=0; y<pSfc->Hgt; y++) fprintf(File, "l %d %d %s\n", iFrame, y, HexRow(pSfc->Bits + (size_t) y * pSfc->Pitch, pSfc->Wdt).c_str());
		}

	Hash X;
	X.Int(Game.PXS.Count); X.Int(Game.MassMover.CreatePtr); X.Int(Game.MassMover.Count);
	X.Int(Game.ObjectEnumerationIndex);

	Hash W;
	W.Int(Game.Weather.Season); W.Int(Game.Weather.Wind); W.Int(Game.Weather.TargetWind);
	W.Int(Game.Weather.Temperature);
	for (C4Player *pPlr=Game.Players.First; pPlr; pPlr=pPlr->Next)
		{ W.Int(pPlr->Number); W.Int(pPlr->Wealth); W.Int(pPlr->Points); W.Int(pPlr->Value); W.Int(pPlr->Eliminated); }
	if (iFrame == DumpFrame || DumpFrame == -2)
		{
		fprintf(File, "w %d %d %d %d %d %d %d %d %d\n", iFrame, Game.Weather.Season, Game.Weather.Wind, Game.Weather.TargetWind, Game.Weather.Temperature, Game.Weather.Climate, Game.Weather.TemperatureRange, Game.Weather.YearSpeed, Game.Weather.SeasonDelay);
		for (C4Player *pPlr=Game.Players.First; pPlr; pPlr=pPlr->Next)
			fprintf(File, "p %d %d %d %d %d %d\n", iFrame, pPlr->Number, pPlr->Wealth, pPlr->Points, pPlr->Value, pPlr->Eliminated);
		}

	fprintf(File, "F %d R %08x %d %d O %d %016llx L %s X %016llx W %016llx\n",
		iFrame, (unsigned) RandomHold, RandomCount, FRndPtr3,
		iObjects, (unsigned long long) O.h, szLand, (unsigned long long) X.h, (unsigned long long) W.h);
	fflush(File);
	}

bool PortSyncFixedSeed(int &riSeed)
	{
	const char *sz = getenv("OPENPLANET_RANDOM_SEED");
	if (!sz || !*sz) return false;
	riSeed = atoi(sz);
	return true;
	}
