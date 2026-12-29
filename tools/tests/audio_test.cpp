/* OpenPlanet Engine - offline audio test
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Usage: audio_test <effect.wav> <song.mid> <soundfont.sf2|-> <out.wav>
 * Renders without an audio device through PlatformAudioMix(), checks DSoundX
 * semantics (play/loop/stop/volume/concurrency) and the MIDI synth, and writes
 * a 16 bit WAV of the result. Exit code 0 = all checks passed. */
#include <Platform.h>
#include <PlatformAudio.h>
#include <DSoundX.h>
#include <Midi.h>
#include <vector>
#include <cmath>
#include <chrono>

static int g_iFail = 0;
static int g_iNotify = 0;
/* dummy for the application layer's thread-safe PostMessage */
BOOL PostMessage(HWND, UINT uMsg, WPARAM wParam, LPARAM) { if (uMsg == 0x03B9 && wParam == 1) g_iNotify++; return TRUE; }
#define CHECK(c, ...) do { if (c) printf("  ok    "); else { printf("  FAIL  "); g_iFail++; } printf(__VA_ARGS__); printf("\n"); } while (0)

static std::vector<unsigned char> ReadAll(const char *p)
	{
	std::vector<unsigned char> v; FILE *f = fopen(p, "rb"); if (!f) return v;
	unsigned char b[65536]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) v.insert(v.end(), b, b + n);
	fclose(f); return v;
	}

/* Mixes until `pred` is false or iMax frames; returns frames mixed, appends to out. */
static float g_fPeak;
static long Render(std::vector<float> &out, long iFrames)
	{
	std::vector<float> b(2 * 1024);
	g_fPeak = 0; long done = 0;
	while (done < iFrames)
		{
		int n = (int)std::min<long>(1024, iFrames - done);
		PlatformAudioMix(b.data(), n);
		for (int i = 0; i < n * 2; i++) g_fPeak = std::max(g_fPeak, fabsf(b[i]));
		out.insert(out.end(), b.begin(), b.begin() + n * 2);
		done += n;
		}
	return done;
	}

static void WriteWav(const char *p, const std::vector<float> &s)
	{
	FILE *f = fopen(p, "wb"); if (!f) return;
	uint32_t n = (uint32_t)s.size() * 2, h[11] = { 0x46464952, 36 + n, 0x45564157, 0x20746d66, 16, 0x00020001, PAUDIO_RATE, PAUDIO_RATE * 4, 0x00100004, 0x61746164, n };
	fwrite(h, 4, 11, f);
	for (float v : s) { int16_t i = (int16_t)lrintf(v * 32767.0f); fwrite(&i, 2, 1, f); }
	fclose(f);
	}

int main(int argc, char **argv)
	{
	if (argc < 5) { fprintf(stderr, "usage: %s effect.wav song.mid soundfont.sf2|- out.wav\n", argv[0]); return 2; }
	std::vector<unsigned char> wav = ReadAll(argv[1]), mid = ReadAll(argv[2]);
	if (wav.empty() || mid.empty()) { fprintf(stderr, "cannot read inputs\n"); return 2; }
	std::vector<float> all; setvbuf(stdout, NULL, _IONBF, 0);

	printf("[mixer]\n");
	CHECK(PlatformAudioInit(false), "init without device");

	printf("[sound effect]\n");
	// Expected length from the RIFF header (fmt at 20, data size at 40 for plain PCM files)
	uint32_t rate = *(uint32_t *)&wav[24]; uint16_t ch = *(uint16_t *)&wav[22], bits = *(uint16_t *)&wav[34];
	size_t iD = 12; while (iD + 8 < wav.size() && memcmp(&wav[iD], "data", 4)) iD += 8 + *(uint32_t *)&wav[iD + 4] + (*(uint32_t *)&wav[iD + 4] & 1);
	uint32_t dsz = std::min<size_t>(*(uint32_t *)&wav[iD + 4], wav.size() - iD - 8);
	long expect = (long)((double)(dsz / (ch * bits / 8)) * PAUDIO_RATE / rate);
	printf("  wav: %u Hz, %u ch, %u bit, %u bytes -> expect ~%ld frames at %d Hz\n", rate, ch, bits, dsz, expect, PAUDIO_RATE);
	CSoundObject *pS = DSndObjCreateEx(&wav[0], wav.size(), 1);
	CHECK(pS != NULL, "DSndObjCreate");
	CHECK(!DSndObjPlaying(pS), "not playing before Play");
	CHECK(DSndObjPlay(pS, 0), "Play");
	CHECK(!DSndObjPlay(pS, 0), "second Play on single buffer refused (original behaviour)");
	long n = Render(all, expect / 2);
	CHECK(DSndObjPlaying(pS) && g_fPeak > 0.01f, "playing at half length, peak %.3f", g_fPeak);
	float fPeakFull = g_fPeak;
	n += Render(all, expect / 2 + 2048);
	CHECK(!DSndObjPlaying(pS), "finished after %ld frames (expected %ld)", n, expect);
	// volume: -600 = -6 dB -> ~0.5
	DSndObjSetVolume(pS, -600); DSndObjPlay(pS, 0);
	std::vector<float> tmp; Render(tmp, expect);
	float fRatio = g_fPeak / std::max(fPeakFull, 1e-6f);
	DSndObjStop(pS);
	CHECK(fabsf(fRatio - 0.5f) < 0.08f, "volume -600 -> peak ratio %.3f (expect ~0.5)", fRatio);
	DSndObjSetVolume(pS, -10000); DSndObjPlay(pS, 0); tmp.clear(); Render(tmp, 4096);
	CHECK(g_fPeak == 0.0f, "volume -10000 is silent");
	DSndObjStop(pS);
	// loop
	DSndObjSetVolume(pS, 0); DSndObjPlay(pS, DSBPLAY_LOOPING); tmp.clear(); Render(tmp, expect * 3);
	CHECK(DSndObjPlaying(pS), "loop still playing after 3x length");
	DSndObjStop(pS);
	CHECK(!DSndObjPlaying(pS), "Stop");
	DSndObjDestroy(pS);
	// concurrency
	pS = DSndObjCreateEx(&wav[0], wav.size(), 3);
	CHECK(DSndObjPlay(pS, 0) && DSndObjPlay(pS, 0) && DSndObjPlay(pS, 0), "3 concurrent plays accepted");
	tmp.clear(); Render(tmp, 2048);
	CHECK(g_fPeak > fPeakFull * 1.3f, "concurrent voices sum up (peak %.3f vs %.3f)", g_fPeak, fPeakFull);
	CHECK(!DSndObjPlay(pS, DSBPLAY_LOOPING), "loop refused with several buffers (original behaviour)");
	DSndObjDestroy(pS);
	// robustness
	std::vector<unsigned char> bad(wav.begin(), wav.begin() + 30);
	CHECK(DSndObjCreateEx(&bad[0], bad.size(), 1) == NULL, "truncated header rejected");
	std::vector<unsigned char> trunc(wav.begin(), wav.begin() + wav.size() / 2);
	CSoundObject *pT = DSndObjCreateEx(&trunc[0], trunc.size(), 1);
	CHECK(pT != NULL, "truncated data chunk accepted (plays what exists)"); DSndObjDestroy(pT);
	// keep the effect in the output
	pS = DSndObjCreateEx(&wav[0], wav.size(), 1); DSndObjPlay(pS, 0); Render(all, expect + 4410); DSndObjDestroy(pS);

	printf("[midi]\n");
	bool fSF = strcmp(argv[3], "-") != 0;
	if (fSF) PlatformMidiSetSoundFont(argv[3]);
	else PlatformMidiSetSoundFont("/nonexistent.sf2");
	if (!fSF)
		{
		CHECK(!MidiAvailable() && !PlayMidiMemory(&mid[0], mid.size()), "no SoundFont: PlayMidi fails cleanly (music off)");
		}
	else
		{
		CHECK(MidiAvailable(), "SoundFont found: %s", PlatformMidiSoundFontPath());
		auto t0 = std::chrono::steady_clock::now();
		CHECK(PlayMidiMemory(&mid[0], mid.size()), "PlayMidiMemory (incl. SoundFont load)");
		double dLoad = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
		printf("        load time %.2f s\n", dLoad);
		CHECK(MidiPlaying() && !MidiEnded(), "playing");
		auto t1 = std::chrono::steady_clock::now();
		long iMidi = Render(tmp = {}, PAUDIO_RATE * 10);
		CHECK(g_fPeak > 0.05f && g_fPeak <= 1.0f, "10 s rendered, peak %.3f", g_fPeak);
		all.insert(all.end(), tmp.begin(), tmp.end());
		PauseMidi(); tmp.clear(); Render(tmp, 8192);
		CHECK(!MidiPlaying() && g_fPeak == 0.0f, "pause is silent");
		ResumeMidi((HWND)1); CHECK(MidiPlaying(), "resume");
		long iTotal = iMidi;
		while (!MidiEnded() && iTotal < PAUDIO_RATE * 600L) iTotal += Render(tmp = {}, PAUDIO_RATE);
		double dRender = std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count();
		CHECK(MidiEnded() && !MidiPlaying(), "song ended by itself after %.1f s of audio (rendered in %.2f s = %.0fx realtime)", iTotal / (double)PAUDIO_RATE, dRender, iTotal / (double)PAUDIO_RATE / dRender);
		CHECK(g_iNotify == 1, "MM_MCINOTIFY/MCI_NOTIFY_SUCCESSFUL posted exactly once (%d)", g_iNotify);
		CHECK(ReplayMidi() && MidiPlaying(), "replay from start");
		Render(all, PAUDIO_RATE * 5);
		StopMidi(); tmp.clear(); Render(tmp, 8192);
		CHECK(!MidiPlaying() && !MidiEnded(), "stop");
		}
	WriteWav(argv[4], all);
	printf("wrote %s (%.1f s)\n", argv[4], all.size() / 2 / (double)PAUDIO_RATE);
	PlatformAudioShutdown();
	printf(g_iFail ? "RESULT: %d check(s) FAILED\n" : "RESULT: all checks passed\n", g_iFail);
	return g_iFail ? 1 : 0;
	}
