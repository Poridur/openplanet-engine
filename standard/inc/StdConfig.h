/* Copyright (C) 1998-2000  Matthes Bender  RedWolf Design */

/* Auto-registering data structures */

const int CFG_MaxString	= 1024;

const int CFG_String		= 1,
					CFG_Integer		= 2,

					CFG_Company		= 10,
					CFG_Product		= 11,
					CFG_Section		= 12,
					CFG_End				= 0;

/* port: standard offsetof (the original null-pointer trick is undefined behaviour) */
#include <stddef.h>
#undef offsetof
#define offsetof(s,m)	((size_t)__builtin_offsetof(s,m)) /* also known to MSVC (2017 and later) */

class CStdConfigValue 
	{ 
	public:
    int Type;
		char *Name;
    size_t Offset; /* port: was int (offsetof) */
    intptr_t Default; /* port: was int (holds string pointers for CFG_String) */
  };

class CStdConfig  
	{
	public:
		CStdConfig();
		~CStdConfig();
	protected:
		void LoadDefault(CStdConfigValue *pCfgMap, void *vpData, const char *szOnlySection=NULL);
		BOOL Save(CStdConfigValue *pCfgMap, void *vpData);
		BOOL Load(CStdConfigValue *pCfgMap, void *vpData);
	};
