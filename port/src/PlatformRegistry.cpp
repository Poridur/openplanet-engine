/* OpenPlanet Engine - registry replacement (INI file)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * See port/include/PlatformRegistry.h. The file is read once on first access
 * and written through (atomically via temp file + rename) on every change. */
#define PORT_NO_FOPEN_MACRO
#include <Platform.h>
#include <PlatformRegistry.h>
#include <string>
#include <vector>
#include <mutex>

namespace {

struct Entry { std::string key, value; };
struct Section { std::string name; std::vector<Entry> entries; };

/* port: never destroyed - used from static destructors and threads during exit */
std::mutex &g_mutex_() { static std::mutex *p = new std::mutex; return *p; }
/* port: never destroyed - used from static destructors and threads during exit */
std::vector<Section> &g_sections_() { static std::vector<Section> *p = new std::vector<Section>; return *p; }
bool g_loaded = false;
/* port: never destroyed - used from static destructors and threads during exit */
std::string &g_path_() { static std::string *p = new std::string; return *p; } /* native path */

bool Same(const std::string &a, const std::string &b)
	{
	return strcasecmp(a.c_str(),b.c_str())==0;
	}

std::string DefaultPath()
	{
	char native[_MAX_PATH+1];
	return PortPath((std::string(PortGetConfigDir())+"openplanet.ini").c_str(),native);
	}

void Load()
	{
	if (g_loaded) return;
	g_loaded = true;
	g_sections_().clear();
	if (g_path_().empty()) g_path_() = DefaultPath();
	FILE *f = fopen(g_path_().c_str(),"rb");
	if (!f) return;
	std::string data; char buf[4096]; size_t n;
	while ((n=fread(buf,1,sizeof buf,f))>0) data.append(buf,n);
	fclose(f);
	int cur = -1;
	size_t pos = 0;
	while (pos<data.size())
		{
		size_t eol = data.find('\n',pos);
		if (eol==std::string::npos) eol=data.size();
		std::string line = data.substr(pos,eol-pos);
		pos = eol+1;
		if (!line.empty() && line.back()=='\r') line.pop_back();
		if (line.empty() || line[0]==';' || line[0]=='#') continue;
		if (line[0]=='[' && line.back()==']')
			{
			g_sections_().push_back(Section{ line.substr(1,line.size()-2), {} });
			cur = (int)g_sections_().size()-1;
			continue;
			}
		size_t eq = line.find('=');
		if (eq==std::string::npos || cur<0) continue;
		g_sections_()[cur].entries.push_back(Entry{ line.substr(0,eq), line.substr(eq+1) });
		}
	}

bool Save()
	{
	std::string out = "; OpenPlanet Engine configuration (replaces the Windows registry)\n";
	for (auto &s : g_sections_())
		{
		if (s.entries.empty()) continue;
		out += "\n[" + s.name + "]\n";
		for (auto &e : s.entries) out += e.key + "=" + e.value + "\n";
		}
	std::string tmp = g_path_() + ".tmp";
	FILE *f = fopen(tmp.c_str(),"wb");
	if (!f) return false;
	bool ok = fwrite(out.data(),1,out.size(),f)==out.size();
	ok = (fclose(f)==0) && ok;
	if (!ok) { remove(tmp.c_str()); return false; }
#ifdef _WIN32
	remove(g_path_().c_str());
#endif
	return rename(tmp.c_str(),g_path_().c_str())==0;
	}

Section *FindSection(const char *name, bool create)
	{
	for (auto &s : g_sections_()) if (Same(s.name,name)) return &s;
	if (!create) return NULL;
	g_sections_().push_back(Section{ name, {} });
	return &g_sections_().back();
	}

Entry *FindEntry(Section *s, const char *key)
	{
	for (auto &e : s->entries) if (Same(e.key,key)) return &e;
	return NULL;
	}

std::string Clean(const char *v)
	{
	std::string r(v ? v : "");
	for (auto &c : r) if (c=='\r' || c=='\n') c=' '; /* values are single-line */
	return r;
	}

}

void PortIniSetFile(const char *szNativePath)
	{
	std::lock_guard<std::mutex> lock(g_mutex_());
	g_path_() = szNativePath ? szNativePath : "";
	g_loaded = false; g_sections_().clear();
	}

const char *PortIniGetFile()
	{
	static std::string s;
	std::lock_guard<std::mutex> lock(g_mutex_());
	if (g_path_().empty()) g_path_() = DefaultPath();
	s = g_path_(); return s.c_str();
	}

BOOL PortIniGetString(const char *szSection, const char *szKey, char *szBuf, size_t iSize)
	{
	if (!szSection || !szKey || !szBuf || !iSize) return FALSE;
	std::lock_guard<std::mutex> lock(g_mutex_());
	Load();
	Section *s = FindSection(szSection,false); if (!s) return FALSE;
	Entry *e = FindEntry(s,szKey); if (!e) return FALSE;
	if (e->value.size()>=iSize) return FALSE; /* like ERROR_MORE_DATA */
	memcpy(szBuf,e->value.c_str(),e->value.size()+1);
	return TRUE;
	}

BOOL PortIniSetString(const char *szSection, const char *szKey, const char *szValue)
	{
	if (!szSection || !szKey) return FALSE;
	std::lock_guard<std::mutex> lock(g_mutex_());
	Load();
	Section *s = FindSection(szSection,true);
	Entry *e = FindEntry(s,szKey);
	std::string v = Clean(szValue);
	if (e) { if (e->value==v) return TRUE; e->value=v; }
	else s->entries.push_back(Entry{ szKey, v });
	return Save();
	}

BOOL PortIniDeleteValue(const char *szSection, const char *szKey)
	{
	if (!szSection || !szKey) return FALSE;
	std::lock_guard<std::mutex> lock(g_mutex_());
	Load();
	Section *s = FindSection(szSection,false); if (!s) return FALSE;
	for (size_t i=0; i<s->entries.size(); i++)
		if (Same(s->entries[i].key,szKey))
			{ s->entries.erase(s->entries.begin()+i); return Save(); }
	return FALSE;
	}
