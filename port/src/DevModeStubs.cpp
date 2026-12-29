/* OpenPlanet Engine - AVI recording placeholder.
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * The original AVI recording (C4Video) is built on Video for Windows. This
 * class behaves like the original does while no video is recorded. (The
 * developer mode itself is in port/src/console.) */
#include <C4Include.h>

/* --- C4Video (AVI recording) -------------------------------------------- */
C4Video::C4Video() { Default(); }
C4Video::~C4Video() { Clear(); }
void C4Video::Default()
	{
	Active = false; pAviFile = NULL; pAviStream = NULL; AviFrame = 0; AspectRatio = 1.333;
	X = 0; Y = 0; Height = 100; Width = (int)(Height * AspectRatio);
	Buffer = NULL; BufferSize = 0; InfoSize = 0; Recording = false; Surface = NULL; ShowFlash = 0;
	}
void C4Video::Init(SURFACE sfcSource, int iWidth, int iHeight) { Surface = sfcSource; Width = iWidth; Height = iHeight; }
void C4Video::Clear() { delete [] Buffer; Buffer = NULL; Active = false; Recording = false; }
void C4Video::Draw() {}
void C4Video::Draw(C4FacetEx &) {}
void C4Video::Resize(int) {}
bool C4Video::Start(const char *) { return false; }
bool C4Video::Start() { return false; }
bool C4Video::Stop() { return false; }
bool C4Video::Toggle() { return false; }
void C4Video::Execute() {}
void C4Video::Reduce() {}
void C4Video::Enlarge() {}
bool C4Video::RecordFrame() { return false; }
bool C4Video::AdjustPosition() { return false; }
