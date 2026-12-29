/* Copyright (C) 1998-2000  Matthes Bender  RedWolf Design */

/* Load bi-language strings from the resource string table */

#include <Platform.h>

#include <Standard.h>
#include <StdResStr.h>

/* port: the Win32 STRINGTABLE is replaced by a table generated from
   engine/res/engine.rc (port/scripts/gen_resstrings.py), sorted by id. */
struct PortResString { int id; const char *str; };
static const PortResString PortResStrings[] =
	{
#include "ResStrings.inc"
	};
static const int PortResStringCount = (int)(sizeof(PortResStrings)/sizeof(PortResStrings[0]));

static const char *FindResString(int id)
	{
	int lo=0, hi=PortResStringCount-1;
	while (lo<=hi)
		{
		int mid=(lo+hi)/2;
		if (PortResStrings[mid].id==id) return PortResStrings[mid].str;
		if (PortResStrings[mid].id<id) lo=mid+1; else hi=mid-1;
		}
	return NULL;
	}

/* port: mimics Win32 LoadString (returns length, 0 if missing) */
static int PortLoadString(int id, char *buf, int max)
	{
	const char *str=FindResString(id);
	if (!str) return 0;
	SCopy(str,buf,max);
	return SLen(buf);
	}

char ResourceString[500+1];
int ResourceStringExtension=0;
HINSTANCE ResourceInstance=NULL;
void (*ResourceStringUnscramble)(char*)=NULL;

void SetStringResource(HINSTANCE hResInst, BOOL fExtended)
  {
  ResourceInstance=hResInst;
	if (fExtended) ResourceStringExtension = 5000;
	else ResourceStringExtension = 0;
  }

void SetResourceStringUnscramble(void (*pResourceStringUnscramble)(char*))
	{
	ResourceStringUnscramble = pResourceStringUnscramble;
	}

char *LoadResStr(WORD id)
  {
  // Set empty string
  ResourceString[0]=0;
	// Load string (try to load extended string / second language)
  if (!PortLoadString(id+ResourceStringExtension,
									ResourceString,500))
		// Load normal string
		PortLoadString(id,
							 ResourceString,500);
	// String is scrambled
	if (ResourceString[0]=='\xA3') /* port: was '\xA3' typed as pound sign in cp1252 */
		// Unscrambled with external function if provided
		if (ResourceStringUnscramble)
			{
			ResourceStringUnscramble(ResourceString+1);
			return ResourceString+1;
			}
	// Return string
  return ResourceString;
  }
