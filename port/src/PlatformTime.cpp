/* OpenPlanet Engine - timing. ISC License, see LICENSE. */
#include <Platform.h>
#include <SDL3/SDL.h>

DWORD timeGetTime() { return (DWORD)SDL_GetTicks(); }
DWORD GetTickCount() { return (DWORD)SDL_GetTicks(); }
void Sleep(DWORD ms) { SDL_Delay(ms); }
