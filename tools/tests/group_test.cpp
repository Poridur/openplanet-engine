/* OpenPlanet Engine - test for C4Group, INI registry, resource strings, file layer.
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 * Usage: group_test <game data directory, e.g. game/ClonkPlanet> */
#include <C4Include.h>
#include <string>
#include "../../standard/zlib/zlib.h"
#ifndef _WIN32
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/resource.h>
#include <signal.h>
#endif

static int g_fail=0, g_ok=0;
#define CHECK(c) do { if (c) g_ok++; else { g_fail++; printf("FAIL %s:%d: %s\n",__FILE__,__LINE__,#c); } } while(0)

struct TestCfg { int Num; char Str[CFG_MaxString+1]; char Def[CFG_MaxString+1]; };
static CStdConfigValue TestMap[] = {
	{ CFG_Company, (char*)"TestCo", 0,0 }, { CFG_Product, (char*)"TestProd", 0,0 }, { CFG_Section, (char*)"Sec", 0,0 },
	{ CFG_Integer, (char*)"Num", offsetof(TestCfg,Num), 42 },
	{ CFG_String,  (char*)"Str", offsetof(TestCfg,Str), 0 },
	{ CFG_String,  (char*)"Def", offsetof(TestCfg,Def), (intptr_t)"Freeware Player" },
	{ CFG_End, 0,0,0 } };
class TestConfig: public CStdConfig { public: void L(TestCfg *c){ Load(TestMap,c);} void S(TestCfg *c){ Save(TestMap,c);} };

/* zlib: group files are gzip files with the magic 1e 8c; plain gzip, mixed magic, several members and
   uncompressed files are read as well */
static void PutFile(const char *n, const std::string &s) { FILE *f=fopen(n,"wb"); CHECK(f!=NULL); if (f) { fwrite(s.data(),1,s.size(),f); fclose(f); } }
static std::string GetFile(const char *n) { std::string s; int c; FILE *f=fopen(n,"rb"); if (f) { while ((c=fgetc(f))!=EOF) s+=(char)c; fclose(f); } return s; }
static std::string Unpack(const char *n, int *piClose=NULL)
	{
	std::string s; char b[777]; int i, c; gzFile g=gzopen(n,"rb"); CHECK(g!=NULL); if (!g) return s;
	while ((i=gzread(g,b,sizeof(b)))>0) s.append(b,i);
	c=gzclose(g); if (piClose) *piClose=(i<0) ? i : c; return s;
	}
static void TestGz()
	{
	printf("-- compressed files\n");
	const char *n="group_test_gz.tmp"; std::string raw; unsigned r=1; int rc;
	for (int i=0; i<300000; i++) { r=r*1103515245u+12345u; raw+=(char)((i/500)&1 ? r>>24 : i/7); }
	gzFile g=gzopen(n,"wb1"); CHECK(g!=NULL); if (!g) return;
	for (size_t i=0; i<raw.size(); i+=1024) gzwrite(g,&raw[i],raw.size()-i<1024 ? (unsigned)(raw.size()-i) : 1024);
	CHECK(gzclose(g)==Z_OK);
	std::string z=GetFile(n);
	CHECK(z.size()>1000 && z.size()<raw.size() && !memcmp(z.data(),"\x1e\x8c\x08\0",4));
	CHECK(Unpack(n,&rc)==raw && rc==Z_OK); CHECK(UncompressedFileSize(n)==(int)raw.size());
	const char *mag[3]={"\x1f\x8b","\x1f\x8c","\x1e\x8b"};
	for (int i=0; i<3; i++) { std::string y=z; y[0]=mag[i][0]; y[1]=mag[i][1]; PutFile(n,y); CHECK(Unpack(n)==raw); }
	PutFile(n,z+z); CHECK(Unpack(n)==raw+raw);
	PutFile(n,z+"garbage"); CHECK(Unpack(n)==raw);
	const char *txt[4]={"","\x1e","\x1e\x8c","[Head]\r\nplain"};
	for (int i=0; i<4; i++) { PutFile(n,txt[i]); CHECK(Unpack(n)==txt[i]); }
	PutFile(n,z.substr(0,z.size()/2)); CHECK(Unpack(n,&rc)==raw.substr(0,Unpack(n).size()) && rc!=Z_OK);
	{ std::string y=z; y[y.size()-6]^=1; PutFile(n,y); Unpack(n,&rc); CHECK(rc!=Z_OK); } /* wrong check sum */
	remove(n);
	}

static void TestDistance()
	{
	CHECK(Distance(0,0,3,4)==5);
	CHECK(Distance(-2000000000,0,2000000000,0)==2147483647); /* damaged coordinates: no overflow */
	}

#ifndef _WIN32
/* Paths in the engine's own form (backslashes) reach the file system as native paths, even where <cstdio> comes
   after Platform.h (its fopen macro must survive); and a rename across file systems copies and deletes. */
static void TestPortPaths(const char *szTmp)
	{
	printf("-- native paths, other file system\n");
	char d[_MAX_PATH+1]; sprintf(d,"%s\\pp",szTmp); PortInternalPath(d);
	EraseItem(d); CHECK(_mkdir(d)==0);
	char f[_MAX_PATH+1]; sprintf(f,"%s\\log.txt",d);
	FILE *h=fopen(f,"a+"); CHECK(h!=NULL); if (h) { fputs("x",h); fclose(h); }
	char nat[_MAX_PATH+1]; PortPath(f,nat); struct stat st; CHECK(stat(nat,&st)==0);
	FILE *w=fopen(f,"rb"); CHECK(w!=NULL); if (w) fclose(w);
	{ /* no backslash-named file in the working folder */
	int bs=0; DIR *dir=opendir("."); while (dir) { struct dirent *e=readdir(dir); if (!e) break; if (strchr(e->d_name,'\\')) bs++; }
	if (dir) closedir(dir); CHECK(bs==0); }
	struct stat s1,s2; CHECK(stat(nat,&s2)==0);
	/* /dev/shm exists on Linux only; elsewhere the cross-device part is skipped */
	if (stat("/dev/shm",&s1)==0 && s1.st_dev!=s2.st_dev && access("/dev/shm",W_OK)==0)
		{
		char src[_MAX_PATH+1]; sprintf(src,"/dev/shm/op_xdev_%d.txt",(int)getpid());
		FILE *a=fopen(src,"wb"); CHECK(a!=NULL); if (a) { fputs("cross",a); fclose(a); }
		char dst[_MAX_PATH+1]; sprintf(dst,"%s\\moved.txt",d);
		CHECK(RenameFile(src,dst)); CHECK(!FileExists(src) && FileExists(dst) && FileSize(dst)==5);
		/* a group closed with the temporary folder on the other file system */
		C4Group_SetTempPath("/dev/shm/");
		char g[_MAX_PATH+1]; sprintf(g,"%s\\xdev.c4g",d);
		C4Group w2; CHECK(w2.Open(g,TRUE)); CHECK(w2.Add("a.txt",(void*)"abc",3)); CHECK(w2.Close());
		C4Group r2; CHECK(r2.Open(g)); CHECK(r2.EntryCount()==1); r2.Close();
		C4Group_SetTempPath("");
		}
	else printf("   (no second file system found: cross-device part skipped)\n");
	CHECK(EraseItem(d));
	}
#endif

static void TestStrings()
	{
	printf("-- resource strings\n");
	SetStringResource(NULL,FALSE);
	CHECK(SEqual(LoadResStr(IDS_BTN_CANCEL),"Abbruch"));
	CHECK(SEqual(LoadResStr(IDS_NET_NOTACTIVE),"Netzwerk nicht aktiviert."));
	SetStringResource(NULL,TRUE);
	CHECK(SEqual(LoadResStr(IDS_BTN_CANCEL),"Cancel"));
	printf("   %s\n",LoadResStr(IDS_BTN_CANCEL));
	SetStringResource(NULL,FALSE);
	CHECK(SEqual(LoadResStr(IDS_NET_LOSTHOST),"Verbindung zum Host abgebrochen. Spiel wird alleine fortgesetzt."));
	CHECK(SEqual(LoadResStr(IDS_NET_FILENOTICE)+SLen(LoadResStr(IDS_NET_FILENOTICE))-9,"zul\xE4ssig.")); /* cp1252 byte kept */
	CHECK(LoadResStr(1)[0]==0);
	}

static void TestRegistry(const char *szTmp)
	{
	printf("-- INI registry\n");
	char ini[_MAX_PATH+1]; sprintf(ini,"%s/test.ini",szTmp); remove(ini);
	PortIniSetFile(ini);
	const char *key="Software\\RedWolf Design\\Clonk 4\\General";
	char buf[100]; DWORD dw=0;
	CHECK(!GetRegistryString(key,"Name",buf,100));
	CHECK(SetRegistryString(key,"Name","Freeware Player"));
	CHECK(SetRegistryDWord(key,"DebugMode",7));
	CHECK(GetRegistryString("software\\redwolf design\\clonk 4\\general","NAME",buf,100) && SEqual(buf,"Freeware Player"));
	CHECK(GetRegistryDWord(key,"DebugMode",&dw) && dw==7);
	CHECK(!GetRegistryDWord(key,"Name",&dw));
	PortIniSetFile(ini); /* drop cache: must reload from disk */
	CHECK(GetRegistryString(key,"Name",buf,100) && SEqual(buf,"Freeware Player"));
	CHECK(DeleteRegistryValue(key,"Name"));
	CHECK(!GetRegistryString(key,"Name",buf,100));
	CHECK(!GetRegistryString(key,"DebugMode",buf,1)); /* buffer too small */
	/* CStdConfig on top of it */
	TestCfg c; memset(&c,0,sizeof c); TestConfig tc;
	tc.L(&c); CHECK(c.Num==42 && SEqual(c.Def,"Freeware Player") && !c.Str[0]);
	c.Num=5; SCopy("C:\\Spiele\\Clonk",c.Str); tc.S(&c);
	TestCfg c2; memset(&c2,0,sizeof c2); PortIniSetFile(ini); tc.L(&c2);
	CHECK(c2.Num==5 && SEqual(c2.Str,"C:\\Spiele\\Clonk"));
	printf("   ini file: %s\n",PortIniGetFile());
	FILE *f=fopen(ini,"rb"); char line[200]; while (f && fgets(line,200,f)) printf("   | %s",line); if (f) fclose(f);
	}

static void TestFiles(const char *szTmp)
	{
	printf("-- file layer\n");
	char d[_MAX_PATH+1]; sprintf(d,"%s\\ft",szTmp); PortInternalPath(d);
	EraseItem(d);
	CHECK(_mkdir(d)==0); CHECK(_mkdir(d)!=0);
	char f[_MAX_PATH+1]; sprintf(f,"%s\\Hello.TXT",d);
	CHECK(CreateItem(f));
	char f2[_MAX_PATH+1]; sprintf(f2,"%s/hello.txt",d); for (char *p=f2;*p;p++) if (*p=='\\') *p='/';
	CHECK(FileExists(f2)); /* case + separator */
	struct _finddata_t fd; char spec[_MAX_PATH+1]; sprintf(spec,"%s\\*.*",d);
	intptr_t h=_findfirst(spec,&fd); int n=0,files=0; BOOL fSaw=FALSE;
	if (h>=0) { do { n++; if (!(fd.attrib & _A_SUBDIR)) { files++; fSaw=SEqual(fd.name,"Hello.TXT"); } } while (_findnext(h,&fd)==0); _findclose(h); }
	CHECK(n==3 && files==1 && fSaw); /* ".", "..", Hello.TXT */
	CHECK(ItemIdentical("a\\b\\..\\c","a\\c"));
	CHECK(SEqual(GetFilename("x/y\\z.c4g"),"z.c4g"));
	CHECK(SEqual(GetExtension("dir.x/file.c4g"),"c4g") && !*GetExtension("noext"));
	char cwd[_MAX_PATH+1]; CHECK(_getcwd(cwd,_MAX_PATH) && !strchr(cwd,'/'));
#ifdef _WIN32
	CHECK(cwd[1]==':'); /* real CRT: drive letter */
#else
	CHECK(cwd[0]=='\\'); /* internal form: \Users\... */
#endif
	CHECK(EraseItem(d)); CHECK(!FileExists(d));
	}

static void ListGroup(C4Group &g, const char *szName, int iMaxLines)
	{
	printf("   %s: Maker=%s Version=%d entries=%d bytes=%d\n",szName,g.GetMaker(),g.GetVersion(),g.EntryCount(),g.EntrySize());
	char fn[_MAX_FNAME+1]; int size; BOOL child; int lines=0;
	g.ResetSearch();
	for (BOOL ok=g.FindEntry("*.*",fn,&size,&child); ok && lines<iMaxLines; ok=g.FindNextEntry("*.*",fn,&size,&child),lines++)
		printf("     %-24s %8d%s\n",fn,size,child?" (group)":"");
	}

/* Groups made here: nested groups, invalid entry names, a full disk keeps the old file */
static void TestGroupSafety(const char *szTmp)
	{
	printf("-- C4Group: nested, damaged, disk full\n");
	char dir[_MAX_PATH+1], outer[_MAX_PATH+1], inner[_MAX_PATH+1], p[_MAX_PATH+1];
	snprintf(dir,sizeof dir,"%s\\gs",szTmp); PortInternalPath(dir); EraseItem(dir); CHECK(_mkdir(dir)==0);
	snprintf(inner,sizeof inner,"%s\\Inner.c4d",dir); snprintf(outer,sizeof outer,"%s\\Outer.c4d",dir);
	static char big[400000]; unsigned r=7; for (size_t i=0; i<sizeof big; i++) { r=r*1103515245u+12345u; big[i]=(char)(r>>20); }
	{ C4Group g; CHECK(g.Open(inner,TRUE)); CHECK(g.Add("a.txt",(void*)"abc",3)); CHECK(g.Close()); }
	{ C4Group g; CHECK(g.Open(outer,TRUE)); CHECK(g.Add(inner,"Inner.c4d")); CHECK(g.Add("b.bin",big,sizeof big)); CHECK(g.Close()); }
	/* change the child, both groups are rewritten */
	snprintf(p,sizeof p,"%s\\Inner.c4d",outer);
	{ C4Group g; CHECK(g.Open(p)); CHECK(g.Add("c.txt",(void*)"defg",4)); CHECK(g.Close()); }
	{ C4Group g; CHECK(g.Open(p)); CHECK(g.EntryCount()==2 && g.EntrySize("c.txt")==4); g.Close(); }
	/* failing opens (leaks and double deletes show with ASan) */
	{ C4Group g; snprintf(p,sizeof p,"%s\\None.c4d\\x.c4d",outer); CHECK(!g.Open(p)); }
	{ C4Group g; snprintf(p,sizeof p,"%s\\*.c4d",outer); CHECK(!g.Open(p)); }
	{ C4Group g; snprintf(p,sizeof p,"%s\\b.bin",outer); CHECK(!g.Open(p)); }
	{ /* mother stays with the caller */
	C4Group m; CHECK(m.Open(outer)); { C4Group g; CHECK(!g.OpenAsChild(&m,"Inner.c4d\\none.c4d")); }
	{ C4Group g; CHECK(g.OpenAsChild(&m,"Inner.c4d")); g.Close(); } CHECK(m.EntryCount()==2); m.Close(); }
	/* a failed read hands no buffer back */
	{ C4Group g; CHECK(g.Open(outer)); BYTE *b=(BYTE*)1; CHECK(!g.LoadEntry("nothing",&b) && !b); g.Close(); }
	/* entry names that are no plain file names */
	char natInner[_MAX_PATH+1]; std::string raw=Unpack(PortPath(inner,natInner)); CHECK(raw.size()>=204+257); const char *bad[]={"..",".","","*","a?b","x/.."};
	for (const char *n : bad)
		{
		if (raw.size()<204+257) break;
		std::string s=raw; memset(&s[204],0,257); memcpy(&s[204],n,strlen(n));
		snprintf(p,sizeof p,"%s\\Bad.c4d",dir); char nat[_MAX_PATH+1]; PutFile(PortPath(p,nat),s);
		C4Group g; CHECK(!g.Open(p));
		}
#ifndef _WIN32
	/* disk full (file size limit): saving fails, the old group stays whole and no temporary file remains */
	{ /* leftovers of an earlier aborted run would count below */
	DIR *d0=opendir("."); while (d0) { struct dirent *e=readdir(d0); if (!e) break; if (!strncmp(e->d_name,"Outer.0",7) || !strncmp(e->d_name,"Inner.0",7)) remove(e->d_name); }
	if (d0) closedir(d0); }
	struct rlimit old, lim; getrlimit(RLIMIT_FSIZE,&old); lim=old; lim.rlim_cur=300000; signal(SIGXFSZ,SIG_IGN);
	setrlimit(RLIMIT_FSIZE,&lim);
	{ C4Group g; CHECK(g.Open(outer)); CHECK(g.Add("d.txt",(void*)"x",1)); CHECK(!g.Close()); }
	snprintf(p,sizeof p,"%s\\Inner.c4d",outer);
	{ C4Group g; CHECK(g.Open(p)); CHECK(g.Add("e.txt",(void*)"y",1)); CHECK(!g.Close()); }
	setrlimit(RLIMIT_FSIZE,&old);
	{ C4Group g; CHECK(g.Open(outer)); CHECK(g.EntryCount()==2 && g.EntrySize("b.bin")==(int)sizeof big);
	BYTE *b=NULL; CHECK(g.LoadEntry("b.bin",&b) && !memcmp(b,big,sizeof big)); delete [] b; g.Close(); }
	int n=0; DIR *d=opendir("."); while (d) { struct dirent *e=readdir(d); if (!e) break; if (strstr(e->d_name,"Outer.0") || strstr(e->d_name,"Inner.0")) { n++; printf("   left: %s\n",e->d_name); } }
	if (d) closedir(d); CHECK(n==0);
	/* folder that cannot be written: buffer belongs to the caller, no double delete */
	C4Group f; CHECK(f.Open(dir)); BYTE *h=new BYTE[3]; snprintf(p,sizeof p,"none\\x.txt");
	if (!f.Add("none/x.txt",h,3,FALSE,TRUE)) delete [] h; else CHECK(!"written to a missing folder"); f.Close();
#endif
	CHECK(EraseItem(dir));
	}

static void TestGroups(const char *szGame, const char *szTmp)
	{
	printf("-- C4Group (%s)\n",szGame);
	char path[_MAX_PATH+1];
	sprintf(path,"%s\\Graphics.c4g",szGame); PortInternalPath(path);
	C4Group g;
	CHECK(g.Open(path));
	ListGroup(g,"Graphics.c4g",8);
	CHECK(g.EntryCount()==23);
	char out[_MAX_PATH+1]; sprintf(out,"%s/Portrait1.bmp",szTmp);
	CHECK(g.ExtractEntry("Portrait1.bmp",out));
	CHECK(FileSize(out)==31078);
	BYTE *buf=NULL; int size=0;
	CHECK(g.LoadEntry("Portrait1.bmp",&buf,&size) && size==31078 && buf[0]=='B' && buf[1]=='M');
	delete [] buf;
	CHECK(g.Close());
	/* mixed separators / lower case */
	sprintf(path,"%s/graphics.C4G",szGame);
	C4Group g1; CHECK(g1.Open(path)); CHECK(g1.EntryCount()==23); g1.Close();
	/* Objects.c4d with nested groups */
	sprintf(path,"%s\\Objects.c4d",szGame); PortInternalPath(path);
	C4Group o; CHECK(o.Open(path));
	ListGroup(o,"Objects.c4d",6);
	char child[_MAX_FNAME+1]; int csize; BOOL isChild;
	CHECK(o.FindEntry("*.c4d",child,&csize,&isChild));
	printf("   first child group: %s\n",child);
	o.Close();
	char cpath[_MAX_PATH+1]; sprintf(cpath,"%s\\%s",path,child);
	C4Group c; CHECK(c.Open(cpath));
	ListGroup(c,child,6);
	BYTE *dbuf=NULL; int dsize=0;
	CHECK(c.LoadEntry("DescDE.txt",&dbuf,&dsize,1) && dsize>0);
	if (dbuf) { printf("   DescDE.txt (%d bytes) begins: %.40s\n",dsize,(char*)dbuf); delete [] dbuf; }
	c.Close();
	/* grandchild (group inside group inside group file) */
	strcat(cpath,"\\Blast.c4d");
	C4Group gc; CHECK(gc.Open(cpath));
	BYTE *dbuf2=NULL; int dsize2=0;
	CHECK(gc.LoadEntry("DefCore.txt",&dbuf2,&dsize2,1) && dsize2>0);
	if (dbuf2) { printf("   Blast.c4d\\DefCore.txt (%d bytes): %.30s\n",dsize2,(char*)dbuf2); delete [] dbuf2; }
	gc.Close();
	/* write: create a group, close, reopen, compare */
	sprintf(path,"%s\\new.c4g",szTmp); PortInternalPath(path);
	EraseItem(path);
	C4Group w; CHECK(w.Open(path,TRUE));
	const char *text="Hello OpenPlanet";
	CHECK(w.Add("Hello.txt",(void*)text,SLen(text)));
	w.SetMaker("OpenPlanet Test");
	CHECK(w.Close());
	C4Group r; CHECK(r.Open(path));
	BYTE *rbuf=NULL; int rsize=0;
	CHECK(r.LoadEntry("hello.txt",&rbuf,&rsize) && rsize==SLen(text) && memcmp(rbuf,text,rsize)==0);
	CHECK(SEqual(r.GetMaker(),"OpenPlanet Test"));
	delete [] rbuf; r.Close();
	/* round trip of a real group: rewrite Graphics.c4g copy, entries identical */
	char cp[_MAX_PATH+1]; sprintf(cp,"%s\\gcopy.c4g",szTmp); PortInternalPath(cp);
	sprintf(path,"%s\\Graphics.c4g",szGame); PortInternalPath(path);
	CHECK(CopyItem(path,cp));
	C4Group rc; CHECK(rc.Open(cp)); rc.SetMaker("rewritten"); CHECK(rc.Close());
	C4Group rc2; CHECK(rc2.Open(cp)); CHECK(rc2.EntryCount()==23 && SEqual(rc2.GetMaker(),"rewritten"));
	BYTE *b2=NULL; int s2=0; CHECK(rc2.LoadEntry("Portrait1.bmp",&b2,&s2) && s2==31078 && b2[0]=='B'); delete [] b2; rc2.Close();
	}

int main(int argc, char **argv)
	{
	if (argc<2) { printf("usage: %s <gamedir|->  (\"-\": skip the tests that need game data)\n",argv[0]); return 2; }
	char tmp[_MAX_PATH+1]; snprintf(tmp,sizeof tmp,"%sgroup_test_tmp",PortGetTempPath()); PortInternalPath(tmp);
	EraseItem(tmp); _mkdir(tmp);
	char nat[_MAX_PATH+1]; PortPath(tmp,nat); /* forward-slash form for the "native paths accepted" checks */
	TestDistance(); TestGz();
	TestStrings();
	TestGroupSafety(nat);
	TestRegistry(nat);
	TestFiles(nat);
#ifndef _WIN32
	TestPortPaths(nat);
#endif
	if (strcmp(argv[1],"-")!=0) TestGroups(argv[1],tmp);
	EraseItem(tmp);
	printf("\n%d checks ok, %d failed\n",g_ok,g_fail);
	return g_fail ? 1 : 0;
	}
