/* Copyright (C) 1998-2000  Matthes Bender  RedWolf Design */

/* Some functions to help with saving AVI files using Video for Windows */

#include <Platform.h>
/* #include <MMSystem.h> (port: via Platform.h) */
/* #include <VfW.h> (port: via Platform.h) */

#include <Standard.h>
#include <StdVideo.h>

/* port: Video for Windows (AVIFile) is not available. All functions are
   no-op stubs that report failure, so video recording/playback is disabled. */

BOOL AVIOpenOutput(const char *szFilename,
									 PAVIFILE *ppAviFile,
									 PAVISTREAM *ppAviStream,
									 int iWidth, int iHeight)
	{
	if (ppAviFile) *ppAviFile=NULL;
	if (ppAviStream) *ppAviStream=NULL;
	return FALSE;
	}

BOOL AVICloseOutput(PAVIFILE *ppAviFile,
 									  PAVISTREAM *ppAviStream)
	{
	if (ppAviFile) *ppAviFile=NULL;
	if (ppAviStream) *ppAviStream=NULL;
	return TRUE;
	}

BOOL AVIPutFrame(PAVISTREAM pAviStream,
								 long lFrame,
								 void *lpInfo, long lInfoSize,
								 void *lpData, long lDataSize)
	{
	return FALSE;
	}

BOOL AVIOpenGrab(const char *szFilename,
								 PAVISTREAM *ppAviStream,
								 PGETFRAME *ppGetFrame,
								 int &rAviLength, int &rFrameWdt, int &rFrameHgt,
								 int &rFrameBitsPerPixel, int &rFramePitch)
	{
	if (ppAviStream) *ppAviStream=NULL;
	if (ppGetFrame) *ppGetFrame=NULL;
	rAviLength=rFrameWdt=rFrameHgt=rFrameBitsPerPixel=rFramePitch=0;
	return FALSE;
	}

void AVICloseGrab(PAVISTREAM *ppAviStream,
									PGETFRAME *ppGetFrame)
	{
	if (ppAviStream) *ppAviStream=NULL;
	if (ppGetFrame) *ppGetFrame=NULL;
	}
