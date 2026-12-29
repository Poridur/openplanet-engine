/* Copyright (C) 1998-2000  Matthes Bender  RedWolf Design */

/* Handles group files */

#include <C4Include.h>

#ifdef _MSC_VER /* port */
#include <sys/utime.h>
#else
#include <utime.h>
#endif
#include <sys/stat.h> /* port */

//------------------------------ File Sort Lists -------------------------------------------

const char *C4CFN_FLS[] = 
	{ 
	C4CFN_Mouse,						C4FLS_Mouse,
	C4CFN_Keyboard,					C4FLS_Keyboard,
	C4CFN_Easy,							C4FLS_Easy,
	C4CFN_Material,					C4FLS_Material,
	C4CFN_Graphics,					C4FLS_Graphics,
	C4CFN_DefFiles,					C4FLS_Def,
	C4CFN_PlayerFiles,			C4FLS_Player,
	C4CFN_ObjectInfoFiles,	C4FLS_Object,
	C4CFN_ScenarioFiles,		C4FLS_Scenario,
	C4CFN_FolderFiles,			C4FLS_Folder,
	NULL, NULL
	};

//---------------------------- Global C4Group_Functions -------------------------------------------

char C4Group_Maker[C4GroupMaxMaker+1]="";
char C4Group_Passwords[CFG_MaxString+1]="";
char C4Group_TempPath[_MAX_PATH+1]="";
char C4Group_Ignore[_MAX_PATH+1]=".;..;cvs";
const char **C4Group_SortList = NULL;
BOOL (*C4Group_ProcessCallback)(const char *, int)=NULL;

void C4Group_SetProcessCallback(BOOL (*fnCallback)(const char *, int))
	{
	C4Group_ProcessCallback = fnCallback;
	}

void C4Group_SetSortList(const char **ppSortList)
	{
	C4Group_SortList = ppSortList;
	}

void C4Group_SetMaker(const char *szMaker)
	{
	if (!szMaker) C4Group_Maker[0]=0;
	else SCopy(szMaker,C4Group_Maker,C4GroupMaxMaker);
	}

void C4Group_SetPasswords(const char *szPassword)
	{
	if (!szPassword) C4Group_Passwords[0]=0;
	else SCopy(szPassword,C4Group_Passwords,CFG_MaxString);
	}

void C4Group_SetTempPath(const char *szPath)
	{
	if (!szPath || !szPath[0]) C4Group_TempPath[0]=0;
	else { SCopy(szPath,C4Group_TempPath,_MAX_PATH); AppendBackslash(C4Group_TempPath); }
	}

const char *C4Group_GetTempPath()
	{
	return C4Group_TempPath;
	}

BOOL C4Group_IsGroup(const char *szFilename)
	{
	C4Group hGroup; if (hGroup.Open(szFilename))	{ hGroup.Close(); return TRUE; }
	return FALSE;
	}

int C4Group_GetCreation(const char *szFilename)
	{
	int iResult = -1;
	C4Group hGroup; 
	if (hGroup.Open(szFilename)) { iResult=hGroup.GetCreation(); hGroup.Close(); }
	return iResult;
	}

BOOL C4Group_SetOriginal(const char *szFilename, BOOL fOriginal)
	{
	C4Group hGroup; 
	if (!hGroup.Open(szFilename)) return FALSE;
	hGroup.MakeOriginal(fOriginal);
	if (!hGroup.Close()) return FALSE;
	return TRUE;
	}

BOOL C4Group_CopyItem(const char *szSource, const char *szTarget1)
	{
	// Parameter check
	char szTarget[_MAX_PATH+1]; SCopy(szTarget1,szTarget,_MAX_PATH);
	if (!szSource || !szTarget || !szSource[0] || !szTarget[0]) return FALSE;

	// Backslash terminator indicates target is a path only (append filename)
	if (szTarget[SLen(szTarget)-1]=='\\') SAppend(GetFilename(szSource),szTarget);

	// Check for identical source and target
	if (ItemIdentical(szSource,szTarget)) return TRUE;

	// Source and target are simple items
	if (ItemExists(szSource) && CreateItem(szTarget))	return CopyItem(szSource,szTarget);

	// Source & target
	C4Group hSourceParent, hTargetParent;
	char szSourceParentPath[_MAX_PATH+1],szTargetParentPath[_MAX_PATH+1];
	GetParentPath(szSource,szSourceParentPath); GetParentPath(szTarget,szTargetParentPath);
	
	// Temp filename
	char szTempFilename[_MAX_PATH+1]; 
	SCopy(C4Group_TempPath,szTempFilename); 
	SAppend(GetFilename(szSource),szTempFilename);
	MakeTempFilename(szTempFilename);
	
	// Extract source to temp file
	if ( !hSourceParent.Open(szSourceParentPath)
		|| !hSourceParent.Extract(GetFilename(szSource),szTempFilename)
		|| !hSourceParent.Close() ) return FALSE;

	// Move temp file to target
	if ( !hTargetParent.Open(szTargetParentPath) 
		|| !hTargetParent.Move(szTempFilename,GetFilename(szTarget))
		|| !hTargetParent.Close() ) { EraseItem(szTempFilename); return FALSE; }

	return TRUE;
	}

BOOL C4Group_MoveItem(const char *szSource, const char *szTarget1)
	{
	// Parameter check
	char szTarget[_MAX_PATH+1]; SCopy(szTarget1,szTarget,_MAX_PATH);
	if (!szSource || !szTarget || !szSource[0] || !szTarget[0]) return FALSE;

	// Backslash terminator indicates target is a path only (append filename)
	if (szTarget[SLen(szTarget)-1]=='\\') SAppend(GetFilename(szSource),szTarget);

	// Check for identical source and target
	if (ItemIdentical(szSource,szTarget)) return TRUE;

	// Source and target are simple items
	if (ItemExists(szSource) && CreateItem(szTarget))	return MoveItem(szSource,szTarget);

	// Source & target
	C4Group hSourceParent, hTargetParent;
	char szSourceParentPath[_MAX_PATH+1],szTargetParentPath[_MAX_PATH+1];
	GetParentPath(szSource,szSourceParentPath); GetParentPath(szTarget,szTargetParentPath);
	
	// Temp filename
	char szTempFilename[_MAX_PATH+1]; 
	SCopy(C4Group_TempPath,szTempFilename); 
	SAppend(GetFilename(szSource),szTempFilename);
	MakeTempFilename(szTempFilename);
	
	// Extract source to temp file
	if ( !hSourceParent.Open(szSourceParentPath)
		|| !hSourceParent.Extract(GetFilename(szSource),szTempFilename)
		|| !hSourceParent.Close() ) return FALSE;

	// Move temp file to target
	if ( !hTargetParent.Open(szTargetParentPath) 
		|| !hTargetParent.Move(szTempFilename,GetFilename(szSource))
		|| !hTargetParent.Close() ) { EraseItem(szTempFilename); return FALSE; }

	// Delete original file
	if ( !hSourceParent.Open(szSourceParentPath)
		|| !hSourceParent.DeleteEntry(GetFilename(szSource))
		|| !hSourceParent.Close() ) return FALSE;

	return TRUE;
	}

BOOL C4Group_PackDirectory(const char *szFilename)
	{

	// Check file type
	if (!(FileAttributes(szFilename) & _A_SUBDIR)) return FALSE;

  // Ignore
	if (SIsModule(C4Group_Ignore,GetFilename(szFilename))) return TRUE;

  // Turn subfolders to groups
  char szContents[_MAX_PATH+1];
  SCopy(szFilename,szContents); SAppend("\\*.*",szContents);
  ForEachFile(szContents,_A_SUBDIR,C4Group_PackDirectory);
  
	// Process message
  if (C4Group_ProcessCallback)
		C4Group_ProcessCallback(szFilename,0);

  // Create group file
  C4Group hGroup;
  char szTempFilename[_MAX_PATH+1];
	if (C4Group_TempPath[0]) { SCopy(C4Group_TempPath,szTempFilename); SAppend(GetFilename(szFilename),szTempFilename); }
	else SCopy(szFilename,szTempFilename); 
	MakeTempFilename(szTempFilename);
  if (!hGroup.Open(szTempFilename,TRUE)) return FALSE; 

  // Add folder contents to group
  SCopy(szFilename,szContents); SAppend("\\*.*",szContents);
  if (!hGroup.Add(szContents)) { hGroup.Close(); return FALSE; }

	// Close group
	hGroup.SortByList(C4Group_SortList,szFilename);
  if (!hGroup.Close()) return FALSE; 

  // Delete folder
  if (!EraseDirectory(szFilename)) return FALSE; 

  // Name group file
  if (!RenameFile(szTempFilename,szFilename)) return FALSE; 

  return TRUE;
	}

BOOL C4Group_UnpackDirectory(const char *szFilename)
	{
	// Already unpacked: success
	if (FileAttributes(szFilename) & _A_SUBDIR) return TRUE;

	// Not a real file: unpack parent directory first
	char szParentFilename[_MAX_PATH+1];
	if (!FileExists(szFilename))
		if (GetParentPath(szFilename,szParentFilename,_MAX_PATH))
			if (!C4Group_UnpackDirectory(szParentFilename))
				return FALSE;

	// Open group
  C4Group hGroup;
  if (!hGroup.Open(szFilename)) return FALSE;

	// Process message
  if (C4Group_ProcessCallback)
		C4Group_ProcessCallback(szFilename,0);

  // Create target directory
	char szFoldername[_MAX_PATH+1];
  SCopy(szFilename,szFoldername,_MAX_PATH);
  MakeTempFilename(szFoldername);
  if (!CreateDirectory(szFoldername,NULL)) { hGroup.Close(); return FALSE; }
  
  // Extract files to folder
	if (!hGroup.Extract("*.*",szFoldername)) { hGroup.Close(); return FALSE; }

	// Close group
  hGroup.Close(); 

  // Delete group file
	if (!EraseItem(szFilename)) return FALSE;

  // Rename target directory
  if (!RenameFile(szFoldername,szFilename)) return FALSE;

	// Success
  return TRUE;
  }

BOOL C4Group_ExplodeDirectory(const char *szFilename)
	{
  // Ignore
	if (SIsModule(C4Group_Ignore,GetFilename(szFilename))) return TRUE;

	// Unpack this directory
	if (!C4Group_UnpackDirectory(szFilename)) return FALSE;

	// Explode all children
  char szContents[_MAX_PATH+1];
  SCopy(szFilename,szContents); SAppend("\\*.*",szContents);
  ForEachFile(szContents,_A_ALL,C4Group_ExplodeDirectory);

	// Success
	return TRUE;
	}

void MemScramble(BYTE *bypBuffer, int iSize)
	{
	int cnt; BYTE temp;
	// XOR deface
	for (cnt=0; cnt<iSize; cnt++)
		bypBuffer[cnt] ^= 237;
	// BYTE swap
	for (cnt=0; cnt+2<iSize; cnt+=3)
		{
		temp = bypBuffer[cnt];
		bypBuffer[cnt] = bypBuffer[cnt+2];
		bypBuffer[cnt+2] = temp;
		}
	}

//------------------------- Portable on-disk structures ---------------------------------
/* port: The file format is the memory image of the VC6 structs (32 bit, little
   endian, natural alignment). The in-memory structs may differ (64 bit time_t,
   padding), so header and entry cores are (de)serialized field by field. */

const int C4GroupHeaderDiskSize = 204, C4GroupEntryCoreDiskSize = 316;

static int32_t DiskGetI32(const BYTE *p)
	{ return (int32_t)((uint32_t)p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24); }

static void DiskPutI32(BYTE *p, int32_t v)
	{ p[0]=(BYTE)v; p[1]=(BYTE)((uint32_t)v>>8); p[2]=(BYTE)((uint32_t)v>>16); p[3]=(BYTE)((uint32_t)v>>24); }

static void DiskGetStr(const BYTE *p, char *szTarget, int iMax) // iMax: bytes incl. terminator
	{ memcpy(szTarget,p,iMax); szTarget[iMax-1]=0; }

static void HeaderFromDisk(C4GroupHeader &Head, const BYTE *p)
	{
	DiskGetStr(p+0,Head.id,24+1);
	Head.Ver1=DiskGetI32(p+28); Head.Ver2=DiskGetI32(p+32); Head.Entries=DiskGetI32(p+36);
	DiskGetStr(p+40,Head.Maker,C4GroupMaxMaker+1);
	DiskGetStr(p+71,Head.Password,C4GroupMaxPassword+1);
	Head.Creation=DiskGetI32(p+104); Head.Original=DiskGetI32(p+108);
	memcpy(Head.fbuf,p+112,sizeof(Head.fbuf));
	}

static void HeaderToDisk(const C4GroupHeader &Head, BYTE *p)
	{
	memset(p,0,C4GroupHeaderDiskSize);
	memcpy(p+0,Head.id,24+1);
	DiskPutI32(p+28,Head.Ver1); DiskPutI32(p+32,Head.Ver2); DiskPutI32(p+36,Head.Entries);
	memcpy(p+40,Head.Maker,C4GroupMaxMaker+1);
	memcpy(p+71,Head.Password,C4GroupMaxPassword+1);
	DiskPutI32(p+104,Head.Creation); DiskPutI32(p+108,Head.Original);
	memcpy(p+112,Head.fbuf,sizeof(Head.fbuf));
	}

static void CoreFromDisk(C4GroupEntryCore &Core, const BYTE *p)
	{
	memset(&Core,0,sizeof Core);
	DiskGetStr(p+0,Core.FileName,_MAX_FNAME+1);
	Core.Packed=DiskGetI32(p+260); Core.ChildGroup=DiskGetI32(p+264);
	Core.Size=DiskGetI32(p+268); Core.EntrySize=DiskGetI32(p+272); Core.Offset=DiskGetI32(p+276);
	Core.Time=(time_t)DiskGetI32(p+280);
	memcpy(Core.fbuf,p+284,sizeof(Core.fbuf));
	}

static void CoreToDisk(const C4GroupEntryCore &Core, BYTE *p)
	{
	memset(p,0,C4GroupEntryCoreDiskSize);
	memcpy(p+0,Core.FileName,_MAX_FNAME+1);
	DiskPutI32(p+260,Core.Packed); DiskPutI32(p+264,Core.ChildGroup);
	DiskPutI32(p+268,Core.Size); DiskPutI32(p+272,Core.EntrySize); DiskPutI32(p+276,Core.Offset);
	DiskPutI32(p+280,(int32_t)Core.Time);
	memcpy(p+284,Core.fbuf,sizeof(Core.fbuf));
	}

//------------------------------- Bitmap Helper -------------------------------------------

/* port: DeleteBitmap/ReadDDB/ReadDDBSection/LoadIcon (Win32 HBITMAP/HICON) removed;
   the SDL3 renderer loads bitmaps through its own surface code (C4Def.cpp callers). */

//---------------------------------- C4Group ---------------------------------------------

C4GroupHeader::C4GroupHeader()
	{
	ZeroMem(this,sizeof(C4GroupHeader) /* port */);
	}

void C4GroupHeader::Init()
  {
  SCopy(C4GroupFileID,id);
  Ver1=C4GroupFileVer1; Ver2=C4GroupFileVer2;
  Entries=0;
  SCopy("New C4Group",Maker,C4GroupMaxMaker);
  Password[0]=0;
  }

C4GroupEntry::C4GroupEntry()
  {
  ZeroMem(this,sizeof(C4GroupEntry) /* port */);
  }

C4GroupEntry::~C4GroupEntry()
  {
	if (HoldBuffer)
		if (bpMemBuf)
			delete [] bpMemBuf;
  }

void C4GroupEntry::Set(_finddata_t &Fdt, const char *szPath)
  {
  ZeroMem(this,sizeof(C4GroupEntry) /* port */);
  SCopy(Fdt.name,FileName,_MAX_FNAME);
  Size=Fdt.size;
  Time=Fdt.time_create;
  SCopy(szPath,DiskPath); AppendBackslash(DiskPath); SAppend(FileName,DiskPath);
  Status=C4GRES_OnDisk;
	Packed=FALSE; 
	ChildGroup=FALSE; //FileGroupCheck(DiskPath);
	// Notice folder entries are not checked for ChildGroup status.
	// This would cause extreme performance loss and be good for
	// use in entry list display only.
  }

C4Group::C4Group()
  {
  Init();
  StdOutput=FALSE;
	fnProcessCallback=NULL;
	MadeOriginal=FALSE;
  }

void C4Group::Init()
  {
  // General
  Status=GRPF_Inactive;
  FileName[0]=0;
  // Child status
  Mother=NULL;
  ExclusiveChild=FALSE;
  // File only
  FilePtr=0;
  EntryOffset=0;
  Modified=FALSE;
  Head.Init();  
  FirstEntry=NULL;
  SearchPtr=NULL;
  // Folder only
  hFdt=-1;
  // Error status
  SCopy("No Error",ErrorString,C4GroupMaxError);
  }

C4Group::~C4Group()
  {
  Clear();
  }

BOOL C4Group::Error(const char *szStatus)
  {
  SCopy(szStatus,ErrorString,C4GroupMaxError);
  return FALSE;
  }

const char *C4Group::GetError()
  {
  return ErrorString;
  }

void C4Group::SetStdOutput(BOOL fStatus)
  {
  StdOutput=fStatus;
  }

BOOL C4Group::Open(const char *szGroupName, BOOL fCreate)
  {  
  if (!szGroupName) return Error("Open: Null filename");
  if (!szGroupName[0]) return Error("Open: Empty filename");

  /* port: internal paths use '\\'; accept native '/' paths (group names are copied, nested
     entry names inside groups are always '\\'-separated) */
  char szGroupNameBuf[_MAX_PATH+1];
  SCopy(szGroupName,szGroupNameBuf,_MAX_PATH);
  PortInternalPath(szGroupNameBuf);
  szGroupName=szGroupNameBuf;

  // Real reference
  if (FileExists(szGroupName))
    {    
    // Init
    Init();
    // Open group or folder
    return OpenReal(szGroupName);
    }
 
  // If requested, try creating a new group file 
  if (fCreate)
    {
    CStdFile temp;
    if (temp.Create(szGroupName,FALSE))
      {
      // Temporary file has been created
      temp.Close();
      // Init 
      Init();
      Status=GRPF_File;
      SCopy(szGroupName,FileName,_MAX_PATH);
      return TRUE;
      }
    }    

  // While not a real reference (child group), trace back to mother group or folder.
  // Open mother and child in exclusive mode. 
  char szRealGroup[_MAX_PATH];
  SCopy(szGroupName,szRealGroup,_MAX_PATH);
  do
    { if (!TruncatePath(szRealGroup)) return Error("Open: File not found"); }
  while (!FileExists(szRealGroup));
  
  // Open mother and child in exclusive mode
  C4Group *pMother;
	if (!(pMother=new C4Group)) 
		return Error("Open: mem");
	pMother->SetStdOutput(StdOutput);
	if (!pMother->Open(szRealGroup)) 
		{ delete pMother; /* port: leak */ Clear(); return Error("Open: Cannot open mother"); }
	if (!OpenAsChild(pMother,szGroupName+SLen(szRealGroup)+1,TRUE))
		{ Clear(); return Error("Open:: Cannot open as child"); }
  
	// Success
	return true;

  }

BOOL C4Group::OpenReal(const char *szFilename)
  {
  // Get original filename
  if (!szFilename) return FALSE;
  SCopy(szFilename,FileName,_MAX_PATH);
  struct _finddata_t fdt; intptr_t shnd;
  if ((shnd=_findfirst((char*)szFilename,&fdt))<0) return FALSE;
  _findclose(shnd);
  SCopy(GetFilename(fdt.name),GetFilename(FileName),_MAX_PATH);

  // Folder
  if (FileAttributes(FileName) & _A_SUBDIR)
    {
		// Ignore
		if (SIsModule(C4Group_Ignore,GetFilename(szFilename))) 
			return FALSE;
		// OpenReal: Simply set status and return
    Status=GRPF_Folder;
		SCopy("Open directory",Head.Maker,C4GroupMaxMaker);
    ResetSearch();
		// Success
    return TRUE; 
    }

  // File: Try reading header and entries
  if (OpenRealGrpFile())
    {
    Status=GRPF_File;
    ResetSearch();
    return TRUE;
    }
  else 
    return FALSE;

  return Error("OpenReal: Not a valid group");
  }

BOOL C4Group::OpenRealGrpFile()
  {
  int cnt,file_entries;
  C4GroupEntryCore corebuf;

  // Open StdFile
  if (!StdFile.Open(FileName,TRUE)) return Error("OpenRealGrpFile: Cannot open standard file");

  // Read header
  BYTE bypHead[C4GroupHeaderDiskSize]; /* port: portable disk layout */
  if (!StdFile.Read(bypHead,sizeof bypHead)) return Error("OpenRealGrpFile: Error reading header");
	MemScramble(bypHead,sizeof bypHead);
	HeaderFromDisk(Head,bypHead);
  EntryOffset+=C4GroupHeaderDiskSize;
  
  // Check Header
  if (!SEqual(Head.id,C4GroupFileID)
   || (Head.Ver1!=C4GroupFileVer1) || (Head.Ver2>C4GroupFileVer2))
     return Error("OpenRealGrpFile: Invalid header");
  
  // Read Entries
	file_entries=Head.Entries;
	Head.Entries=0; // Reset, will be recounted by AddEntry
	int64_t iTotalSize=0; // Sum of all entry sizes must fit an int
  for (cnt=0; cnt<file_entries; cnt++)
    {
    BYTE bypCore[C4GroupEntryCoreDiskSize]; /* port */
    if (!StdFile.Read(bypCore,sizeof bypCore)) return Error("OpenRealGrpFile: Error reading entries");
    CoreFromDisk(corebuf,bypCore);
    EntryOffset+=C4GroupEntryCoreDiskSize;
    if (corebuf.Size<0 || (iTotalSize+=corebuf.Size)>0x7fffff00) return Error("OpenRealGrpFile: Invalid entry size");
    if (!AddEntry(C4GRES_InGroup,corebuf.ChildGroup,
                  corebuf.FileName,corebuf.Size,corebuf.Time))
      return Error("OpenRealGrpFile: Cannot add entry");
    }

  return TRUE;
  }

BOOL C4Group::AddEntry(int status, BOOL childgroup,
                       const char *fname, long size, time_t time,
                       const char *entryname,
                       BYTE *membuf, BOOL fDeleteOnDisk, 
											 BOOL fHoldBuffer)
  {
  
  // Folder: add file to folder immediately
  if (Status==GRPF_Folder)
    {

		// Close open StdFile
		StdFile.Close();

    // Get path to target folder file
    char tfname[_MAX_PATH];
    SCopy(FileName,tfname); 
    AppendBackslash(tfname);
    if (entryname) SAppend(entryname,tfname);
    else SAppend(GetFilename(fname),tfname);

    switch (status)
      {
      
      case C4GRES_OnDisk: // Copy/move file to folder
        return ( CopyItem(fname,tfname) && (!fDeleteOnDisk || EraseItem(fname)) );
      
			case C4GRES_InMemory: // Save buffer to file in folder
        CStdFile hFile;
        BOOL fOkay=FALSE; /* port: was not set if Create failed */
        if (hFile.Create(tfname,childgroup))
          fOkay = hFile.Write(membuf,size);
        if (!hFile.Close()) fOkay=FALSE; /* port */

				if (fHoldBuffer && fOkay) delete [] membuf; /* port: on failure the caller deletes it (was deleted twice) */

        return fOkay;
      
      // InGrp & Deleted ignored
      }

    return Error("Add to folder: Invalid request");
    }


  // Group file: add to virtual entry list

  /* port: names from a (damaged or foreign) group file must be plain file names */
  if (status==C4GRES_InGroup)
    {
    const char *szPlain=GetFilename(fname);
    if (!szPlain[0] || SEqual(szPlain,".") || SEqual(szPlain,"..") || SCharCount('*',szPlain) || SCharCount('?',szPlain))
      return Error("AddEntry: Invalid entry name");
    }

  C4GroupEntry *nentry,*lentry,*centry;

  // Delete existing entries of same name
  centry=GetEntry(GetFilename(entryname ? entryname : fname));
  if (centry) { centry->Status=C4GRES_Deleted; Head.Entries--; }

  // Allocate memory for new entry
  if (!(nentry=new C4GroupEntry)) return FALSE; //...theoretically, delete Hold buffer here
  
  // Find end of list
  for (lentry=FirstEntry; lentry && lentry->Next; lentry=lentry->Next);
  
  // Init entry core data
  if (entryname) SCopy(entryname,nentry->FileName,_MAX_FNAME);
  else SCopy(GetFilename(fname),nentry->FileName,_MAX_FNAME);
  nentry->Size=size;
  nentry->Time=time;
  nentry->ChildGroup=childgroup;
  nentry->Offset=0; 
	nentry->DeleteOnDisk=fDeleteOnDisk;
	nentry->HoldBuffer=fHoldBuffer;
  if (lentry) nentry->Offset=lentry->Offset+lentry->Size;
  
  // Init list entry data
  SCopy(fname,nentry->DiskPath,_MAX_PATH);
  nentry->Status=status;
  nentry->bpMemBuf=membuf;
  nentry->Next=NULL;
  
  // Append entry to list
  if (lentry) lentry->Next=nentry;
  else FirstEntry=nentry;
  
  // Increase virtual file count of group
  Head.Entries++;

  return TRUE;
  }

C4GroupEntry* C4Group::GetEntry(const char *szName)
  {
  if (Status==GRPF_Folder) return NULL;
  C4GroupEntry *centry;
  for (centry=FirstEntry; centry; centry=centry->Next)
    if (centry->Status!=C4GRES_Deleted)
      if (WildcardMatch(szName,centry->FileName))
        return centry;
  return NULL;
  }

BOOL C4Group::Close()
  {
  C4GroupEntry *centry;
  C4GroupEntryCore *save_core;
  BOOL fRewrite=FALSE;
  int cscore;
  char szTempFileName[_MAX_PATH+1],szGrpFileName[_MAX_PATH+1];

  if (Status==GRPF_Inactive) return FALSE;

  // Folder: just close
  if (Status==GRPF_Folder)
    { CloseExclusiveMother(); Clear(); return TRUE; }

  // Rewrite check
  for (centry=FirstEntry; centry; centry=centry->Next)
    if (centry->Status!=C4GRES_InGroup)
      fRewrite=TRUE;
  if (Modified) fRewrite=TRUE;
  if (Head.Entries==0) fRewrite=TRUE;

  // No rewrite: just close
  if (!fRewrite)
    { CloseExclusiveMother(); Clear(); return TRUE; }

  if (StdOutput) printf("Writing group file...\n");

	// Set new version
	Head.Ver1=C4GroupFileVer1;
	Head.Ver2=C4GroupFileVer2;

	// Creation stamp
	Head.Creation = time(NULL);

	// Lose original on any save unless made in this session
	if (!MadeOriginal) Head.Original=0;

	// Automatic maker
	if (C4Group_Maker[0]) SCopy(C4Group_Maker,Head.Maker);

	// Automatic sort
	SortByList(C4Group_SortList);

  // Create temporary core list with new actual offsets to be saved
  // Recount the live entries (a damaged group may have made the stored count wrong)
  Head.Entries=0;
  for (centry=FirstEntry; centry; centry=centry->Next)
    if (centry->Status!=C4GRES_Deleted) Head.Entries++;
  save_core = new C4GroupEntryCore [Head.Entries];
  cscore=0;
  for (centry=FirstEntry; centry; centry=centry->Next)
    if (centry->Status!=C4GRES_Deleted)
      {
      save_core[cscore]=(C4GroupEntryCore)*centry;
      // Make actual offset
      save_core[cscore].Offset=0;
      if (cscore>0) save_core[cscore].Offset=save_core[cscore-1].Offset+save_core[cscore-1].Size;
      cscore++;
      }

  // Create target temp file (in working directory!)
  SCopy(FileName,szGrpFileName);
  SCopy(GetFilename(FileName),szTempFileName);
  MakeTempFilename(szTempFileName);
  // (Temp file must not have the same name as the group.)
  if (SEqual(szTempFileName,szGrpFileName))
    {
    SAppend(".tmp",szTempFileName); // Add a second temp extension
    MakeTempFilename(szTempFileName);
    }
  
	// Create the new (temp) group file
  CStdFile tfile;
  if (!tfile.Create(szTempFileName,TRUE))
    { CloseExclusiveMother(); Clear(); delete [] save_core; return Error("Close: ..."); }
    
  // Save header and core list
	/* port: portable disk layout */
	BYTE bypHead[C4GroupHeaderDiskSize];
	HeaderToDisk(Head,bypHead);
	MemScramble(bypHead,sizeof bypHead);
	BYTE *bypCores = new BYTE [Head.Entries*C4GroupEntryCoreDiskSize+1];
	for (int iCore=0; iCore<Head.Entries; iCore++)
		CoreToDisk(save_core[iCore],bypCores+iCore*C4GroupEntryCoreDiskSize);
  if (!tfile.Write(bypHead,sizeof bypHead)
   || !tfile.Write(bypCores,Head.Entries*C4GroupEntryCoreDiskSize))
    { CloseExclusiveMother(); Clear(); tfile.Close(); EraseFile(szTempFileName); delete [] save_core; delete [] bypCores; return Error("Close: ..."); }
  delete [] save_core; delete [] bypCores;

  // Save Entries to temp file
	int iTotalSize=0,iSizeDone=0; 
	for (centry=FirstEntry; centry; centry=centry->Next) iTotalSize+=centry->Size;
  for (centry=FirstEntry; centry; centry=centry->Next)
    if (AppendEntry2StdFile(centry,tfile))
			{ iSizeDone+=centry->Size; if (iTotalSize && fnProcessCallback) fnProcessCallback(centry->FileName,(int)((int64_t)100*iSizeDone/iTotalSize)); }
		else
      { CloseExclusiveMother(); Clear(); tfile.Close(); EraseFile(szTempFileName); return FALSE; }
  /* port: the last block is written here (disk full): keep the old group file then */
  if (!tfile.Close())
    { CloseExclusiveMother(); Clear(); EraseFile(szTempFileName); return Error("Close: Cannot write group file"); }

  // Child: move temp file to mother
	if (Mother)
		{
		if (!Mother->Move(szTempFileName,GetFilename(FileName)))
			{ CloseExclusiveMother(); Clear(); EraseFile(szTempFileName); return Error("Close: Cannot move rewritten child temp file to mother"); }
	  StdFile.Close();
		/* port: report it if the mother could not be saved */
		BOOL fSaved=TRUE;
		if (ExclusiveChild) { fSaved=Mother->Close(); delete Mother; Mother=NULL; }
		Clear(); 
		if (!fSaved) { EraseFile(szTempFileName); return Error("Close: Cannot save mother"); }
		return TRUE; 
		}

	// Clear (close file)
  Clear();

  // Delete old group file, rename new file
	_chmod(szGrpFileName,200);
  if (FileExists(szGrpFileName))
    if (!EraseFile(szGrpFileName))
      return Error("Close: Cannot erase temp file");
  if (!RenameFile(szTempFileName,szGrpFileName)) return Error("Close: Cannot rename group file");

  return TRUE;
  }

void C4Group::Clear()
  {
  // Delete entries  
  C4GroupEntry *next;
  while (FirstEntry)
    {
    next=FirstEntry->Next;
    delete FirstEntry;
    FirstEntry=next;
    }
  // Close std file
  StdFile.Close();
  // Delete mother
  if (Mother && ExclusiveChild)
    {
    delete Mother;
    Mother=NULL;
    }
  // Release fdt search
  if (hFdt>-1) _findclose(hFdt);
  // Reset
  Init();
  }

BOOL C4Group::AppendEntry2StdFile(C4GroupEntry *centry, CStdFile &hTarget)
  {
  CStdFile hSource;
  long csize;
  BYTE fbuf;

  switch (centry->Status)
    {

    case C4GRES_InGroup: // Copy from group to std file
      if (!SetFilePtr(centry->Offset)) 
        return Error("AE2S: Cannot set file pointer");
      for (csize=centry->Size; csize>0; csize--)
				{
        if (!Read(&fbuf,1))
					return Error("AE2S: Cannot read entry from group file");
				if (!hTarget.Write(&fbuf,1))
          return Error("AE2S: Cannot write to target file");
				}
      break;
    
    case C4GRES_OnDisk: // Copy/move from disk item to std file
      char szFileSource[_MAX_PATH+1];
      SCopy(centry->DiskPath,szFileSource);
    
      // Disk item is a directory
      if (FileAttributes(centry->DiskPath) & _A_SUBDIR)
        return Error("AE2S: Cannot add directory to group file");
        /*{
        if (StdOutput) printf("Adding directory %s to group file...\n",centry->FileName);
        // Temporary file name
        MakeTempFilename(szFileSource);
        // Create temporary copy of directory
        if (!CopyItem(centry->DiskPath,szFileSource)) return Error("Cannot create temporary directory");
        // Convert directory to temporary group file
        if (!Folder2Group(szFileSource)) return Error("Cannot convert directory to group file");
        }*/

      // Append disk source to target file
      if (!hSource.Open(szFileSource,centry->ChildGroup))
        return Error("AE2S: Cannot open on-disk file");
      for (csize=centry->Size; csize>0; csize--)
				{
        if (!hSource.Read(&fbuf,1))
          { hSource.Close(); return Error("AE2S: Cannot read on-disk file"); }
				if (!hTarget.Write(&fbuf,1))
          { hSource.Close(); return Error("AE2S: Cannot write to target file"); }
				}
      hSource.Close();

			// Erase disk source if requested
			if (centry->DeleteOnDisk)
				EraseItem(szFileSource);

      break;   
	  
    case C4GRES_InMemory: // Copy from mem to std file
      //if (StdOutput) printf("Saving InMem entry %d...\n",centry->Size);
      if (!centry->bpMemBuf) return Error("AE2S: no buffer");
      if (!hTarget.Write(centry->bpMemBuf,centry->Size)) return Error("AE2S: writing error");
      break;
	
    case C4GRES_Deleted: // Don't save
      break;
    
    default: // Unknown file status
      return Error("AE2S: Unknown file status");
    
    }

  return TRUE;
  }

void C4Group::ResetSearch()
  {
  switch (Status)
    {
    case GRPF_Folder:
      if (hFdt>-1) _findclose(hFdt);
      static char szSearchPath[_MAX_PATH+1];
      SCopy(FileName,szSearchPath); AppendBackslash(szSearchPath);
      SAppend("*.*",szSearchPath);
      SearchPtr=NULL;
      if ((hFdt=_findfirst(szSearchPath,&Fdt))>-1)
        {
        FolderSearchEntry.Set(Fdt,FileName);
        SearchPtr=&FolderSearchEntry;
        }
      break;
    case GRPF_File:
      SearchPtr=FirstEntry;
      break;
    }
  }

C4GroupEntry* C4Group::GetNextFolderEntry()
  {
  if (hFdt<0) return NULL;
  if (_findnext(hFdt,&Fdt)!=0) return NULL;
  FolderSearchEntry.Set(Fdt,FileName);
  return &FolderSearchEntry;
  }

C4GroupEntry* C4Group::SearchNextEntry(const char *szName) 
  {  
	// Search by group type
  C4GroupEntry *pEntry;  
  switch (Status)
    {
		// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
    case GRPF_File:
      for (pEntry=SearchPtr; pEntry; pEntry=pEntry->Next)
        if (pEntry->Status!=C4GRES_Deleted)
          if (WildcardMatch(szName,pEntry->FileName))
            {
            SearchPtr=pEntry->Next;
            return pEntry;
            }
      break;
		// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
    case GRPF_Folder:
      for (pEntry=SearchPtr; pEntry; pEntry=GetNextFolderEntry())
        if (WildcardMatch(szName,pEntry->FileName))
					if (!SIsModule(C4Group_Ignore,GetFilename(pEntry->FileName)))
            {
            LastFolderSearchEntry=(*pEntry);
            pEntry=&LastFolderSearchEntry;
            SearchPtr=GetNextFolderEntry();      
            return pEntry;
            }
      break;
		// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
    }
	// No entry found: reset search pointer
  SearchPtr=NULL;	
  return NULL;
  }

BOOL C4Group::SetFilePtr(int iOffset)
  {
  if (Status==GRPF_Folder) 
		return Error("SetFilePtr not implemented for Folders");

  // Rewind if necessary
  if (FilePtr>iOffset)
    if (!RewindFilePtr()) return FALSE;
    
  // Advance to target pointer
  if (FilePtr<iOffset)
    if (!AdvanceFilePtr(iOffset-FilePtr)) return FALSE;

  return TRUE;
  }

BOOL C4Group::Advance(int iOffset)
	{
	BYTE buf;
	for (iOffset; iOffset>0; iOffset--)
		if (!Read(&buf,1)) return FALSE;
	return TRUE;
	}

BOOL C4Group::Read(void *pBuffer, int iSize)
  {

  switch (Status)
    {
    case GRPF_File:
      // Child group: read from mother group
      if (Mother)
        {
        if (!Mother->Read(pBuffer,iSize))
          { RewindFilePtr(); return Error("Read:"); }
        }  
      // Regular group: read from standard file
      else
        {
        if (!StdFile.Read(pBuffer,iSize))
          { RewindFilePtr(); return Error("Read:"); }
        }
      FilePtr+=iSize;
      break;
    case GRPF_Folder:
      if (!StdFile.Read(pBuffer,iSize)) return Error("Read: Error reading from folder contents");
      break;
    }
    
  return TRUE;
  }

BOOL C4Group::AdvanceFilePtr(int iOffset, C4Group *pByChild)
  {
  // Child group file: pass command to mother
  if ((Status==GRPF_File) && Mother)
    {

		// Ensure mother file ptr for it may have been moved by foreign access to mother
		if (!Mother->EnsureChildFilePtr(this))
			return FALSE;

    if (!Mother->AdvanceFilePtr(iOffset,this)) 
			return FALSE;

    }
  // Regular group
  else if (Status==GRPF_File)
    {
    if (!StdFile.Advance(iOffset))
			return FALSE;								
    }
	// Open folder
	else
		{
    if (!StdFile.Advance(iOffset))
			return FALSE;								
		}
  
	// Advanced
  FilePtr+=iOffset;

  return TRUE;
  }

BOOL C4Group::RewindFilePtr()
  {

  // Child group file: pass command to mother
  if ((Status==GRPF_File) && Mother)
    {
    if (!Mother->SetFilePtr2Entry(FileName,this)) // Set to group file start
			return FALSE;
    if (!Mother->AdvanceFilePtr(EntryOffset,this)) // Advance data offset
			return FALSE;
    }
  // Regular group or open folder: rewind standard file 
  else
    {
    if (!StdFile.Rewind()) // Set to group file start
			return FALSE;
    if (!StdFile.Advance(EntryOffset)) // Advance data offset
			return FALSE;
    }

  FilePtr=0;    

  return TRUE;
  }

BOOL C4Group::View(const char *szFiles)
  {
  char oformat[100];
  C4GroupEntry *centry;
  int fcount=0,bcount=0; // Virtual counts
  int maxfnlen=0;
  
  if (!StdOutput) return FALSE;

  // Display list
  ResetSearch(); 
  while (centry=SearchNextEntry(szFiles))
    {
    fcount++;
    bcount+=centry->Size;
    maxfnlen=Max(maxfnlen,SLen(centry->FileName));
    }
  sprintf(oformat,"%%%ds %%7d Bytes %%02d.%%02d.%%02d %%02d:%%02d:%%02d%%s\n",maxfnlen);

	printf("Maker: %s  Creation: %i  %s\n\rVersion: %d.%d  Password: %s\n",
				 GetMaker(),
				 Head.Creation,
				 GetOriginal() ? "Original" : "",
				 Head.Ver1,Head.Ver2,
				 GetPassword()[0] ? GetPassword() : "None");
  ResetSearch(); 
  while (centry=SearchNextEntry(szFiles))
    {
    time_t tEntry = centry->Time; tm coretm = *localtime(&tEntry); /* port: Time is int32_t */
    printf(oformat, centry->FileName,
                    centry->Size,
                    coretm.tm_mday,coretm.tm_mon+1,coretm.tm_year%100,
                    coretm.tm_hour,coretm.tm_min,coretm.tm_sec,
                    centry->ChildGroup ? " (Group)" : "");
    }
  printf("%d Entries, %d Bytes\n",fcount,bcount);

  return TRUE;
  }

BOOL C4Group::Add(const char *szFiles)
  {
	BOOL fMove = FALSE;

  if (StdOutput) printf("%s...\n",fMove ? "Moving" : "Adding");

  // Add files & directories
  char szFileName[_MAX_PATH+1];
  int iFileCount = 0;
  BOOL fAdded = TRUE;
  long lAttrib = _A_ALL;
  struct _finddata_t fdt; intptr_t fdthnd;
  
	// Process segmented path & search wildcards
  for (int cseg=0; SCopySegment(szFiles,cseg,szFileName,';'); cseg++)
    if ((fdthnd=_findfirst( (char*) szFileName, &fdt))>=0)
      {
      do
        {
        if (fdt.attrib & lAttrib)
          {
					// Compose item path
          SCopy(szFiles,szFileName); SCopy(fdt.name,GetFilename(szFileName)); 
					// File count
          iFileCount++;
					// Process output & callback
          if (StdOutput) printf("%s\n",GetFilename(szFileName));
			    if (fnProcessCallback) fnProcessCallback(GetFilename(szFileName),0); // cbytes/tbytes
					// AddEntryOnDisk
          if (!AddEntryOnDisk(szFileName,NULL,fMove)) fAdded=FALSE; /* port: the packer erases its source */
          }
        }
      while (_findnext(fdthnd,&fdt)==0);
      _findclose(fdthnd);
      }

	if (StdOutput) printf("%d file(s) %s.\n",iFileCount,fMove ? "moved" : "added");
  
  return fAdded;  
  }

BOOL C4Group::Move(const char *szFiles)
  {
	BOOL fMove = TRUE;

  if (StdOutput) printf("%s...\n",fMove ? "Moving" : "Adding");

  // Add files & directories
  char szFileName[_MAX_PATH+1];
  int iFileCount = 0;
  BOOL fAdded = TRUE;
  long lAttrib = _A_ALL;
  struct _finddata_t fdt; intptr_t fdthnd;
  
	// Process segmented path & search wildcards
  for (int cseg=0; SCopySegment(szFiles,cseg,szFileName,';'); cseg++)
    if ((fdthnd=_findfirst( (char*) szFileName, &fdt))>=0)
      {
      do
        {
        if (fdt.attrib & lAttrib)
          {
					// Compose item path
          SCopy(szFiles,szFileName); SCopy(fdt.name,GetFilename(szFileName)); 
					// File count
          iFileCount++;
					// Process output & callback
          if (StdOutput) printf("%s\n",GetFilename(szFileName));
			    if (fnProcessCallback) fnProcessCallback(GetFilename(szFileName),0); // cbytes/tbytes
					// AddEntryOnDisk
          if (!AddEntryOnDisk(szFileName,NULL,fMove)) fAdded=FALSE; /* port: the packer erases its source */
          }
        }
      while (_findnext(fdthnd,&fdt)==0);
      _findclose(fdthnd);
      }

	if (StdOutput) printf("%d file(s) %s.\n",iFileCount,fMove ? "moved" : "added");
  
  return fAdded;  
  }

BOOL C4Group::AddEntryOnDisk(const char *szFilename, 
														 const char *szAddAs, 
														 BOOL fMove)
  { 

	// Do not process yourself
	if (ItemIdentical(szFilename,FileName)) return TRUE;

	// File is a directory: copy to temp path, pack, and add packed file
	if (FileAttributes(szFilename) & _A_SUBDIR)
		{
		// Ignore
		if (SIsModule(C4Group_Ignore,GetFilename(szFilename))) return TRUE;
		// Temp filename
		char szTempFilename[_MAX_PATH+1];
		if (C4Group_TempPath[0]) { SCopy(C4Group_TempPath,szTempFilename); SAppend(GetFilename(szFilename),szTempFilename); }
		else SCopy(szFilename,szTempFilename); 
		MakeTempFilename(szTempFilename);
		// Copy or move item to temp file (moved items might be killed if later process fails)
		if (fMove) { if (!MoveItem(szFilename,szTempFilename)) return Error("AddEntryOnDisk: Move failure"); }
		else { if (!CopyItem(szFilename,szTempFilename)) return Error("AddEntryOnDisk: Copy failure"); }
		// Pack temp file
		if (!C4Group_PackDirectory(szTempFilename)) return Error("AddEntryOnDisk: Pack directory failure");
		// Add temp file
		if (!szAddAs) szAddAs = GetFilename(szFilename);
		szFilename = szTempFilename;
		fMove = TRUE;
		}

	// Determine size
	BOOL fIsGroup = C4Group_IsGroup(szFilename);
	int iSize = fIsGroup ? UncompressedFileSize(szFilename) : FileSize(szFilename);

	// AddEntry
  return AddEntry(C4GRES_OnDisk,
                  fIsGroup,
                  szFilename,
                  iSize,
                  FileTime(szFilename),
                  szAddAs,
									NULL,
									fMove);

  }



BOOL C4Group::Add(const char *szFile, const char *szAddAs)
  {
	BOOL fMove = FALSE;

  if (StdOutput) printf("%s %s as %s...\n",fMove ? "Moving" : "Adding",GetFilename(szFile),szAddAs);

  return AddEntryOnDisk(szFile,szAddAs,fMove);
  }

BOOL C4Group::Move(const char *szFile, const char *szAddAs)
  {
	BOOL fMove = TRUE;

  if (StdOutput) printf("%s %s as %s...\n",fMove ? "Moving" : "Adding",GetFilename(szFile),szAddAs);

  return AddEntryOnDisk(szFile,szAddAs,fMove);
  }

BOOL C4Group::Delete(const char *szFiles)
  {
  int fcount;
  C4GroupEntry *tentry;
  
	// Segmented file specs
	if (SCharCount(';',szFiles))
		{
		BOOL success=TRUE;
		char filespec[_MAX_FNAME+1];
		for (int cseg=0; SCopySegment(szFiles,cseg,filespec,';',_MAX_FNAME); cseg++)
			if (!Delete(filespec)) 
				success=FALSE;
		return success;
		}

  // Delete all matching Entries
  ResetSearch(); fcount=0;
  while ((tentry=SearchNextEntry(szFiles)))
    {
    // StdOutput
    if (StdOutput) printf("%s\n",tentry->FileName);    
		if (!DeleteEntry(tentry->FileName)) 
			return Error("Delete: Could not delete entry");
		fcount++;
    }

  // StdOutput
  if (StdOutput) printf("%d file(s) deleted.\n",fcount);
  
  return TRUE;
  }

BOOL C4Group::DeleteEntry(const char *szFilename)
  {
  switch (Status)
    {
    case GRPF_File:
			// Get entry
			C4GroupEntry *pEntry;
			if (!(pEntry=GetEntry(szFilename))) return FALSE;
  		// Delete moved source files
			if (pEntry->Status==C4GRES_OnDisk)
				if (pEntry->DeleteOnDisk)
					EraseItem(pEntry->DiskPath);
			// (moved buffers are deleted by ~C4GroupEntry)
      // Delete status and update virtual file count
      pEntry->Status=C4GRES_Deleted;
      Head.Entries--;
      break;
    case GRPF_Folder:
			StdFile.Close();
			char szPath[_MAX_PATH+1];
			sprintf(szPath,"%s\\%s",FileName,szFilename);
      if (!EraseItem(szPath)) return FALSE;
      break;
    }
  return TRUE;
  }

BOOL C4Group::Rename(const char *szFile, const char *szNewName)
  {
  
  if (StdOutput) printf("Renaming %s to %s...\n",szFile,szNewName);
  
  switch (Status)
    {
    case GRPF_File:
      // Get entry
			C4GroupEntry *pEntry;
      if (!(pEntry=GetEntry(szFile))) return Error("Rename: File not found");
      // Check double name
      if (GetEntry(szNewName)) return Error("Rename: File exists already");
      // Rename
      SCopy(szNewName,pEntry->FileName,_MAX_FNAME);
      Modified=TRUE;
      break;
    case GRPF_Folder:
			StdFile.Close();
      char path[_MAX_PATH+1]; SCopy(FileName,path);
      AppendBackslash(path); SAppend(szFile,path);
      char path2[_MAX_PATH+1]; SCopy(FileName,path2);
      AppendBackslash(path2); SAppend(szNewName,path2);
      if (!RenameFile(path,path2)) return Error("Rename: Failure");
      break;
    }

  return TRUE;
  }

BOOL C4Group::Extract(const char *szFiles, const char *szExtractTo)
  {

  // StdOutput
  if (StdOutput)
    {
    printf("Extracting");
    if (szExtractTo) printf(" to %s",szExtractTo);
    printf("...\n");
    }

  int fcount=0;
	int cbytes,tbytes;
  C4GroupEntry *tentry;

	cbytes=0; tbytes=EntrySize();

  // Search all entries
  ResetSearch(); 
  while (tentry=SearchNextEntry(szFiles))
    {
		// Process data & output
    if (StdOutput) printf("%s\n",tentry->FileName);
		cbytes+=tentry->Size;
    if (fnProcessCallback)
			fnProcessCallback(tentry->FileName,(int)((int64_t)100*cbytes/Max(tbytes,1)));

		// Extract
		if (!ExtractEntry(tentry->FileName,szExtractTo))
			return Error("Extract: Could not extract entry");
    
    fcount++;
    }
  
  if (StdOutput) printf("%d file(s) extracted.\n",fcount);
  
  return TRUE;  
  }

BOOL C4Group::ExtractEntry(const char *szFilename, const char *szExtractTo)
	{
  CStdFile tfile;
	CStdFile hDummy; 
  char szTempFName[_MAX_PATH+1],szTargetFName[_MAX_PATH+1];

  // Target file name
  if (szExtractTo)
    { 
    SCopy(szExtractTo,szTargetFName);
    if (FileAttributes(szTargetFName) & _A_SUBDIR)
      {
      AppendBackslash(szTargetFName); 
      SAppend(szFilename,szTargetFName);
      }
    }
  else
    SCopy(szFilename,szTargetFName);

	// Extract
  switch (Status)
    {
    case GRPF_File: // Copy entry to target
			// Get entry
			C4GroupEntry *pEntry;
			if (!(pEntry=GetEntry(szFilename))) return FALSE;
			// Create dummy file to reserve target file name
			hDummy.Save(szTargetFName,(BYTE*)"Dummy",5);
      // Make temp target file name
      SCopy(szTargetFName,szTempFName);
      MakeTempFilename(szTempFName);
      // Create temp target file
      if (!tfile.Create(szTempFName,pEntry->ChildGroup)) 
				return Error("Extract: Cannot create target file");
      // Write entry file to temp target file
      if (!AppendEntry2StdFile(pEntry,tfile))
        { 
				// Failure: close and erase temp target file
				tfile.Close(); 
				EraseItem(szTempFName);
				// Also erase reservation target file
				EraseItem(szTargetFName);
				// Failure
				return FALSE;
				}
      // Close target file
      tfile.Close();
      // Make temp file to original file
      if (FileExists(szTargetFName)) 
				if (!EraseFile(szTargetFName)) 
					return Error("Extract: Cannot erase temporary file");
      if (!RenameFile(szTempFName,szTargetFName)) return Error("Extract: Cannot rename temporary file");
      // Set output file time
      struct utimbuf tftime; /* port: _utimbuf/_utime -> POSIX */
      char szNativeTarget[_MAX_PATH+1];
      tftime.actime=pEntry->Time;
      tftime.modtime=pEntry->Time;
      utime(PortPath(szTargetFName,szNativeTarget),&tftime);
      break;
    case GRPF_Folder: // Copy item from folder to target
			char szPath[_MAX_PATH+1];
			sprintf(szPath,"%s\\%s",FileName,szFilename);
      if (!CopyItem(szPath,szTargetFName)) return Error("ExtractEntry: Cannot copy item");
      break;
    }

	return TRUE;
	}


BOOL C4Group::OpenAsChild(C4Group *pMother, 
			 const char *szEntryName, BOOL fExclusive)
  {

  if (!pMother) return Error("OpenAsChild: No mother specified");

  /* port: an exclusive mother belongs to the child from here on, also if this fails */
  if (SCharCount('*',szEntryName)) { if (fExclusive) delete pMother; return Error("OpenAsChild: No wildcards allowed"); }

  // Open nested child group check: If szEntryName is a reference to
  // a nested group, open the first mother, then open the child
  // in exclusive mode

  if (SCharCount('\\',szEntryName))
    {
    char mothername[_MAX_PATH+1];
    SCopyUntil(szEntryName,mothername,'\\',_MAX_PATH);
    
    C4Group *pMother2;
    if (!(pMother2=new C4Group)) return Error("OpenAsChild: mem");
    pMother2->SetStdOutput(StdOutput);
    if (!pMother2->OpenAsChild(pMother,mothername,fExclusive)) /* port: was TRUE, deleted a mother owned by the caller; leak */
      { delete pMother2; return Error("OpenAsChild: Cannot open mother"); }
    return OpenAsChild(pMother2,szEntryName+SLen(mothername)+1,TRUE);
    }

  // Init
  SCopy(szEntryName,FileName,_MAX_PATH);
  Mother=pMother;
  ExclusiveChild=fExclusive;

  // Folder: Simply set status and return
  char path[_MAX_PATH+1]; 
	SCopy( GetFullName(), path );
  if (FileAttributes(path) & _A_SUBDIR)
    {
    SCopy(path,FileName);
		SCopy("Open directory",Head.Maker,C4GroupMaxMaker);
    Status=GRPF_Folder;
    ResetSearch();
    return TRUE; 
    }

  // File
  Status=GRPF_File;

	// Get original entry name
	C4GroupEntry *centry;
	if (centry = Mother->GetEntry(FileName))
		SCopy(centry->FileName,FileName);

  // Access entry in mother group
  if (!Mother->AccessEntry(FileName))
    return Error("OpenAsChild: Entry not in mother group");
	
  // Read header
  BYTE bypHead[C4GroupHeaderDiskSize]; /* port: portable disk layout */
  if (!Mother->Read(bypHead,sizeof bypHead))
    return Error("OpenAsChild: Entry reading error");
	MemScramble(bypHead,sizeof bypHead);
	HeaderFromDisk(Head,bypHead);
  EntryOffset+=C4GroupHeaderDiskSize;
  
  // Check Header
  if (!SEqual(Head.id,C4GroupFileID)
   || (Head.Ver1!=C4GroupFileVer1) || (Head.Ver2>C4GroupFileVer2))
     return Error("OpenAsChild: Invalid Header");
  
  // Read Entries
  C4GroupEntryCore corebuf;
	int file_entries=Head.Entries;
	Head.Entries=0; // Reset, will be recounted by AddEntry
	int64_t iTotalSize=0; // Sum of all entry sizes must fit an int
  for (int cnt=0; cnt<file_entries; cnt++)
    {
    BYTE bypCore[C4GroupEntryCoreDiskSize]; /* port */
    if (!Mother->Read(bypCore,sizeof bypCore))
      return Error("OpenAsChild: Entry reading error");
    CoreFromDisk(corebuf,bypCore);
    EntryOffset+=C4GroupEntryCoreDiskSize;
    if (corebuf.Size<0 || (iTotalSize+=corebuf.Size)>0x7fffff00) return Error("OpenAsChild: Invalid entry size");
    if (!AddEntry(C4GRES_InGroup,corebuf.ChildGroup,
                  corebuf.FileName,corebuf.Size,corebuf.Time))
      return Error("OpenAsChild: Insufficient memory");
    }
    
  ResetSearch();

  return TRUE;
  }

BOOL C4Group::AccessEntry(const char *szWildCard,
                             int *iSize, char *sFileName,
														 BOOL *fChild)
  {
  char fname[_MAX_FNAME+1];
  if (!FindEntry(szWildCard,fname,iSize,fChild)) 
		return FALSE;
  if (!SetFilePtr2Entry(fname)) 
		return FALSE;
  if (sFileName) SCopy(fname,sFileName);
  return TRUE;
  }

BOOL C4Group::AccessNextEntry(const char *szWildCard,
                                 int *iSize, char *sFileName,
																 BOOL *fChild)
  {
  char fname[_MAX_FNAME+1];
  if (!FindNextEntry(szWildCard,fname,iSize,fChild)) return FALSE;
  if (!SetFilePtr2Entry(fname)) return FALSE;
  if (sFileName) SCopy(fname,sFileName);
  return TRUE;
  }

BOOL C4Group::SetFilePtr2Entry(const char *szName, C4Group *pByChild)
  {
  switch (Status)
    {
    
		case GRPF_File:
      C4GroupEntry *centry;
      if (!(centry=GetEntry(szName))) return FALSE;
      if (centry->Status!=C4GRES_InGroup) return FALSE;
      return SetFilePtr(centry->Offset);
    
		case GRPF_Folder:
      StdFile.Close();
      char path[_MAX_PATH+1]; SCopy(FileName,path);
      AppendBackslash(path); SAppend(szName,path);
			BOOL childgroup = C4Group_IsGroup(path);
      return StdFile.Open(path,childgroup);
    
		}
  return FALSE;
  }

BOOL C4Group::FindEntry(const char *szWildCard, char *sFileName, int *iSize, BOOL *fChild)
  {
  ResetSearch();
  return FindNextEntry(szWildCard,sFileName,iSize,fChild);
  }

BOOL C4Group::FindNextEntry(const char *szWildCard, 
														char *sFileName, 
														int *iSize,
														BOOL *fChild,
														BOOL fStartAtFilename)
  {
  C4GroupEntry *centry;
  if (!szWildCard) return FALSE;

	// Reset search to specified position
	if (fStartAtFilename)	FindEntry(sFileName);

  if (!(centry=SearchNextEntry(szWildCard))) return FALSE;
  if (sFileName) SCopy(centry->FileName,sFileName);
  if (iSize) *iSize=centry->Size;
	if (fChild) *fChild=centry->ChildGroup;
  return TRUE;
  }

BOOL C4Group::Add(const char *szName, void *pBuffer, int iSize, 
									BOOL fChild, BOOL fHoldBuffer)
  {
	return AddEntry(C4GRES_InMemory, fChild,
                  szName,iSize,time(NULL),
                  szName,
                  (BYTE*) pBuffer,
									FALSE,
									fHoldBuffer);
  }

/* port: SubReadDDB/ReadDDB/ReadDDBSection removed (Win32 HBITMAP), see note at DeleteBitmap */

const char* C4Group::GetName()
  {
  return FileName;
  }

int C4Group::EntryCount(const char *szWildCard) 
  {
  int fcount;
  C4GroupEntry *tentry;
  // All files if no wildcard
  if (!szWildCard) szWildCard="*.*";
  // Match wildcard
  ResetSearch(); fcount=0;
  while (tentry=SearchNextEntry(szWildCard)) fcount++;
  return fcount;
  }

int C4Group::EntrySize(const char *szWildCard) 
  {
  int fsize;
  C4GroupEntry *tentry;
  // All files if no wildcard
  if (!szWildCard) szWildCard="*.*";
  // Match wildcard
  ResetSearch(); fsize=0;
  while (tentry=SearchNextEntry(szWildCard)) 
		fsize+=tentry->Size;
  return fsize;
  }

int C4Group::EntryTime(const char *szFilename) 
  {
	int iTime = 0;
  switch (Status)
    {
    case GRPF_File:
			C4GroupEntry *pEntry; pEntry = GetEntry(szFilename);
			if (pEntry) iTime = pEntry->Time;
      break;
    case GRPF_Folder:
			char szPath[_MAX_PATH+1];
			sprintf(szPath,"%s\\%s",FileName,szFilename);
      iTime = FileTime(szPath);
      break;
    }
	return iTime;
  }

int C4Group::LoadEntry(const char *szEntryName, BYTE **lpbpBuf,
                       int *ipSize, int iAppendZeros)
  {
  int size;

  // Access entry, allocate buffer, read data
  (*lpbpBuf)=NULL; if (ipSize) *ipSize=0;
  if (!AccessEntry(szEntryName,&size)) return Error("LoadEntry: Not found");
  if (size<0 || iAppendZeros<0 || size>0x7fffffff-iAppendZeros) return Error("LoadEntry: Invalid size");
  if (! ((*lpbpBuf)=new BYTE [size+iAppendZeros]) ) return Error("LoadEntry: Insufficient memory");
  if (!Read(*lpbpBuf,size)) 
		{
		delete [] (*lpbpBuf); (*lpbpBuf)=NULL; /* port */
		return Error("LoadEntry: Reading error");
		}
  
	if (ipSize) *ipSize=size;
	
	if (iAppendZeros)
		ZeroMem( (*lpbpBuf)+size, iAppendZeros );

  return TRUE;
  }

void C4Group::SetMaker(const char *szMaker)
  {
	if (!SEqual(szMaker,Head.Maker)) Modified=TRUE;
  SCopy(szMaker,Head.Maker,C4GroupMaxMaker);
	}

void C4Group::SetPassword(const char *szPassword)
	{
	if (!SEqual(szPassword,Head.Password)) Modified=TRUE;
  SCopy(szPassword,Head.Password,C4GroupMaxPassword);
	}

const char* C4Group::GetMaker()
	{
	return Head.Maker;
	}

const char* C4Group::GetPassword()
	{
	return Head.Password;
	}

int C4Group::GetVersion()
	{
	return Head.Ver1*10+Head.Ver2;
	}

void C4Group::SetProcessCallback(BOOL (*fnCallback)(const char *, int))
	{
	fnProcessCallback = fnCallback;
	}

int SortRank(const char *szElement, const char *szSortList)
	{
	int cnt;
	char csegment[_MAX_FNAME+1];

	for (cnt=0; SCopySegment(szSortList,cnt,csegment,'|',_MAX_FNAME); cnt++)
		if (WildcardMatch(csegment,szElement))
			return (SCharCount('|',szSortList)+1)-cnt;

	return 0;
	}

BOOL C4Group::Sort(const char *szSortList)
	{
	BOOL fBubble;
	C4GroupEntry *centry,*prev,*next,*nextnext;

	if (!szSortList || !szSortList[0]) return FALSE;

  if (StdOutput) printf("Sorting...\n");

	do
		{
		fBubble=FALSE;

		for (prev=NULL,centry=FirstEntry; centry; prev=centry,centry=next)
			if (next=centry->Next)
				if ( SortRank(centry->FileName,szSortList)
						 < SortRank(next->FileName,szSortList) )
					{
					nextnext=next->Next;
					if (prev) prev->Next=next;
					else FirstEntry=next;
					next->Next=centry;
					centry->Next=nextnext;
					next=nextnext;
					
					fBubble=TRUE;
					Modified=TRUE;
					}

		}
	while (fBubble);

	return TRUE;
	}

C4Group* C4Group::GetMother()
	{
	return Mother;
	}

/* port: LoadIcon removed (Win32 HICON) */

int C4Group::GetStatus()
	{
	return Status;
	}

BOOL C4Group::CloseExclusiveMother()
	{
	if (Mother && ExclusiveChild) 
		{ 
		Mother->Close(); 
		delete Mother; 
		Mother=NULL; 
		return TRUE;
		}
	return FALSE;
	}

int C4Group::GetCreation()
	{
	return Head.Creation;
	}

BOOL C4Group::SortByList(const char **ppSortList, const char *szFilename)
	{
	// No sort list specified
	if (!ppSortList) return FALSE;
	// No group name specified, use own 
	if (!szFilename) szFilename = FileName;
	// Find matching filename entry in sort list
	const char **ppListEntry; /* port: VC6 for-scope leak */
	for (ppListEntry = ppSortList; *ppListEntry; ppListEntry+=2)
		if (WildcardMatch( *ppListEntry, szFilename ))
			break;
	// Sort by sort list entry
	if (*ppListEntry && *(ppListEntry+1))
		Sort(*(ppListEntry+1));
	// Success
	return TRUE;
	}

void C4Group::ProcessOut(const char *szMessage, int iProcess)
	{
  if (fnProcessCallback) fnProcessCallback(szMessage,iProcess);
  if (C4Group_ProcessCallback) C4Group_ProcessCallback(szMessage,iProcess);
	}

BOOL C4Group::EnsureChildFilePtr(C4Group *pChild)
	{

	// Group files assumed to be always valid (cannot ensure ptr for group childs currently...)
	if (Status == GRPF_File) return TRUE;

	// Open standard file is not the child file			...or StdFile ptr does not match pChild->FilePtr
	char szChildPath[_MAX_PATH+1]; sprintf(szChildPath,"%s\\%s",FileName,GetFilename(pChild->FileName));
	if ( !ItemIdentical( StdFile.Name, szChildPath ) )
		{
		// Reopen correct child stdfile
		if ( !SetFilePtr2Entry( GetFilename(pChild->FileName) ) )
			return FALSE;
		// Advance to child's old file ptr
		if ( !AdvanceFilePtr( pChild->FilePtr ) )
			return FALSE;
		}

	// Looks okay
	return TRUE;

	}

const char *C4Group::GetFullName()
	{
	static char szPath[_MAX_PATH+1];
	szPath[0]=0;

	for (C4Group *pGroup=this; pGroup; pGroup=pGroup->Mother)
		{
		if (szPath[0]) SInsert(szPath,"\\");
		SInsert(szPath,pGroup->FileName);
		
		if (pGroup->Status==GRPF_Folder) break; // Folder is assumed to have full path
		
		}

	return szPath;
	}

void C4Group::MakeOriginal(BOOL fOriginal)
	{
	Modified=TRUE;
	if (fOriginal) { Head.Original=1234567; MadeOriginal=TRUE; }
	else { Head.Original=0; MadeOriginal=FALSE; }
	}

BOOL C4Group::GetOriginal()
	{
	return (Head.Original==1234567);
	}

BOOL C4Group::Add(const char *szEntryname, C4Group &hSource)
	{
	BYTE *bpBuf; int iSize;
	// Load entry from source group to buffer
	if (!hSource.LoadEntry(szEntryname,&bpBuf,&iSize)) return FALSE;
	// Add entry (hold buffer)
	if (!Add(szEntryname,bpBuf,iSize,FALSE,TRUE))
		{ delete [] bpBuf; return FALSE; }
	// Success
	return TRUE;
	}
