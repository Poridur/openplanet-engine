/* OpenPlanet Engine - cooperative thread cancellation.
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Win32 TerminateThread kills a thread at an arbitrary point. That is unsafe
 * and not portable, so the port makes termination cooperative:
 * TerminateThread() raises a stop flag for the target thread and waits for it
 * to leave its function. Thread functions and every blocking port call
 * (PortSocket, see PlatformSocket.h) poll this flag. Pure C++ header: no
 * Platform.h / windows.h, so it can be used from any layer. */
#pragma once

/* true if the calling thread was asked to terminate (always false for threads
 * not created via CreateThread, e.g. the main thread). */
bool PlatformThreadStopRequested();
