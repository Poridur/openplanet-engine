/* OpenPlanet Engine - file system layer
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Implements the MS CRT directory/file functions declared in Platform.h on
 * top of std::filesystem / POSIX. Path convention: see Platform.h. */
#define PORT_NO_FOPEN_MACRO
#include <Platform.h>
#include <filesystem>
#include <string>
#include <vector>
#include <algorithm>
#include <mutex>
#include <ctype.h>
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif
#include <sys/stat.h>
#include <sys/types.h>
#include <fcntl.h>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif
#ifdef PORT_HAVE_SDL
#include <SDL3/SDL.h>
#endif

namespace fs = std::filesystem;

static bool IsSep(char c) { return c=='\\' || c=='/'; }

/* ---- path conversion ---- */

void PortInternalPath(char *szPath)
	{
#ifndef _WIN32
	for (; szPath && *szPath; szPath++) if (*szPath=='/') *szPath='\\';
#else
	(void)szPath;
#endif
	}

static std::string ToNativeSeparators(const char *s)
	{
	std::string r(s ? s : "");
#ifndef _WIN32
	for (auto &c : r) if (c=='\\') c='/';
#endif
	return r;
	}

static bool PathExists(const std::string &s)
	{
	struct stat st;
	return stat(s.c_str(),&st)==0;
	}

/* Case-insensitive lookup of one name inside a directory. */
static bool FindCaseInsensitive(const std::string &dir, const std::string &name, std::string &found)
	{
	std::error_code ec;
	fs::directory_iterator it(dir.empty() ? std::string(".") : dir, ec), end;
	if (ec) return false;
	for (; it!=end; it.increment(ec))
		{
		if (ec) break;
		std::string n = it->path().filename().string();
		if (strcasecmp(n.c_str(),name.c_str())==0) { found=n; return true; }
		}
	return false;
	}

static std::string ResolveNative(const std::string &s)
	{
#ifdef _WIN32
	return s; /* file system is case-insensitive */
#else
	if (s.empty() || PathExists(s)) return s;
	/* Walk components; fix the case of those that do not exist as spelled. */
	std::string cur;
	size_t i=0;
	if (s[0]=='/') { cur="/"; i=1; }
	bool fixing=true;
	while (i<=s.size())
		{
		size_t j=s.find('/',i);
		if (j==std::string::npos) j=s.size();
		std::string comp=s.substr(i,j-i);
		if (!comp.empty())
			{
			std::string cand = (cur.empty() || cur=="/") ? cur+comp : cur+"/"+comp;
			if (fixing && comp!="." && comp!=".." && !PathExists(cand))
				{
				std::string real;
				if (FindCaseInsensitive(cur,comp,real))
					cand = (cur.empty() || cur=="/") ? cur+real : cur+"/"+real;
				else fixing=false; /* rest is new: keep as spelled */
				}
			cur=cand;
			}
		else if (j<s.size() && !cur.empty() && cur!="/") { /* "//": skip */ }
		if (j>=s.size()) break;
		i=j+1;
		}
	if (!s.empty() && s.back()=='/' && (cur.empty() || cur.back()!='/')) cur+="/";
	return cur;
#endif
	}

char *PortPath(const char *szInternal, char *szNative)
	{
	std::string r = ResolveNative(ToNativeSeparators(szInternal));
	size_t n = std::min(r.size(),(size_t)_MAX_PATH);
	memcpy(szNative,r.data(),n); szNative[n]=0;
	return szNative;
	}

FILE *PortFOpen(const char *szPath, const char *szMode)
	{
	if (!szPath) return NULL;
	char native[_MAX_PATH+1];
	return fopen(PortPath(szPath,native),szMode);
	}

#ifndef _WIN32 /* Windows: the real CRT provides _findfirst, _mkdir, _chdir, _getcwd, _fullpath, _chmod, filelength */
/* ---- directory search (_findfirst family) ---- */

namespace {
struct FindState { std::vector<_finddata_t> list; size_t next; bool used; };
/* port: never destroyed - used from static destructors and threads during exit */
std::vector<FindState*> &g_finds_() { static std::vector<FindState*> *p = new std::vector<FindState*>; return *p; }
/* port: never destroyed - used from static destructors and threads during exit */
std::mutex &g_findMutex_() { static std::mutex *p = new std::mutex; return *p; }

bool WildMatch(const char *p, const char *s)
	{
	while (*p)
		{
		if (*p=='*')
			{
			while (*p=='*') p++;
			if (!*p) return true;
			for (; *s; s++) if (WildMatch(p,s)) return true;
			return WildMatch(p,s);
			}
		if (!*s) return false;
		if (*p!='?' && tolower((unsigned char)*p)!=tolower((unsigned char)*s)) return false;
		p++; s++;
		}
	return *s==0;
	}

bool FillFindData(const std::string &native, const std::string &name, _finddata_t &d)
	{
	struct stat st;
	if (stat(native.c_str(),&st)!=0) return false;
	memset(&d,0,sizeof d);
	d.attrib = S_ISDIR(st.st_mode) ? _A_SUBDIR : _A_ARCH;
	if (!(st.st_mode & S_IWUSR)) d.attrib |= _A_RDONLY;
	d.time_write = st.st_mtime; d.time_access = st.st_atime; d.time_create = st.st_mtime;
	d.size = (uint32_t) (st.st_size>0xFFFFFFFFLL ? 0xFFFFFFFFu : st.st_size);
	size_t n = std::min(name.size(),sizeof(d.name)-1);
	memcpy(d.name,name.data(),n); d.name[n]=0;
	return true;
	}
}

intptr_t _findfirst(const char *szFileSpec, struct _finddata_t *pData)
	{
	if (!szFileSpec || !szFileSpec[0] || !pData) return -1;
	std::string spec(szFileSpec);
	size_t sep = spec.find_last_of("\\/");
	std::string dir, pat;
	if (sep==std::string::npos) { dir=""; pat=spec; }
	else { dir=spec.substr(0,sep); pat=spec.substr(sep+1); if (dir.empty()) dir="\\"; }
	char native[_MAX_PATH+1];
	std::string ndir = dir.empty() ? std::string(".") : std::string(PortPath(dir.c_str(),native));
	std::vector<_finddata_t> list;

	if (pat.empty())
		{
		/* "dir\" : the directory itself */
		_finddata_t d;
		if (!FillFindData(ndir,dir.substr(dir.find_last_of("\\/")+1),d)) return -1;
		list.push_back(d);
		}
	else if (pat.find_first_of("*?")==std::string::npos)
		{
		/* plain name: existence check; report the real spelling */
		std::string full = (dir.empty() ? pat : dir+"\\"+pat);
		std::string nfull = PortPath(full.c_str(),native);
		_finddata_t d;
		std::string real = nfull.substr(nfull.find_last_of('/')==std::string::npos ? 0 : nfull.find_last_of('/')+1);
		if (!FillFindData(nfull,real,d)) return -1;
		list.push_back(d);
		}
	else
		{
		if (pat=="*.*") pat="*";
		std::error_code ec;
		/* "." and ".." like the Win32 runtime */
		for (const char *dn : { ".", ".." })
			if (WildMatch(pat.c_str(),dn))
				{ _finddata_t d; if (FillFindData(ndir+"/"+dn,dn,d)) list.push_back(d); }
		fs::directory_iterator it(ndir,ec), end;
		if (ec) return -1;
		std::vector<_finddata_t> ents;
		for (; it!=end; it.increment(ec))
			{
			if (ec) break;
			std::string n = it->path().filename().string();
			if (n[0]=='.') continue; /* hidden: .DS_Store etc. */
			if (!WildMatch(pat.c_str(),n.c_str())) continue;
			_finddata_t d;
			if (FillFindData(it->path().string(),n,d)) ents.push_back(d);
			}
		std::sort(ents.begin(),ents.end(),[](const _finddata_t &a,const _finddata_t &b){ return strcasecmp(a.name,b.name)<0; });
		list.insert(list.end(),ents.begin(),ents.end());
		if (list.empty()) return -1;
		}

	FindState *st = new FindState{ std::move(list), 1, true };
	*pData = st->list[0];
	std::lock_guard<std::mutex> lock(g_findMutex_());
	for (size_t i=0; i<g_finds_().size(); i++)
		if (!g_finds_()[i]) { g_finds_()[i]=st; return (intptr_t)i; }
	g_finds_().push_back(st);
	return (intptr_t)(g_finds_().size()-1);
	}

int _findnext(intptr_t hFind, struct _finddata_t *pData)
	{
	std::lock_guard<std::mutex> lock(g_findMutex_());
	if (hFind<0 || (size_t)hFind>=g_finds_().size() || !g_finds_()[hFind]) return -1;
	FindState *st = g_finds_()[hFind];
	if (st->next>=st->list.size()) return -1;
	*pData = st->list[st->next++];
	return 0;
	}

int _findclose(intptr_t hFind)
	{
	std::lock_guard<std::mutex> lock(g_findMutex_());
	if (hFind<0 || (size_t)hFind>=g_finds_().size() || !g_finds_()[hFind]) return -1;
	delete g_finds_()[hFind]; g_finds_()[hFind]=NULL;
	return 0;
	}

/* ---- directories ---- */

int _mkdir(const char *szPath)
	{
	if (!szPath) return -1;
	char native[_MAX_PATH+1];
	std::error_code ec;
	return fs::create_directory(PortPath(szPath,native),ec) ? 0 : -1;
	}

int _rmdir(const char *szPath)
	{
	if (!szPath) return -1;
	char native[_MAX_PATH+1];
	PortPath(szPath,native);
	std::error_code ec;
	if (!fs::is_directory(native,ec)) return -1;
	return fs::remove(native,ec) ? 0 : -1;
	}

int _chdir(const char *szPath)
	{
	if (!szPath) return -1;
	char native[_MAX_PATH+1];
	std::error_code ec;
	fs::current_path(PortPath(szPath,native),ec);
	return ec ? -1 : 0;
	}

char *_getcwd(char *szBuf, int iSize)
	{
	std::error_code ec;
	std::string cwd = fs::current_path(ec).string();
	if (ec) return NULL;
	PortInternalPath(&cwd[0]);
	if (!szBuf)
		{ szBuf=(char*)malloc(cwd.size()+1); iSize=(int)cwd.size()+1; if (!szBuf) return NULL; }
	if ((int)cwd.size()>=iSize) return NULL;
	memcpy(szBuf,cwd.c_str(),cwd.size()+1);
	return szBuf;
	}

char *_fullpath(char *szAbs, const char *szRel, size_t iMax)
	{
	std::string rel(szRel ? szRel : "");
	for (auto &c : rel) if (c=='/') c='\\';
	bool absolute = !rel.empty() && (rel[0]=='\\' || (rel.size()>1 && rel[1]==':'));
	std::string full;
	if (absolute) full=rel;
	else
		{
		char cwd[_MAX_PATH+1];
		if (!_getcwd(cwd,_MAX_PATH)) return NULL;
		full = std::string(cwd);
		if (!rel.empty()) full += "\\" + rel;
		}
	/* normalize "." and ".." */
	std::vector<std::string> parts; std::string cur;
	std::string prefix;
	size_t start=0;
	if (full.size()>1 && full[1]==':') { prefix=full.substr(0,2); start=2; }
	for (size_t i=start; i<=full.size(); i++)
		{
		if (i==full.size() || full[i]=='\\')
			{
			if (cur==".." ) { if (!parts.empty()) parts.pop_back(); }
			else if (!cur.empty() && cur!=".") parts.push_back(cur);
			cur.clear();
			}
		else cur+=full[i];
		}
	std::string out=prefix;
	for (auto &p : parts) out += "\\" + p;
	if (out.empty() || out==prefix) out += "\\";
	if (!szAbs)
		{ szAbs=(char*)malloc(out.size()+1); iMax=out.size()+1; if (!szAbs) return NULL; }
	if (out.size()>=iMax) return NULL;
	memcpy(szAbs,out.c_str(),out.size()+1);
	return szAbs;
	}

int _chmod(const char *szPath, int iMode)
	{
	if (!szPath) return -1;
	char native[_MAX_PATH+1];
	PortPath(szPath,native);
	struct stat st;
	if (stat(native,&st)!=0) return -1;
	mode_t m = st.st_mode;
	if (iMode & _S_IWRITE) m |= S_IWUSR; else m &= ~(S_IWUSR);
#ifdef _WIN32
	return _chmod(native,(int)m);
#else
	return chmod(native,m);
#endif
	}

long filelength(int fd)
	{
	struct stat st;
	if (fstat(fd,&st)!=0) return -1;
	return (long)st.st_size;
	}

#endif /* !_WIN32 */

BOOL CopyFile(const char *szSource, const char *szTarget, BOOL fFailIfExists)
	{
	if (!szSource || !szTarget) return FALSE;
	char s[_MAX_PATH+1], t[_MAX_PATH+1];
	PortPath(szSource,s); PortPath(szTarget,t);
	std::error_code ec;
	auto opt = fFailIfExists ? fs::copy_options::none : fs::copy_options::overwrite_existing;
	bool ok = fs::copy_file(s,t,opt,ec);
	if (ok) { /* Win32 CopyFile clears nothing; make sure the copy is writable */ chmod(t,0644); }
	return ok && !ec;
	}

/* ---- time ---- */

#ifndef _WIN32 /* Windows: <sys/timeb.h> */
void _ftime(struct _timeb *pTime)
	{
	struct timespec ts;
	#ifdef __ANDROID__
	clock_gettime(CLOCK_REALTIME,&ts); /* Bionic has no timespec_get before API 29 */
#else
	timespec_get(&ts,TIME_UTC);
#endif
	pTime->time = ts.tv_sec;
	pTime->millitm = (unsigned short)(ts.tv_nsec/1000000);
	pTime->timezone = 0; pTime->dstflag = 0;
	}
#endif

/* ---- well-known directories ---- */

static std::string Internal(std::string s, bool trailing)
	{
	std::vector<char> b(s.begin(),s.end()); b.push_back(0);
	PortInternalPath(b.data());
	s = b.data();
	while (s.size()>1 && IsSep(s.back())) s.pop_back();
	if (trailing) s += "\\";
	return s;
	}

static std::string g_dataPath;

void PortSetDataPath(const char *szNative)
	{
	g_dataPath = szNative && *szNative ? Internal(szNative,false) : std::string();
	}

#if defined(PORT_HAVE_SDL) && (defined(__ANDROID__) || (defined(__APPLE__) && TARGET_OS_IPHONE))
#define PORT_MOBILE_DATA 1
/* Mobile: the app's Documents folder (filled with the Files app / Finder), or a
   ClonkPlanet folder in it if the user copied the whole extracted directory */
static std::string MobileDataDir()
	{
	std::string d;
#ifdef __ANDROID__
	if (const char *p = SDL_GetAndroidExternalStoragePath()) d = p;
#else
	if (const char *p = SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS)) d = p; /* owned by SDL */
#endif
	while (d.size() > 1 && d.back() == '/') d.pop_back();
	std::error_code ec;
	for (const char *sub : { "ClonkPlanet", "Clonk Planet", "Clonk" })
		if (fs::exists(d + "/" + sub + "/Graphics.c4g", ec)) return d + "/" + sub;
	return d;
	}
#endif

const char *PortGetDataPath()
	{
	std::string &s = g_dataPath;
	if (s.empty())
		{
		const char *e = getenv("OPENPLANET_DATA");
		if (e && *e) s = Internal(e,false);
#ifdef PORT_MOBILE_DATA
		else if (!MobileDataDir().empty()) s = Internal(MobileDataDir(),false);
#endif
		else { char cwd[_MAX_PATH+1]; if (_getcwd(cwd,_MAX_PATH)) s=Internal(cwd,false); }
		}
	return s.c_str();
	}

void PortEnterDataDir()
	{
#ifdef PORT_MOBILE_DATA
	/* the engine opens its files relative to the working directory */
	const char *e = getenv("OPENPLANET_DATA");
	_chdir(e && *e ? e : MobileDataDir().c_str());
#endif
	}

const char *PortGetTempPath()
	{
	static std::string s;
	if (s.empty())
		{
		std::error_code ec;
		s = Internal(fs::temp_directory_path(ec).string(),true);
		}
	return s.c_str();
	}

const char *PortGetConfigDir()
	{
	static std::string s;
	if (!s.empty()) return s.c_str();
	std::string d;
	const char *e = getenv("OPENPLANET_CONFIG_DIR");
	if (e && *e) d = e;
#if defined(PORT_HAVE_SDL) && (defined(__ANDROID__) || (defined(__APPLE__) && TARGET_OS_IPHONE))
	else { char *p = SDL_GetPrefPath("OpenPlanet","OpenPlanetEngine"); if (p) { d=p; SDL_free(p); } }
#elif defined(_WIN32)
	else { const char *a=getenv("APPDATA"); d = std::string(a ? a : ".") + "\\OpenPlanetEngine"; }
#elif defined(__APPLE__)
	else { const char *h=getenv("HOME"); d = std::string(h ? h : ".") + "/Library/Application Support/OpenPlanetEngine"; }
#else
	else
		{
		const char *x=getenv("XDG_CONFIG_HOME"), *h=getenv("HOME");
		if (x && *x) d = std::string(x)+"/openplanet";
		else d = std::string(h ? h : ".") + "/.config/openplanet";
		}
#endif
	std::error_code ec;
	fs::create_directories(d,ec);
	s = Internal(d,true);
	return s.c_str();
	}

const char *PortGetUserLanguage()
	{
	const char *vars[] = { "OPENPLANET_LANG", "LC_ALL", "LC_MESSAGES", "LANG", NULL };
	for (int i=0; vars[i]; i++)
		{
		const char *v = getenv(vars[i]);
		if (v && *v)
			{
			if (strncasecmp(v,"de",2)==0) return "DE";
			if (strncasecmp(v,"us",2)==0 || strncasecmp(v,"en",2)==0) return "US";
			if (strcmp(v,"C")!=0 && strcmp(v,"POSIX")!=0) return "US";
			}
		}
#ifdef PORT_HAVE_SDL
	int n=0; SDL_Locale **loc = SDL_GetPreferredLocales(&n);
	const char *res = "US";
	if (loc && n>0 && loc[0]->language && strncasecmp(loc[0]->language,"de",2)==0) res="DE";
	if (loc) SDL_free(loc);
	return res;
#else
	return "US";
#endif
	}

/* ---- Win32 file API ---- */

BOOL DeleteFile(const char *szPath)
	{
	if (!szPath) return FALSE;
	char native[_MAX_PATH+1];
	PortPath(szPath,native);
	std::error_code ec;
	if (fs::is_directory(native,ec)) return FALSE;
	return fs::remove(native,ec) && !ec;
	}

BOOL CreateDirectory(const char *szPath, void *)
	{
	return _mkdir(szPath)==0;
	}

DWORD GetTempPath(DWORD dwLen, char *szBuf)
	{
	const char *t = PortGetTempPath();
	DWORD n = (DWORD)strlen(t);
	if (!szBuf || n>=dwLen) return n+1; /* Win32: required size */
	memcpy(szBuf,t,n+1);
	return n;
	}

DWORD GetModuleFileName(HINSTANCE, char *szBuf, DWORD dwLen)
	{
	std::string exe;
#ifdef PORT_HAVE_SDL
	const char *base = SDL_GetBasePath(); /* directory of the executable (bundle resources on macOS) */
	if (base) { exe = std::string(base)+"openplanet"; }
#endif
	if (exe.empty())
		{
		std::error_code ec;
#ifdef __linux__
		exe = fs::read_symlink("/proc/self/exe",ec).string();
#endif
		if (exe.empty()) exe = (fs::current_path(ec)/"openplanet").string();
		}
	std::vector<char> b(exe.begin(),exe.end()); b.push_back(0);
	PortInternalPath(b.data());
	DWORD n = (DWORD)strlen(b.data());
	if (!szBuf || !dwLen) return 0;
	if (n>=dwLen) n=dwLen-1;
	memcpy(szBuf,b.data(),n); szBuf[n]=0;
	return n;
	}

BOOL SetCurrentDirectory(const char *szPath)
	{
	return _chdir(szPath)==0;
	}
