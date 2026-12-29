/* OpenPlanet Engine - threads. Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE. */
#include <Platform.h>
#include <PlatformThread.h>
#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <thread>

namespace
	{
	struct ThreadObj
		{
		std::thread Thread;
		std::atomic<bool> Stop{false};
		std::atomic<bool> Done{false};
		std::atomic<DWORD> ExitCode{STILL_ACTIVE};
		DWORD Id = 0;
		bool Joined = false;
		std::mutex JoinLock;
		};
	typedef std::shared_ptr<ThreadObj> ThreadRef;

	thread_local ThreadObj *g_pCurrent = NULL;
	std::atomic<DWORD> g_iNextId{1};

	// Join a finished thread, or detach one that does not finish.
	void Reap(ThreadObj *p, bool fFinished)
		{
		std::lock_guard<std::mutex> lock(p->JoinLock);
		if (p->Joined || !p->Thread.joinable()) return;
		if (fFinished) p->Thread.join(); else p->Thread.detach();
		p->Joined = true;
		}

	bool WaitDone(ThreadObj *p, DWORD dwMs)
		{
		auto tEnd = std::chrono::steady_clock::now() + std::chrono::milliseconds(dwMs);
		while (!p->Done)
			{
			if (dwMs != INFINITE && std::chrono::steady_clock::now() >= tEnd) return false;
			std::this_thread::sleep_for(std::chrono::milliseconds(2));
			}
		return true;
		}
	}

bool PlatformThreadStopRequested()
	{
	return g_pCurrent && g_pCurrent->Stop.load();
	}

HANDLE CreateThread(void *, size_t, LPTHREAD_START_ROUTINE pFn, LPVOID pPar, DWORD dwFlags, DWORD *pThreadId)
	{
	if (!pFn || dwFlags) return NULL; /* CREATE_SUSPENDED etc. not supported */
	ThreadRef *pRef = new ThreadRef(std::make_shared<ThreadObj>());
	ThreadRef ref = *pRef; // copy for the thread: object outlives CloseHandle
	ref->Id = g_iNextId++;
	if (pThreadId) *pThreadId = ref->Id;
	try
		{
		ref->Thread = std::thread([ref, pFn, pPar]()
			{
			g_pCurrent = ref.get();
			DWORD dwExit = pFn(pPar);
			ref->ExitCode = dwExit;
			g_pCurrent = NULL;
			ref->Done = true;
			});
		}
	catch (...) { delete pRef; return NULL; }
	return (HANDLE) pRef;
	}

BOOL CloseHandle(HANDLE h)
	{
	if (!h) return FALSE;
	ThreadRef *pRef = (ThreadRef*) h;
	ThreadObj *p = pRef->get();
	// Thread still running: let it finish on its own (detached)
	Reap(p, p->Done.load());
	delete pRef;
	return TRUE;
	}

/* port: cooperative. Raises the stop flag and waits up to 3 s. A thread that
 * ignores the flag is detached (it keeps running) and FALSE is returned. */
BOOL TerminateThread(HANDLE h, DWORD dwCode)
	{
	if (!h) return FALSE;
	ThreadObj *p = ((ThreadRef*) h)->get();
	p->Stop = true;
	bool fDone = WaitDone(p, 3000);
	if (fDone) { Reap(p, true); p->ExitCode = dwCode; }
	else Reap(p, false);
	return fDone ? TRUE : FALSE;
	}

DWORD WaitForSingleObject(HANDLE h, DWORD dwMs)
	{
	if (!h) return 0xFFFFFFFF;
	ThreadObj *p = ((ThreadRef*) h)->get();
	if (!WaitDone(p, dwMs)) return WAIT_TIMEOUT;
	Reap(p, true);
	return WAIT_OBJECT_0;
	}

BOOL GetExitCodeThread(HANDLE h, DWORD *pdwExit)
	{
	if (!h || !pdwExit) return FALSE;
	ThreadObj *p = ((ThreadRef*) h)->get();
	*pdwExit = p->Done ? p->ExitCode.load() : STILL_ACTIVE;
	return TRUE;
	}
