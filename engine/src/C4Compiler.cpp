/* Copyright (C) 1998-2000  Matthes Bender  RedWolf Design */

/* Scan ini-type text component files to run-time data structures */

#include <C4Include.h>

#include <string> /* port */

const int MaxRefBuf	 = 100,
					MaxLineBuf = 4096;

/* port: see BoundedStr.h */
void PortAppendAlloc(char **ppBuf, const char *szText, int iRoom)
	{
	int iLen=SLen(*ppBuf), iAdd=SLen(szText);
	char *pNew = new char [iLen+iAdd+iRoom+1];
	SCopy(*ppBuf,pNew); SCopy(szText,pNew+iLen);
	delete [] *ppBuf; *ppBuf=pNew;
	}

BOOL C4Compiler::CompileLine(C4CompilerValue *pRefs, 
														 const char *szSection, 
														 const char *szLine, 
														 BYTE *pTarget, 
														 const char *szSecExt)
	{
	C4CompilerValue *cRef;
	char szRefName[MaxRefBuf+1];
  char szSegment[MaxRefBuf+1];
	int cnt;

	if (!pRefs || !szSection || !szLine || !pTarget) return FALSE;

	// No good value line
	if (!SCharCount('=',szLine)) return FALSE;
	// Get ref name
	SCopyUntil(szLine,szRefName,'=',MaxRefBuf);
	szLine = SAdvancePast(szLine,'=');

	// Find reference in correct section
	char csec[MaxRefBuf+1]; csec[0]=0;
	for (cRef=pRefs; cRef->Type!=C4CV_End; cRef++)
		{
		// New section
		if (cRef->Type==C4CV_Section)
			{
			sprintf(csec,cRef->Name,szSecExt);
			}
		// Value
		else
			{
			// Match section, match value 
			if (SEqual(szSection,csec))
				if (SEqual(szRefName,cRef->Name))	break;
			}
		}
	if (!cRef) return FALSE; // Reference not found

	// Convert and set referenced value
	pTarget += cRef->Offset;
	switch (cRef->Type)
		{

		case C4CV_String:
			SCopy( szLine, (char*)pTarget, cRef->Size );
			break;

		case C4CV_Id:
      for (cnt=0; (cnt<cRef->Size) && SCopySegment(szLine,cnt,szSegment,',',C4MaxName); cnt++)
        if (SEqual(szSegment,"NONE") || (SLen(szSegment)!=4))
          ((C4ID*)pTarget) [cnt] = C4ID_None;
        else
          ((C4ID*)pTarget) [cnt] = C4Id(szSegment); 
			break;

    case C4CV_Integer:
      for (cnt=0; (cnt<cRef->Size) && SCopySegment(szLine,cnt,szSegment,',',C4MaxName); cnt++)
        sscanf( szSegment, "%i", ((int*)pTarget) + cnt ); 
      break;

		case C4CV_NameList:
			((C4NameList*)pTarget)->Read(szLine,0);
			break;

		case C4CV_IdList:
			((C4IDList*)pTarget)->Read(szLine,0);
			break;

#ifdef C4ENGINE // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - 

		case C4CV_ObjectList:
			// Read string of enumerated pointers for post-compile
			((C4ObjectList*)pTarget)->ReadEnumerated(szLine);
			break;

#endif // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - 

		}

	return TRUE;
	}

BOOL C4Compiler::CompileStructure(C4CompilerValue *pRefs, 
																	const char *szSource, 
																	void *vpTarget,
																	const char *szSecExt)
	{
	char section[MaxRefBuf+1];
	const char *cpos;

	if (!pRefs || !szSource || !vpTarget) return FALSE;

	BYTE *pTarget = (BYTE*) vpTarget;

	section[0]=0;
	cpos=szSource;

	// Scan source text
	while (*cpos)
		{

		// Section
		if (*cpos=='[')
			{
			// Set current section name
			SCopyUntil(cpos+1,section,']',MaxRefBuf);
			// Advance to next line
			cpos=SAdvancePast(cpos,0x0A);
			}

		// Value
		else if (IsIdentifier(*cpos))
			{
			// Get value line
			/* port: lines of any length (contents lists with many objects were cut) */
			std::string valueline(cpos,SLenUntil(cpos,0x0D));
			// Compile line
			CompileLine(pRefs,section,valueline.c_str(),pTarget,szSecExt);
			// Advance to next line
			cpos=SAdvancePast(cpos,0x0A);
			}

		// No good line
		else
			{
			// Advance to next line
			cpos=SAdvancePast(cpos,0x0A);
			}

		}

	return TRUE;
	}


BOOL C4Compiler::DecompileStructure(C4CompilerValue *pRefs, 
																		void *vpData, 
																		void *vpDefault, 
																		char **ppOutput, 
																		int *ipSize,
																		const char *szSecExt)
	{
	char ostr[MaxLineBuf+1],ostr2[MaxLineBuf+1];
	char secname[MaxRefBuf+1]="[Unknown]"; BOOL secput=FALSE;
	int cnt;
	BOOL fDiff; int iDiff;
	BOOL fOwnBuffer=FALSE;
	
	if (!pRefs || !vpData || !vpDefault) return FALSE;
	
	BYTE *pData = (BYTE*) vpData;
	BYTE *pDefault = (BYTE*) vpDefault;

	/* port: no fixed buffer sizes: collect the text here. A buffer provided by the caller
	   (from new char[]) is extended, *ppOutput may point to another buffer afterwards. */
	std::string Out;
	if (*ppOutput) { Out = *ppOutput; delete [] *ppOutput; *ppOutput=NULL; }
	else fOwnBuffer=TRUE;

	// Create output text by processing all variable refs
	for (C4CompilerValue* cRef=pRefs; cRef->Type!=C4CV_End; cRef++)
		switch (cRef->Type)
			{

			case C4CV_Section:
				// Prepare section name
				secname[0]=0;
				if (!Out.empty()) SAppend(LineFeed,secname);
				sprintf(ostr,"[%s]",cRef->Name);
				sprintf(ostr2,ostr,szSecExt);
				SAppend(ostr2,secname);
				SAppend(LineFeed,secname);
				secput=FALSE;
				break;

			case C4CV_String:
				// Compare to default
				if (SEqual( (char*)(pData+cRef->Offset), (char*)(pDefault+cRef->Offset) )) break;
				// Section name check
				if (!secput) { Out+=secname; secput=TRUE; }
				// Append to output
				Out+=cRef->Name; Out+="=";
				Out+=(char*)(pData+cRef->Offset);
				Out+=LineFeed;
				break;

			case C4CV_Id:
				// Access data
				C4ID *idpData,*idpDefault; 
				idpData = (C4ID*) (pData+cRef->Offset);
				idpDefault = (C4ID*) (pDefault+cRef->Offset);
				// Compare to default
				fDiff = FALSE;
				for (cnt=0; cnt<cRef->Size; cnt++)
					if ( idpData[cnt] != idpDefault[cnt] ) 
						fDiff = TRUE;
				if (!fDiff) break;
				// Section name check
				if (!secput) { Out+=secname; secput=TRUE; }
				// Append to output
				Out+=cRef->Name; Out+="=";
				for (cnt=0; cnt<cRef->Size; cnt++)
					{
					if (cnt) Out+=",";
					GetC4IdText(idpData[cnt],ostr);
					Out+=ostr;
					}
				Out+=LineFeed;
				break;

			case C4CV_Integer:
				// Access data
				int *ipData,*ipDefault; 
				ipData = (int*) (pData+cRef->Offset);
				ipDefault = (int*) (pDefault+cRef->Offset);
				// Compare to default
				iDiff = 0;
				for (cnt=0; cnt<cRef->Size; cnt++)
					if ( ipData[cnt] != ipDefault[cnt] ) 
						iDiff = cnt+1;
				if (!iDiff) break;
				// Section name check
				if (!secput) { Out+=secname; secput=TRUE; }
				// Append to output
				Out+=cRef->Name; Out+="=";
				for (cnt=0; cnt<iDiff; cnt++)
					{
					if (cnt) Out+=",";
					sprintf(ostr,"%i",ipData[cnt]);
					Out+=ostr;
					}
				Out+=LineFeed;
				break;

			case C4CV_NameList:
				// Access data
				C4NameList *npData,*npDefault; 
				npData = (C4NameList*) (pData+cRef->Offset);
				npDefault = (C4NameList*) (pDefault+cRef->Offset);
				// Compare to default
				if ( *npData == *npDefault ) break;
				// Section name check
				if (!secput) { Out+=secname; secput=TRUE; }
				// Append to output
				Out+=cRef->Name; Out+="=";
				npData->Write(ostr);
				Out+=ostr;
				Out+=LineFeed;
				break;

			case C4CV_IdList:
				// Access data
				C4IDList *ilpData,*ilpDefault; 
				ilpData = (C4IDList*) (pData+cRef->Offset);
				ilpDefault = (C4IDList*) (pDefault+cRef->Offset);
				// Compare to default
				if ( *ilpData == *ilpDefault ) break;
				// Section name check
				if (!secput) { Out+=secname; secput=TRUE; }
				// Append to output
				Out+=cRef->Name; Out+="=";
				ilpData->Write(Out); /* port */
				Out+=LineFeed;
				break;

#ifdef C4ENGINE // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - 

			case C4CV_ObjectList:
				// Access data
				C4ObjectList *olpData; 
				olpData = (C4ObjectList*) (pData+cRef->Offset);
				// Check empty
				if (olpData->IsClear()) break;
				// Section name check
				if (!secput) { Out+=secname; secput=TRUE; }
				// Append to output
				Out+=cRef->Name; Out+="=";
				olpData->Write(Out); /* port: any number of objects */
				Out+=LineFeed;
				break;

#endif // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - 

			}

	// Self-allocated buffer: finish with eof
	if (fOwnBuffer)
		{
		Out+=EndOfFile;
		*ipSize = Out.size();
		}
	*ppOutput = new char [Out.size()+1]; SCopy(Out.c_str(),*ppOutput);

	return TRUE;
	}


	
	