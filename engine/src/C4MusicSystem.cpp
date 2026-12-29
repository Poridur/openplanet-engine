/* Copyright (C) 1998-2000  Matthes Bender  RedWolf Design */

/* Handles Music.c4g and randomly plays songs */

#include <C4Include.h>
#include <Midi.h>

C4MusicSystem::C4MusicSystem()
	{
	Default();
	}

C4MusicSystem::~C4MusicSystem()
	{

	}

BOOL C4MusicSystem::Init()
	{
	// Local music file
	if (Game.ScenarioFile.FindEntry(C4CFN_Music))
		{
		if (!MusicFile.OpenAsChild(&Game.ScenarioFile,C4CFN_Music)) return FALSE;
		sprintf(OSTR,LoadResStr(IDS_PRC_LOCALMUSIC),GetFilename(Game.ScenarioFile.GetName()),GetFilename(MusicFile.GetName()));
		Log(OSTR);
		pMusicFile = &MusicFile;
		return TRUE;
		}
	// Local midi files 
	if (Game.ScenarioFile.FindEntry(C4CFN_MusicFiles))
		{
		pMusicFile = &Game.ScenarioFile;
		return TRUE;
		}
	// Global music file
	if (MusicFile.Open(Config.AtExePath(C4CFN_Music))) 
		{
		pMusicFile = &MusicFile;
		return TRUE;
		}
	// No music
	return FALSE;
	}

void C4MusicSystem::Default()
	{
	pMusicFile = NULL;
	fPlaying = FALSE;
	}

void C4MusicSystem::Clear()
	{
	StopMidi();
	MusicFile.Close();
	pMusicFile=NULL;
	/* port: no temp file any more, songs are played from memory */
	}

void C4MusicSystem::Execute()
	{
	/* port: song end normally arrives as MM_MCINOTIFY (PostMessage); polling is the fallback */
	if (fPlaying && MidiEnded()) NotifySuccess();
	if (!Tick35)
		if (Config.Sound.RXMusic)
			if (!fPlaying)
				if (MidiAvailable()) /* port: no SoundFont, no music */
					Play();
	}

BOOL C4MusicSystem::Play(const char *szSongname)
	{
	char songname[_MAX_FNAME+1];

	// No music file: init
	if (!pMusicFile) 
		if (!Init())
			return FALSE;

	// Specific song
	if (szSongname && szSongname[0])
		{
		SCopy(szSongname,songname);
		DefaultExtension(songname,"mid");
		}

	// Random song
	else 
		{
		int song_num = pMusicFile->EntryCount(C4CFN_MusicFiles);
		if (!song_num) return FALSE;
		pMusicFile->ResetSearch();
		for (int cnt=SafeRandom(song_num); cnt>=0; cnt--)
			if (!pMusicFile->FindNextEntry(C4CFN_MusicFiles,songname)) 
				return FALSE;
		}

	// Load song into memory (port: instead of extracting to a temp file for MCI)
	int iSongSize;
	if (!pMusicFile->AccessEntry(songname,&iSongSize)) return FALSE;
	BYTE *pSong = new BYTE [iSongSize];
	BOOL fRead = pMusicFile->Read(pSong,iSongSize);

	// Play song
	BOOL fPlay = fRead && PlayMidiMemory(pSong,iSongSize,Application.hWindow);
	delete [] pSong;
	if (fPlay)
		{
		fPlaying = TRUE;
		return TRUE;
		}

  return FALSE;
	}

void C4MusicSystem::NotifySuccess()
	{
	fPlaying = FALSE;
	}

BOOL C4MusicSystem::Stop()
	{
	StopMidi();
	return TRUE;
	}
