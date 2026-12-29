/* OpenPlanet Engine - test of the text compiler for saved structures (saved games, scenarios).
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * A container with more than 680 objects wrote a "Contents=..." line longer than the old fixed
 * buffers (4096 characters read, 20000 written) and lost objects. C4ObjectList is replaced here by
 * a small stand-in with the same line format (the real one needs the whole object system);
 * C4Compiler.cpp is the real one. */
#include <C4Include.h>

static int g_fail=0, g_ok=0;
#define CHECK(c) do { if (c) g_ok++; else { g_fail++; printf("FAIL %s:%d: %s\n",__FILE__,__LINE__,#c); } } while(0)

/* ---- stand-in for the parts of C4ObjectList used by C4Compiler.cpp ---- */
C4ObjectList::C4ObjectList() { Default(); }
C4ObjectList::~C4ObjectList() { Clear(); }
void C4ObjectList::Default() { First=Last=NULL; Mass=0; szEnumerated=NULL; }
void C4ObjectList::Clear()
	{
	for (C4ObjectLink *l=First, *n; l; l=n) { n=l->Next; free(l->Obj); delete l; }
	First=Last=NULL;
	delete [] szEnumerated; szEnumerated=NULL;
	}
BOOL C4ObjectList::IsClear() { return First==NULL; }
BOOL C4ObjectList::ReadEnumerated(const char *szSource)
	{ szEnumerated=new char [SLen(szSource)+1]; SCopy(szSource,szEnumerated); return TRUE; }
BOOL C4ObjectList::Write(std::string &rTarget) /* same loop as the real one */
	{
	char ostr[25];
	for (C4ObjectLink *l=First; l && l->Obj; l=l->Next)
		if (l->Obj->Status) { sprintf(ostr,"%d;",l->Obj->Number); rTarget+=ostr; }
	return TRUE;
	}

/* ---- id and name lists are not used by the test record ---- */
BOOL C4IDList::Read(const char *, int) { return FALSE; }
BOOL C4IDList::Write(std::string &, int) { return FALSE; }
BOOL C4NameList::Read(const char *, int) { return FALSE; }
BOOL C4NameList::Write(char *, int) { return FALSE; }
C4ID C4Id(const char *) { return 0; }
void GetC4IdText(C4ID, char *sz) { sz[0]=0; }

struct Rec { int Num; char Name[100]; C4ObjectList Contents; };
static C4CompilerValue RecMap[] = {
	{ (char*)"Chest",   C4CV_Section, 0, 0 },
	{ (char*)"Num",       C4CV_Integer, offsetof(Rec,Num), 1 },
	{ (char*)"Name",      C4CV_String,  offsetof(Rec,Name), 100 },
	{ (char*)"Contents",  C4CV_ObjectList, offsetof(Rec,Contents), 1 },
	{ NULL, C4CV_End, 0, 0 } };

static void TestManyObjects(int iCount)
	{
	printf("-- container with %d objects\n",iCount);
	Rec a; a.Num=7; strcpy(a.Name,"Chest");
	std::string expect;
	for (int i=0; i<iCount; i++)
		{
		C4Object *o=(C4Object*)calloc(1,sizeof(C4Object)); o->Number=1000+i; o->Status=1; /* only these two are read */
		C4ObjectLink *l=new C4ObjectLink; l->Obj=o; l->Next=NULL; l->Prev=a.Contents.Last;
		if (a.Contents.Last) a.Contents.Last->Next=l; else a.Contents.First=l;
		a.Contents.Last=l;
		expect+=std::to_string(1000+i)+";";
		}
	Rec def; def.Num=0; def.Name[0]=0;
	char *text=NULL; int size=0;
	C4Compiler c;
	CHECK(c.DecompileStructure(RecMap,&a,&def,&text,&size));
	CHECK(text && size>0 && strstr(text,expect.c_str())!=NULL); /* all numbers written, none cut */
	Rec b; b.Num=0; b.Name[0]=0;
	CHECK(text && c.CompileStructure(RecMap,text,&b));
	CHECK(b.Num==7 && SEqual(b.Name,"Chest"));
	CHECK(b.Contents.szEnumerated && expect==b.Contents.szEnumerated); /* all numbers read back */
	delete [] text;
	}

int main()
	{
	TestManyObjects(10);
	TestManyObjects(680);
	TestManyObjects(681);
	TestManyObjects(5000);
	printf("\n%d checks ok, %d failed\n",g_ok,g_fail);
	return g_fail ? 1 : 0;
	}
