/* OpenPlanet Engine - app lifecycle and on-screen keyboard (see AppLifecycle.h)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE. */
#include <C4Include.h>
#include <AppLifecycle.h>
#include <PlatformAudio.h>
#include <PlatformMessages.h>
#include <PlatformWindow.h>
#include <TouchControls.h>
#include <SDL3/SDL.h>

namespace
{
bool Background = false;
bool Initialized = false;

#if defined(SDL_PLATFORM_IOS) || defined(SDL_PLATFORM_ANDROID)
const bool MobileKeyboard = true;
#else
const bool MobileKeyboard = false;
#endif

void SaveConfigSafe()
	{
	/* never overwrite the config with zeros before the engine has read it */
	if (Config.General.Name[0]) Config.Save();
	}

/* Called synchronously from SDL_PushEvent on the thread of the OS callback (the main thread on
   iOS): after WILL_ENTER_BACKGROUND the OS may suspend the process at any moment. */
bool SDLCALL LifecycleWatch(void *, SDL_Event *pEv)
	{
	switch (pEv->type)
		{
		case SDL_EVENT_WILL_ENTER_BACKGROUND:
			Background = true;
			/* halt the round like the pause button (asks "continue?" on return) */
			PortTouchGamePause();
			PlatformAudioPause();
			SaveConfigSafe();
			break;
		case SDL_EVENT_DID_ENTER_BACKGROUND:
			Background = true;
			break;
		case SDL_EVENT_WILL_ENTER_FOREGROUND:
			break;
		case SDL_EVENT_DID_ENTER_FOREGROUND:
			Background = false;
			PlatformAudioResume();
			/* the drawing surface may have been lost: redraw everything */
			if (HWND hWnd = PortTouchGameWindow()) PortRedrawWindow(hWnd);
			break;
		case SDL_EVENT_LOW_MEMORY:
			SaveConfigSafe();
			break;
		case SDL_EVENT_TERMINATING:
			PlatformAudioPause();
			SaveConfigSafe();
			break;
		}
	return true;
	}
}

void PortAppLifecycleInit()
	{
	if (Initialized) return;
	Initialized = true;
	/* iOS audio session: "ambient" mixes with music/podcasts of other apps and follows the
	   silent switch; OPENPLANET_AUDIO_CATEGORY=playback takes over the audio (ignores the switch).
	   Hints of other platforms ignore it. */
	const char *szCat = SDL_getenv("OPENPLANET_AUDIO_CATEGORY");
	SDL_SetHint(SDL_HINT_AUDIO_CATEGORY, szCat && *szCat ? szCat : "ambient");
	SDL_AddEventWatch(LifecycleWatch, nullptr);
	}

bool PortAppInBackground() { return Background; }

bool PortTextInputIsOnScreenKeyboard() { return MobileKeyboard; }

void PortTextInputSet(SDL_Window *pWin, bool fWant, const SDL_Rect *pArea)
	{
	if (!MobileKeyboard || !pWin) return;
	bool fActive = SDL_TextInputActive(pWin);
	if (fWant)
		{
		SDL_Rect r;
		if (pArea) { r = *pArea; SDL_SetTextInputArea(pWin, &r, 0); }
		else if (!fActive)
			{
			int w = 0, h = 0; SDL_GetWindowSize(pWin, &w, &h);
			r = { 0, h - h / 8, w, h / 8 };
			SDL_SetTextInputArea(pWin, &r, 0);
			}
		if (!fActive)
			{
			SDL_PropertiesID props = SDL_CreateProperties();
			SDL_SetNumberProperty(props, SDL_PROP_TEXTINPUT_TYPE_NUMBER, SDL_TEXTINPUT_TYPE_TEXT);
			SDL_SetNumberProperty(props, SDL_PROP_TEXTINPUT_CAPITALIZATION_NUMBER, SDL_CAPITALIZE_NONE);
			SDL_SetBooleanProperty(props, SDL_PROP_TEXTINPUT_AUTOCORRECT_BOOLEAN, false);
			SDL_SetBooleanProperty(props, SDL_PROP_TEXTINPUT_MULTILINE_BOOLEAN, false);
			SDL_StartTextInputWithProperties(pWin, props);
			SDL_DestroyProperties(props);
			}
		}
	else if (fActive)
		SDL_StopTextInput(pWin);
	}
