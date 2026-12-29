/* Copyright (C) 1998-2000  Matthes Bender  RedWolf Design */

/* Functions mapped by C4Script */

#include <C4Include.h>
#include <PortMath.h> /* port: deterministic sin/cos/atan2 (network sync) */

//========================== Some Support Functions =======================================

char pscOSTR[500];

const int MaxFnStringParLen=500;
char FnStringParBuf[MaxFnStringParLen+1];
char FnStringFormatBuf[MaxFnStringParLen+1];

const char *FnStringPar(const char *szPar)
  {
  FnStringParBuf[0]=0;
  if (szPar) 
    if (szPar[0]=='"') SCopyUntil(szPar+1,FnStringParBuf,'"',MaxFnStringParLen);
    else SCopy(szPar,FnStringParBuf,MaxFnStringParLen);    
  return FnStringParBuf;
  }

const char *FnStringFormat(const char *szFormatPar, int iPar0=0, int iPar1=0, int iPar2=0, int iPar3=0, int iPar4=0, int iPar5=0, int iPar6=0, int iPar7=0, int iPar8=0, int iPar9=0)
	{
	char szFormat[MaxFnStringParLen+1];
	SCopy(FnStringPar(szFormatPar),szFormat);
	int iPar[C4ThreadMaxPar];
	iPar[0]=iPar0; iPar[1]=iPar1; iPar[2]=iPar2; iPar[3]=iPar3; iPar[4]=iPar4; 
	iPar[5]=iPar5; iPar[6]=iPar6; iPar[7]=iPar7; iPar[8]=iPar8; iPar[9]=iPar9; 

	FnStringFormatBuf[0]=0;
	const char *cpFormat = szFormat;
	const char *cpType;
	char szField[MaxFnStringParLen+1];
	int cPar=0;
	while (*cpFormat)
		{
		// Copy normal stuff
		while (*cpFormat && (*cpFormat!='%')) SAppendChar(*cpFormat++,FnStringFormatBuf);
		// Field
		if (*cpFormat=='%')
			{
			// Scan field type
			for (cpType=cpFormat+1; *cpType && (*cpType=='.' || Inside(*cpType,'0','9')); cpType++);
			// Copy field
			SCopy(cpFormat,szField,cpType-cpFormat+1);
			// Insert field by type
			switch (*cpType)
				{
				// Decimal
				case 'd':
					if (cPar<C4ThreadMaxPar) PortAppendf(FnStringFormatBuf,szField,iPar[cPar++]);
					cpFormat+=SLen(szField);
					break;
				// C4ID
				case 'i':
					if (cPar<C4ThreadMaxPar) SAppend(C4IdText(iPar[cPar++]),FnStringFormatBuf);
					cpFormat+=SLen(szField);
					break;
				// String
				case 's':
					if (cPar<C4ThreadMaxPar) PortAppendf(FnStringFormatBuf,szField,FnStringPar(C4ValueToStr(iPar[cPar++])) /* port: string handle */);
					cpFormat+=SLen(szField);
					break;
				// Undefined / Empty
				default:
					SAppendChar(*cpFormat++,FnStringFormatBuf);
					break;
				}
			}
		}

	return FnStringFormatBuf;
	}


BOOL CheckEnergyNeedChain(C4Object *pObj, C4ObjectList &rEnergyChainChecked)
	{

	if (!pObj) return FALSE;

	// No recursion, flag check
	if (rEnergyChainChecked.GetLink(pObj)) return FALSE;
	rEnergyChainChecked.Add(pObj);

	// This object needs energy
	if (pObj->Def->LineConnect & C4D_Power_Consumer)
		if (pObj->NeedEnergy)
			return TRUE;

	// Check all power line connected structures
  C4Object *cline; C4ObjectLink *clnk;
  for (clnk=Game.Objects.First; clnk && (cline=clnk->Obj); clnk=clnk->Next)
		if (cline->Status) if (cline->Def->id==C4ID_PowerLine)
			if (cline->Action.Target==pObj)
				if (CheckEnergyNeedChain(cline->Action.Target2,rEnergyChainChecked))
					return TRUE;

	return FALSE;
	}

#define BarrelFill Action.ComDir
#define MaxBarrelFill 200

C4Object *ObjectFindFillBarrel(C4Object *inobj, C4ID type)
	{
	C4ObjectLink *clnk; C4Object *cobj;
	// Look for same type barrel with space
	for (clnk=inobj->Contents.First; clnk && (cobj=clnk->Obj); clnk=clnk->Next)
	 if (cobj->Status)
		if (cobj->Def->id==type)
			if (cobj->BarrelFill<MaxBarrelFill)
				return cobj;
	// Look for empty barrel
	for (clnk=inobj->Contents.First; clnk && (cobj=clnk->Obj); clnk=clnk->Next)
		if (cobj->Def->id==C4Id("BARL"))
			return cobj;

	return NULL;
	}

DWORD StringBitEval(const char *str)
	{
	DWORD rval=0;
	for (int cpos=0; str && str[cpos]; cpos++)
		if ((str[cpos]!='_') && (str[cpos]!=' ')) 
			rval += 1u << (cpos & 31); /* port: shift count as on x86 */
	return rval;
	}

//=============================== C4Script Functions ====================================

C4Object *Fn_this(C4Thread *cthr)
  {
  return cthr->cObj;
  }

int Fn_return(C4Thread *cthr, int iReturnValue)
  {
  cthr->ReturnThread=TRUE;
  return iReturnValue;
  }

int Fn_goto(C4Thread *cthr, int iCounter)
  {
	Game.Script.Counter=iCounter;
  cthr->ReturnThread=TRUE;
  return iCounter;
  }

int Fn_if(C4Thread *cthr, int fCondition)
  {
	// Following statement expected to be adjacent
  cthr->NextStatementAdjacent=TRUE;
	// Condition true, continue with next statement
  if (fCondition) return TRUE;
	// Condition false, skip next statement
  cthr->SkipNextStatement=TRUE;
  return FALSE;
  }

int Fn_while(C4Thread *cthr, int fCondition)
	{
	// Following statement expected to be adjacent
  cthr->NextStatementAdjacent=TRUE;
	// Condition false, skip next statement
	if (!fCondition)
		{ cthr->SkipNextStatement=TRUE; return FALSE; }
	// Condition true, jump back to while statement at next statement separator
	cthr->JumpbackStatement=TRUE;
	return TRUE;
	}

BOOL FnChangeDef(C4Thread *cthr, C4ID to_id, C4Object *pObj)
	{
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	return pObj->ChangeDef(to_id);
	}

BOOL FnExplode(C4Thread *cthr, int iLevel, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE; 
  pObj->Explode(iLevel);
  return TRUE;
  }

BOOL FnIncinerate(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	int iCausedBy = NO_OWNER; if (cthr->cObj) iCausedBy = cthr->cObj->Owner;
  return pObj->Incinerate(iCausedBy);
  }

BOOL FnExtinguish(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  return pObj->Extinguish();
  }

BOOL FnSetSolidMask(C4Thread *cthr, int iX, int iY, int iWdt, int iHgt, int iTX, int iTY, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	pObj->SetSolidMask(iX,iY,iWdt,iHgt,iTX,iTY);
  return TRUE;
  }

BOOL FnSetGravity(C4Thread *cthr, int iGravity)
	{
	Game.Landscape.Gravity = ftofix( 0.2 * (float)BoundBy(iGravity,5,300) / 100.0 );
	return TRUE;
	}

int FnGetGravity(C4Thread *cthr)
	{
	return (int)(100.0*fixtof(Game.Landscape.Gravity)/0.2);
	}

BOOL FnDeathAnnounce(C4Thread *cthr)
  {
	const int MaxDeathMsg=7;
  if (!cthr->cObj) return FALSE;
  sprintf(pscOSTR,LoadResStr(IDS_OBJ_DEATH1+(WORD)Random(MaxDeathMsg)),cthr->cObj->GetName());
  GameMsgObject(pscOSTR,cthr->cObj);
  return TRUE;
  }

BOOL FnGrabContents(C4Thread *cthr, C4Object *from)
  {
  if (!cthr->cObj) return FALSE;
  if (!from) return FALSE;
  C4Object *thing;
  int iStay=0; /* port: objects that cannot enter (the calling object itself) would loop forever */
  while (thing=from->Contents.GetObject(iStay))
    if (!thing->Enter(cthr->cObj))
      if (from->Contents.GetObject(iStay)==thing) iStay++;
  return TRUE;
  }

BOOL FnPunch(C4Thread *cthr, C4Object *target, int punch)
  {
  if (!cthr->cObj) return FALSE;
  return ObjectComPunch(cthr->cObj,target,punch);  
  }

BOOL FnFling(C4Thread *cthr, C4Object *pObj, int iXDir, int iYDir)
  {
  if (!pObj) return FALSE;
  pObj->Fling(itofix(iXDir),itofix(iYDir));
	return TRUE;
  }

BOOL FnJump(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  return ObjectComJump(pObj);
  }

BOOL FnEnter(C4Thread *cthr, C4Object *pTarget, C4Object *pObj)
	{
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	return pObj->Enter(pTarget);
	}

BOOL FnExit(C4Thread *cthr, C4Object *pObj, 
					 int tx, int ty, int tr, 
					 int txdir, int tydir, int trdir)
  {
  if (!pObj) return FALSE;
  if (cthr->cObj) 
		{	tx+=cthr->cObj->x; ty+=cthr->cObj->y;	}
  if (tr==-1) tr=Random(360);
  ObjectComCancelAttach(pObj);
  return pObj->Exit(tx,
                    ty+pObj->Shape.y,
                    tr,
                    itofix(txdir),itofix(tydir),
										ftofix( (float)trdir / 10.0 ) );
  }

BOOL FnSplit2Components(C4Thread *cthr, C4Object *pObj)
  {
  C4Object *pThing,*pNew,*pContainer;
  int cnt,cnt2;
  // Pointer required
	if (!pObj) return FALSE;
	// Store container
  pContainer=pObj->Contained;
  // Contents: exit / transfer to container
  int iStay=0; /* port: see GrabContents */
  while (pThing=pObj->Contents.GetObject(iStay)) 
    {
    if (pContainer) pThing->Enter(pContainer);
    else pThing->Exit(pThing->x,pThing->y);
    if (pObj->Contents.GetObject(iStay)==pThing) iStay++;
    }
  // Destroy the object, create its components
  if (pObj->Contained) pObj->Exit(pObj->x,pObj->y);
  for (cnt=0; pObj->Component.GetID(cnt); cnt++)
    for (cnt2=0; cnt2<pObj->Component.GetCount(cnt); cnt2++)
      if (pNew=Game.CreateObject(pObj->Component.GetID(cnt),
                            pObj->Owner,
                            pObj->x,pObj->y,Random(360),
                            itofix(Rnd3()),itofix(Rnd3()),itofix(Rnd3())))
        {
        if (pObj->OnFire) pNew->Incinerate(pObj->Owner); 
        if (pContainer) pNew->Enter(pContainer);
        }
  pObj->AssignRemoval();
  return TRUE;
  }

BOOL FnRemoveObject(C4Thread *cthr, C4Object *pObj)
  {
  if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  pObj->AssignRemoval();
  return TRUE;
  }

BOOL FnForcePosition(C4Thread *cthr, C4Object *pObj, int tx, int ty)
  {
  if (!pObj) return FALSE;
  pObj->ForcePosition(tx,ty);
	return TRUE;
  }

BOOL FnSetPosition(C4Thread *cthr, int iX, int iY, C4Object *pObj)
	{
  if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	pObj->ForcePosition(iX,iY);
	return TRUE;
	}

BOOL FnDoCon(C4Thread *cthr, int iChange, C4Object *pObj) // in percent
  { 
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  pObj->DoCon(FullCon*iChange/100); 
  return TRUE;  
  }

int FnGetCon(C4Thread *cthr, C4Object *pObj) // in percent
	{
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	return 100*pObj->Con/FullCon;
	}

BOOL FnDoEnergy(C4Thread *cthr, int iChange, C4Object *pObj)
  { 
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  pObj->DoEnergy(iChange); 
  return TRUE;  
  }

BOOL FnDoBreath(C4Thread *cthr, int iChange, C4Object *pObj)
  { 
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  pObj->DoBreath(iChange); 
  return TRUE;  
  }

BOOL FnDoDamage(C4Thread *cthr, int iChange, C4Object *pObj)
  { 
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	int iCausedBy = NO_OWNER; if (cthr->cObj) iCausedBy = cthr->cObj->Owner;
  pObj->DoDamage(iChange,iCausedBy); 
  return TRUE;  
  }

BOOL FnDoMagicEnergy(C4Thread *cthr, int iChange, C4Object *pObj)
  { 
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	// Physical modification factor
	iChange *= MagicPhysicalFactor; 
	// Maximum load
	if (iChange>0) 
		if (pObj->MagicEnergy+iChange>pObj->GetPhysical()->Magic) 
			return FALSE;
	// Insufficient load
	if (iChange<0)
		if (pObj->MagicEnergy+iChange<0)
			return FALSE;
	// Change energy level
  pObj->MagicEnergy=BoundBy(pObj->MagicEnergy+iChange,0,pObj->GetPhysical()->Magic);
	pObj->ViewEnergy = C4ViewDelay;
  return TRUE;  
  }

int FnGetMagicEnergy(C4Thread *cthr, C4Object *pObj)
	{
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	return pObj->MagicEnergy/MagicPhysicalFactor;
	}

#define offsC4PH(x) offsetof(C4PhysicalInfo,x)

int PhysicalOffset(const char *szPhysical)
	{

	C4CompilerValue C4CR_Physical[] = {
			
	{	"Physical", C4CV_Section, 0,0 },
	{ "Energy",							C4CV_Integer, offsC4PH(Energy),					1	},
	{ "Breath",							C4CV_Integer, offsC4PH(Breath),					1	},
	{ "Walk",								C4CV_Integer, offsC4PH(Walk),						1	},
	{ "Jump",								C4CV_Integer, offsC4PH(Jump),						1	},
	{ "Scale",							C4CV_Integer, offsC4PH(Scale),					1	},
	{ "Hangle",							C4CV_Integer, offsC4PH(Hangle),					1	},
	{ "Dig",								C4CV_Integer, offsC4PH(Dig),						1	},
	{ "Swim",								C4CV_Integer, offsC4PH(Swim),						1	},
	{ "Throw",							C4CV_Integer, offsC4PH(Throw),					1	},
	{ "Push",								C4CV_Integer, offsC4PH(Push),						1	},
	{ "Fight",							C4CV_Integer, offsC4PH(Fight),					1	},
	{ "Magic",							C4CV_Integer, offsC4PH(Magic),					1	},
	{ "Float",							C4CV_Integer, offsC4PH(Float),					1	},
	{ "CanScale",						C4CV_Integer, offsC4PH(CanScale),				1	},
	{ "CanHangle",					C4CV_Integer, offsC4PH(CanHangle),			1	},
	{ "CanDig",							C4CV_Integer, offsC4PH(CanDig),					1	},
	{ "CanConstruct",				C4CV_Integer, offsC4PH(CanConstruct),		1	},
	{ "CanChop",						C4CV_Integer, offsC4PH(CanChop),				1	},
	{ "CanSwimDig",					C4CV_Integer, offsC4PH(CanSwimDig),			1	},
	{ "CorrosionResist",		C4CV_Integer, offsC4PH(CorrosionResist),1	},
	{ "BreatheWater",				C4CV_Integer, offsC4PH(BreatheWater),		1	},

	{ NULL,C4CV_End,0,0 }   };

	C4CompilerValue *cRef;
	// Find reference in correct section
	char szCurrentSection[100+1]; szCurrentSection[0]=0;
	for (cRef=C4CR_Physical; cRef->Type!=C4CV_End; cRef++)
		{
		// New section
		if (cRef->Type==C4CV_Section)
			{
			SCopy(cRef->Name,szCurrentSection);
			}
		// Value
		else
			{
			// Match section, match value 
			if (SEqual("Physical",szCurrentSection))
				if (SEqual(szPhysical,cRef->Name)) 
					return cRef->Offset;
			}
		}
	
	// Reference not found
	return -1;
	}

BOOL FnSetPhysical(C4Thread *cthr, const char *szPhysical, int iValue, int iMode, C4Object *pObj)
	{
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	// Get physical offset
	int iOffset = PhysicalOffset(FnStringPar(szPhysical));
	if (iOffset<0) return FALSE;
	// Set by mode
	switch (iMode)
		{
		// Currently active physical
		case 0:
			// Info objects or temporary mode only
			if (!pObj->Info && !pObj->PhysicalTemporary) return FALSE;
			// Set physical
			*((int*)(((BYTE*)(pObj->GetPhysical()))+iOffset)) = BoundBy(iValue,0,1000000);
			return TRUE;
		// Permanent physical
		case 1:
			// Info objects only
			if (!pObj->Info) return FALSE;
			// Set physical
			*((int*)(((BYTE*)&(pObj->Info->Physical))+iOffset)) = BoundBy(iValue,0,1000000);
			return TRUE;
		// Temporary physical
		case 2:
			// Automatically switch to temporary mode
			if (!pObj->PhysicalTemporary) 
				{ 
				pObj->TemporaryPhysical = *(pObj->GetPhysical());
				pObj->PhysicalTemporary=TRUE;
				}
			// Set physical
			*((int*)(((BYTE*)&(pObj->TemporaryPhysical))+iOffset)) = BoundBy(iValue,0,1000000);
			return TRUE;
		}
	// Invalid mode
	return FALSE;
	}

BOOL FnResetPhysical(C4Thread *cthr, C4Object *pObj)
	{
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;

	// Info objects only
	if (!pObj->Info) return FALSE;

	// Reset to permanent physical
	if (pObj->PhysicalTemporary) 
		{
		// Switch to permanent mode
		pObj->TemporaryPhysical.Default();
		pObj->PhysicalTemporary=FALSE;
		}

	return TRUE;
	}

int FnGetPhysical(C4Thread *cthr, const char *szPhysical, int iMode, C4Object *pObj)
	{
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	// Get physical offset
	int iOffset = PhysicalOffset(FnStringPar(szPhysical));
	if (iOffset<0) return FALSE;
	// Get by mode
	switch (iMode)
		{
		// Currently active physical
		case 0:
			// Get physical
			return *((int*)(((BYTE*)(pObj->GetPhysical()))+iOffset));
		// Permanent physical
		case 1:
			// Info objects only
			if (!pObj->Info) return FALSE;
			// Get physical
			return *((int*)(((BYTE*)&(pObj->Info->Physical))+iOffset));
		// Temporary physical
		case 2:
			// Info objects only
			if (!pObj->Info) return FALSE;
			// Only if in temporary mode
			if (!pObj->PhysicalTemporary) return FALSE;
			// Get physical
			return *((int*)(((BYTE*)&(pObj->TemporaryPhysical))+iOffset));
		}
	// Invalid mode
	return FALSE;
	}

BOOL FnSetEntrance(C4Thread *cthr, int e_status)
  {
  if (!cthr->cObj) return FALSE;
  cthr->cObj->EntranceStatus=e_status;
  return TRUE;
  }


BOOL FnSetXDir(C4Thread *cthr, int nxdir, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  pObj->xdir=ftofix((float)nxdir/10.0); 
  pObj->Mobile=1;
  return TRUE;
  }

BOOL FnSetRDir(C4Thread *cthr, int nrdir, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  pObj->rdir=ftofix((float)nrdir/10.0); 
  pObj->Mobile=1;
  return TRUE;
  }

BOOL FnSetYDir(C4Thread *cthr, int nydir, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  pObj->ydir=ftofix((float)nydir/10.0); 
  pObj->Mobile=1;
  return TRUE;
  }

BOOL FnSetR(C4Thread *cthr, int nr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  pObj->r=BoundBy(nr,0,359);
  pObj->fix_r=itofix(pObj->r);
  pObj->UpdateFace();
  return TRUE;
  }

BOOL FnSetAction(C4Thread *cthr, const char *szAction, 
								 C4Object *pTarget, C4Object *pTarget2)
  {
  if (!cthr->cObj) return FALSE;
  if (!szAction) return FALSE;
  return cthr->cObj->SetActionByName(FnStringPar(szAction),pTarget,pTarget2);
  }

BOOL FnSetActionData(C4Thread *cthr, int iData, C4Object *pObj)
	{
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	pObj->Action.Data = iData;
	return TRUE;
	}

int FnObjectSetAction(C4Thread *cthr, C4Object *pObj, const char *szAction, 
											C4Object *pTarget, C4Object *pTarget2)
  {
  if (!szAction || !pObj) return FALSE;
  return pObj->SetActionByName(FnStringPar(szAction),pTarget,pTarget2);
  }

BOOL FnSetComDir(C4Thread *cthr, int ncomdir, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  pObj->Action.ComDir=ncomdir;
  return TRUE;
  }

BOOL FnSetDir(C4Thread *cthr, int ndir, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  pObj->SetDir(ndir);
  return TRUE;
  }

BOOL FnSetCategory(C4Thread *cthr, int iCategory, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  pObj->Category=iCategory;
  pObj->Resort();
	pObj->SetOCF();
  return TRUE;
  }

BOOL FnSetAlive(C4Thread *cthr, int nalv, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  pObj->Alive=nalv;
  return TRUE;
  }

BOOL FnSetOwner(C4Thread *cthr, int iOwner, C4Object *pObj)
  {
	// Object safety
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	// Check valid owner
	if (!(ValidPlr(iOwner) || (iOwner==NO_OWNER))) return FALSE;
	// Set owner
  pObj->Owner=iOwner;
	// Set color
  if (pObj->Def->ColorByOwner)
    if (ValidPlr(pObj->Owner))
			{
      pObj->Color=BoundBy(Game.Players.Get(pObj->Owner)->Color,0,C4MaxColor-1);
			pObj->UpdateFace();
			}
  return TRUE;
  }

BOOL FnSetPhase(C4Thread *cthr, int iVal, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	return pObj->SetPhase(iVal);
  }

BOOL FnSetCommand(C4Thread *cthr, C4Object *pObj, 
									const char *szCommand, 
									C4Object *pTarget, int iTx, int iTy,
									C4Object *pTarget2,
									int iData, int iRetries)
  {
	// Object
	if (!pObj) pObj=cthr->cObj; if (!pObj || !szCommand) return FALSE;
	// Command
	int iCommand = CommandByName(FnStringPar(szCommand)); 
	if (!iCommand) { pObj->ClearCommands(); return FALSE; }
	// Special: convert iData to szText
	const char *szText=NULL;
	if (iCommand==C4CMD_Call) { szText=FnStringPar(C4ValueToStr(iData)); iData=0; } /* port: string handle */
	// Set
	pObj->SetCommand(iCommand,pTarget,iTx,iTy,pTarget2,FALSE,iData,iRetries,szText);
	// Success
  return TRUE;
  }

BOOL FnAddCommand(C4Thread *cthr, C4Object *pObj, 
									const char *szCommand, 
									C4Object *pTarget, int iTx, int iTy,
									C4Object *pTarget2,
									int iUpdateInterval,
									int iData, int iRetries)
  {
	// Object
	if (!pObj) pObj=cthr->cObj; if (!pObj || !szCommand) return FALSE;
	// Command
	int iCommand = CommandByName(FnStringPar(szCommand)); 
	if (!iCommand) return FALSE;
	// Special: convert iData to szText
	const char *szText=NULL;
	if (iCommand==C4CMD_Call) { szText=FnStringPar(C4ValueToStr(iData)); iData=0; } /* port: string handle */
	// Add
	return pObj->AddCommand(iCommand,pTarget,iTx,iTy,iUpdateInterval,pTarget2,TRUE,iData,FALSE,iRetries,szText);
  }

BOOL FnAppendCommand(C4Thread *cthr, C4Object *pObj, 
										 const char *szCommand, 
										 C4Object *pTarget, int iTx, int iTy,
										 C4Object *pTarget2,
										 int iUpdateInterval,
										 int iData, int iRetries)
	{
	// Object
	if (!pObj) pObj=cthr->cObj; if (!pObj || !szCommand) return FALSE;
	// Command
	int iCommand = CommandByName(FnStringPar(szCommand)); 
	if (!iCommand) return FALSE;
	// Special: convert iData to szText
	const char *szText=NULL;
	if (iCommand==C4CMD_Call) { szText=FnStringPar(C4ValueToStr(iData)); iData=0; } /* port: string handle */
	// Add
	return pObj->AddCommand(iCommand,pTarget,iTx,iTy,iUpdateInterval,pTarget2,TRUE,iData,TRUE,iRetries,szText);
	}

int FnGetCommand(C4Thread *cthr, C4Object *pObj, int iElement)
	{
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	// Object has no command
	if (!pObj->Command) return NULL;
	// Return command element
	switch (iElement)
		{
		case 0: // Name
			return C4ValueFromStr(CommandName(pObj->Command->Command)); /* port: string handle */
		case 1: // Target
			return C4ValueFromObj(pObj->Command->Target); /* port: object handle */
		case 2: // Tx
			return pObj->Command->Tx;
		case 3: // Ty
			return pObj->Command->Ty;
		case 4: // Target2
			return C4ValueFromObj(pObj->Command->Target2); /* port: object handle */
		}
	// Undefined element
	return 0;
	}

const char *FnGetAction(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  if (pObj->Action.Act<=ActIdle) return "Idle";
  return pObj->Def->ActMap[pObj->Action.Act].Name;
  }

const char *FnGetName(C4Thread *cthr, C4Object *pObj, C4ID idDef)
  {
	// Def name
	C4Def *pDef;
	if (idDef) if (pDef=C4Id2Def(idDef)) return pDef->Name;			
	// Object name
	if (!pObj) pObj=cthr->cObj; if (!pObj) return NULL;
	return pObj->GetName();
  }

const char *FnGetDesc(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	return pObj->Def->Desc;
  }

const char *FnGetPlayerName(C4Thread *cthr, int iPlayer)
  {
	if (!ValidPlr(iPlayer)) return NULL;
	return Game.Players.Get(iPlayer)->Name;
	}

C4Object *FnGetActionTarget(C4Thread *cthr, int target_index, C4Object *pObj)
  {
  if (!pObj) pObj=cthr->cObj; if (!pObj) return NULL;
	if (target_index==0) return pObj->Action.Target;
	if (target_index==1) return pObj->Action.Target2;
	return NULL;
  }

int FnGetDir(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  return pObj->Action.Dir;
  }

int FnGetEntrance(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  return pObj->EntranceStatus;
  }

int FnGetPhase(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  return pObj->Action.Phase;
  }

int FnGetEnergy(C4Thread *cthr, C4Object *pObj)
  { 
	if (!pObj) pObj=cthr->cObj; if (!pObj) return 0;
	return 100*pObj->Energy/C4MaxPhysical; 
  }

int FnGetBreath(C4Thread *cthr, C4Object *pObj)
  { 
	if (!pObj) pObj=cthr->cObj; if (!pObj) return 0;
	return 100*pObj->Breath/C4MaxPhysical; 
  }

int FnGetMass(C4Thread *cthr, C4Object *pObj)
  { 
	if (!pObj) pObj=cthr->cObj; if (!pObj) return 0;
	return pObj->Mass;
  }

int FnGetRDir(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return 0;
	return fixtoi(pObj->rdir*10);
  }

int FnGetXDir(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return 0;
	return fixtoi(pObj->xdir*10);
  }

int FnGetYDir(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return 0;
	return fixtoi(pObj->ydir*10);
  }

int FnGetR(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	// Adjust range
	int iR = pObj->r;
	while (iR>180) iR-=360;
	while (iR<-180) iR+=360;
  return iR;
  }

int FnGetComDir(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  return pObj->Action.ComDir;
  }

int FnGetX(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  return pObj->x;
  }

int FnGetVertexNum(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  return pObj->Shape.VtxNum;
  }

int FnGetVertex(C4Thread *cthr, int iIndex, int fYCoordinate, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	if (pObj->Shape.VtxNum<1) return FALSE;
	iIndex=BoundBy(iIndex,0,pObj->Shape.VtxNum-1); /* port: negative index */
	if (fYCoordinate) return pObj->Shape.VtxY[iIndex];
  return pObj->Shape.VtxX[iIndex];
  }

int FnSetVertex(C4Thread *cthr, int iIndex, int fYCoordinate, int iValue, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	if (!Inside(iIndex,0,C4D_MaxVertex-1)) return FALSE;
	if (fYCoordinate) pObj->Shape.VtxY[iIndex]=iValue;
  else pObj->Shape.VtxX[iIndex]=iValue;
	return TRUE;
  }

int FnAddVertex(C4Thread *cthr, int iX, int iY, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	return pObj->Shape.AddVertex(iX,iY);
  }

int FnGetY(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  return pObj->y;
  }

int FnGetAlive(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  return pObj->Alive;
  }

int FnGetOwner(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return -1;
  return pObj->Owner;
  }

int FnCrewMember(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  return pObj->Def->CrewMember;
  }

int FnGetController(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return -1;
  return pObj->Controller;
  }

int FnGetCategory(C4Thread *cthr, C4Object *pObj, C4ID idDef)
  {
	// Def category
	C4Def *pDef;
	if (idDef) if (pDef=C4Id2Def(idDef)) return pDef->Category;			
	// Object category
	if (!pObj) pObj=cthr->cObj; if (!pObj) return NULL;
	return pObj->Category;
  }

int FnGetOCF(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  return pObj->OCF;
  }

int FnGetDamage(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  return pObj->Damage;
  }

int FnGetValue(C4Thread *cthr, C4Object *pObj, C4ID idDef)
  {
	// Def value
	C4Def *pDef;
	if (idDef) if (pDef=C4Id2Def(idDef)) return pDef->Value;			
	// Object value
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  return pObj->GetValue();
  }

int FnGetRank(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	if (!pObj->Info) return 0;
  return pObj->Info->Rank;
  }

int FnValue(C4Thread *cthr, C4ID id)
  {
	C4Def *pDef = C4Id2Def(id);
	if (pDef) return pDef->Value;
  return 0;
  }

int FnGetActTime(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  return pObj->Action.Time;
  }

C4ID FnGetID(C4Thread *cthr, C4Object *pObj)
  {
  if (!pObj) pObj=cthr->cObj; if (!pObj) return C4ID_None;
  return pObj->Def->id;
  }

int FnGetBase(C4Thread *cthr, C4Object *pObj)
	{
  if (!pObj) pObj=cthr->cObj; if (!pObj) return -1;
	return pObj->Base;
	}

int FnGetMenu(C4Thread *cthr, C4Object *pObj)
	{
  if (!pObj) pObj=cthr->cObj; if (!pObj) return -1;
	if (pObj->Menu && pObj->Menu->IsActive()) 
		return pObj->Menu->GetIdentification();
	return C4MN_None;
	}

int FnCreateMenu(C4Thread *cthr, int iSymbol, C4Object *pMenuObj, C4Object *pCommandObj,
																 int iExtra, const char *szCaption, int iExtraData,
																 int iStyle, BOOL fPermanent)
	{
  if (!pMenuObj) pMenuObj=cthr->cObj; if (!pMenuObj) return FALSE;
  if (!pCommandObj) pCommandObj=cthr->cObj; if (!pCommandObj) return FALSE;
	
	// Create symbol
	C4Def *pDef;
	C4FacetEx fctSymbol;
	fctSymbol.Create(C4SymbolSize,C4SymbolSize);
	if (pDef = C4Id2Def(iSymbol))	pDef->Draw(fctSymbol);
	
	// Clear any old menu, init new menu
	pMenuObj->CloseMenu();
	pMenuObj->Menu = new C4Menu;
	pMenuObj->Menu->Init(fctSymbol,FnStringPar(szCaption),pCommandObj,iExtra,iExtraData,iSymbol,iStyle);

	// Set permanent
	pMenuObj->Menu->SetPermanent(fPermanent);
	
	// Default symbol to avoid destruction
	fctSymbol.Default();	
	
	return TRUE;
	}

/* port: menu texts come from scripts and were used as printf format: "%s" once for the name, "%%" as '%',
   anything else stays as it is */
static void FormatMenuText(const char *szText, const char *szName, char *sTarget, int iMax)
	{
	int iLen=0; BOOL fName=(szName!=NULL);
	for (const char *cp=szText; *cp && iLen<iMax; cp++)
		{
		if (cp[0]=='%' && cp[1]=='%') { sTarget[iLen++]='%'; cp++; continue; }
		if (cp[0]=='%' && cp[1]=='s' && fName)
			{ for (const char *cn=szName; *cn && iLen<iMax; cn++) sTarget[iLen++]=*cn; fName=FALSE; cp++; continue; }
		sTarget[iLen++]=*cp;
		}
	sTarget[iLen]=0;
	}

int FnAddMenuItem(C4Thread *cthr, const char *szCaption, const char *szCommand, 
									C4ID idItem, C4Object *pMenuObj,
									int iCount, int iParameter, const char *szInfoCaption)
	{
  if (!pMenuObj) pMenuObj=cthr->cObj; if (!pMenuObj) return FALSE;
	if (!pMenuObj->Menu) return FALSE;

	char caption[256+1];
	char command[256+1];
	char infocaption[C4MaxTitle+1];

	// Check specified def
	C4Def *pDef = C4Id2Def(idItem);
	if (!pDef) pDef=pMenuObj->Def;
	
	// Compose caption with def name
	FormatMenuText(FnStringPar(szCaption),pDef->Name,caption,256); /* port */
	
	// Native script command
	if (SCharCount('(',FnStringPar(szCommand)))
		FormatMenuText(FnStringPar(szCommand),NULL,command,256); /* port */
	// Compose command with id and parameter (old style)
	else
		sprintf(command,"%s(%s,%i)",FnStringPar(szCommand),C4IdText(idItem),iParameter);

	// Info caption
	SCopy(FnStringPar(szInfoCaption),infocaption,C4MaxTitle);
	// Default info caption by def desc
	if (!infocaption[0]) SCopy(pDef->Desc,infocaption,C4MaxTitle);

	// Create symbol by def
	C4FacetEx fctSymbol;
	fctSymbol.Create(C4SymbolSize,C4SymbolSize);
	pDef->Draw(fctSymbol);

	// Convert default zero count to no count
	if (iCount==0) iCount=C4MN_Item_NoCount;
		
	// Add menu item
	pMenuObj->Menu->Add(caption,fctSymbol,command,iCount,NULL,iParameter,infocaption,idItem);

	// Default symbol to avoid destruction
	fctSymbol.Default();	

	return TRUE;
	}

BOOL FnSelectMenuItem(C4Thread *cthr, int iItem, C4Object *pMenuObj)
	{
  if (!pMenuObj) pMenuObj=cthr->cObj; if (!pMenuObj) return FALSE;
	if (!pMenuObj->Menu) return FALSE;
	return pMenuObj->Menu->SetSelection(iItem);
	}

// Check / Status

C4Object *FnContained(C4Thread *cthr, C4Object *pObj)
	{
	if (!pObj) pObj=cthr->cObj; if (!pObj) return NULL;
	return pObj->Contained;
	}

C4Object *FnContents(C4Thread *cthr, int index, C4Object *pObj)
  {
  if (!pObj) pObj=cthr->cObj; if (!pObj) return NULL;
	// Special: objects attaching to another object
	//          cannot be accessed by FnContents
	C4Object *cobj;
	while	(cobj=pObj->Contents.GetObject(index))
		{
		if (cobj->GetProcedure()!=DFA_ATTACH) return cobj;
		index++;
		}
	return NULL;
  }

int FnShiftContents(C4Thread *cthr, C4Object *pObj)
	{
  if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;

	// One object type only
	if (pObj->Contents.ListIDCount(C4D_All) < 2) return FALSE;

	// Move first object to tail until new id is at front
	C4ID c_id = pObj->Contents.GetObject()->id;

	C4Object *pMove; /* port: NULL checked before use */
	while ( (pMove=pObj->Contents.GetObject()) && (pMove->id == c_id) )
		{

		pObj->Contents.Remove(pMove);
		pObj->Contents.Add(pMove,FALSE);
		}

	return TRUE;
	}

C4Object *FnScrollContents(C4Thread *cthr, C4Object *pObj)
  {
  if (!pObj) pObj=cthr->cObj; if (!pObj) return NULL;
	
	C4Object *pMove = pObj->Contents.GetObject();
	if (pMove)
		{
		pObj->Contents.Remove(pMove);
		pObj->Contents.Add(pMove,FALSE);
		}

	return pObj->Contents.GetObject();
	}

int FnContentsCount(C4Thread *cthr, C4ID id, C4Object *pObj)
  {
  if (!pObj) pObj=cthr->cObj; if (!pObj) return NULL;
  return pObj->Contents.ObjectCount(id);
  }

C4Object *FnFindContents(C4Thread *cthr, C4ID c_id, C4Object *pObj)
  {
  if (!pObj) pObj=cthr->cObj; if (!pObj) return NULL;
  return pObj->Contents.Find(c_id);
  }

C4Object *FnFindOtherContents(C4Thread *cthr, C4ID c_id, C4Object *pObj)
  {
  if (!pObj) pObj=cthr->cObj; if (!pObj) return NULL;
  return pObj->Contents.FindOther(c_id);
  }

BOOL FnActIdle(C4Thread *cthr)
  {
  if (!cthr->cObj) return FALSE;
  if (cthr->cObj->Action.Act==ActIdle) return TRUE;
  return FALSE;
  }

BOOL FnCheckEnergyNeedChain(C4Thread *cthr, C4Object *pObj)
	{
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	C4ObjectList EnergyChainChecked;
	return CheckEnergyNeedChain(pObj,EnergyChainChecked);
	}

BOOL FnEnergyCheck(C4Thread *cthr, int energy, C4Object *pObj)
  { 
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	if ( !(Game.Rules & C4RULE_StructuresNeedEnergy)
	  || (pObj->Energy>=energy)
		|| !(pObj->Def->LineConnect & C4D_Power_Consumer) )
			{ pObj->NeedEnergy=0; return TRUE; }
	pObj->NeedEnergy=1; 
	return FALSE;
  }

BOOL FnStuck(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  return pObj->Shape.CheckContact(pObj->x,pObj->y);
  }

BOOL FnInLiquid(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  return pObj->InLiquid;
  }

BOOL FnOnFire(C4Thread *cthr, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  return pObj->OnFire;
  }

BOOL FnComponentAll(C4Thread *cthr, C4Object *pObj, C4ID c_id)
  {
  int cnt;
  if (!pObj) return FALSE;
  for (cnt=0; pObj->Def->Component.GetID(cnt); cnt++)
    if (pObj->Def->Component.GetID(cnt)!=c_id)
      if (pObj->Def->Component.GetCount(cnt)>0)
        return FALSE;
  return TRUE;
  }

C4Object *FnCreateObject(C4Thread *cthr, 
                         C4ID id, int iXOffset, int iYOffset, int iOwner)
  {
	if (cthr->cObj) // Local object calls override
		{
		iXOffset+=cthr->cObj->x;
		iYOffset+=cthr->cObj->y;
		iOwner=cthr->cObj->Owner;
		}
                                
  return Game.CreateObject(id,iOwner,iXOffset,iYOffset);
  }

C4Object *FnCreateConstruction(C4Thread *cthr, 
            C4ID id, int iXOffset, int iYOffset, int iOwner,
						int iCompletion, int fTerrain, int fCheckSite)
  {
	// Local object calls override position offset, owner
	if (cthr->cObj) 
		{
		iXOffset+=cthr->cObj->x;
		iYOffset+=cthr->cObj->y;
		iOwner=cthr->cObj->Owner;
		}
  
	// Check site
	if (fCheckSite)
	  if (!ConstructionCheck(id,iXOffset,iYOffset,cthr->cObj)) 
			return NULL;

	// Create site object
	return Game.CreateObjectConstruction(id,iOwner,iXOffset,iYOffset,iCompletion*FullCon/100,fTerrain);
  }

C4Object *FnCreateContents(C4Thread *cthr, C4ID c_id, C4Object *pObj)
  {
  if (!pObj) pObj=cthr->cObj; if (!pObj) return NULL;
  return pObj->CreateContents(c_id);
  }

C4Object *FnComposeContents(C4Thread *cthr, C4ID c_id, C4Object *pObj)
	{
  if (!pObj) pObj=cthr->cObj; if (!pObj) return NULL;
  return pObj->ComposeContents(c_id);
	}

BOOL FnFindConstructionSite(C4Thread *cthr, C4ID id, int iVarX, int iVarY)
	{

	C4Def *pDef;
  if (!(pDef=C4Id2Def(id))) return FALSE;
	if (!Inside(iVarX,0,C4ThreadMaxVar-1) || !Inside(iVarY,0,C4ThreadMaxVar-1)) return FALSE;

	// Construction check at starting position
	if (ConstructionCheck(id,cthr->Variable[iVarX],cthr->Variable[iVarY]))
		return TRUE;

	// Search
  return FindConSiteSpot(cthr->Variable[iVarX],cthr->Variable[iVarY],
												 pDef->Shape.Wdt,pDef->Shape.Hgt,
												 pDef->Category,
												 20);

	}

C4Object *FnFindBase(C4Thread *cthr, int iOwner, int iIndex)
	{
	return Game.FindBase(iOwner,iIndex);
	}

int FnObjectCount( C4Thread *cthr,
									 C4ID id, 
   								 int x, int y, int wdt, int hgt,
									 int dwOCF,
									 const char *szAction, C4Object *pActionTarget,
									 C4ScriptContainer pContainer, /* port */
									 int iOwner)
	{
  // Local call adjust coordinates
  if (cthr->cObj) 
		if (x || y || wdt || hgt) // if not default full range
			{ x+=cthr->cObj->x; y+=cthr->cObj->y; }
	// Adjust default ocf
	if (dwOCF==0) dwOCF = OCF_All;
	// Adjust default owner
	if (iOwner==0) iOwner = ANY_OWNER; // imcomplete useless implementation
  // Find object
  return Game.ObjectCount(id,x,y,wdt,hgt,dwOCF,
												 FnStringPar(szAction),pActionTarget,
												 cthr->cObj, // Local calls exclude self
												 pContainer,
												 iOwner);
	}

C4Object *FnFindObject(C4Thread *cthr,
											 C4ID id, 
   										 int x, int y, int wdt, int hgt,
										   int dwOCF,
											 const char *szAction, C4Object *pActionTarget,
											 C4ScriptContainer pContainer, /* port */
											 C4Object *pFindNext)
  {
  // Local call adjust coordinates
  if (cthr->cObj) 
		if (x || y || wdt || hgt) // if not default full range
			{ x+=cthr->cObj->x; y+=cthr->cObj->y; }
	// Adjust default ocf
	if (dwOCF==0) dwOCF = OCF_All;
  // Find object
  return Game.FindObject(id,x,y,wdt,hgt,dwOCF,
												 FnStringPar(szAction),pActionTarget,
												 cthr->cObj, // Local calls exclude self
												 pContainer,
												 ANY_OWNER,
												 pFindNext);
  }

BOOL FnMakeCrewMember(C4Thread *cthr, C4Object *pObj, int iPlayer)
	{
	if (!ValidPlr(iPlayer)) return FALSE;
	return Game.Players.Get(iPlayer)->MakeCrewMember(pObj);
	}

BOOL FnFlameConsumeMaterial(C4Thread *cthr, int x, int y)
	{
	if (cthr->cObj) { x+=cthr->cObj->x; y+=cthr->cObj->y; }
	int mat=GBackMat(x,y);
	if (!MatValid(mat)) return FALSE;
	if (!Game.Material.Map[mat].Inflammable) return FALSE;
	if (Game.Landscape.ExtractMaterial(x,y)==MNone) return FALSE;
	return TRUE;
	}

BOOL FnSmoke(C4Thread *cthr, int tx, int ty, int level)
  {
	if (cthr->cObj) { tx+=cthr->cObj->x; ty+=cthr->cObj->y; }
  Smoke(tx,ty,level);
  return TRUE;
  }

BOOL FnBubble(C4Thread *cthr, int tx, int ty)
  {
	if (cthr->cObj) { tx+=cthr->cObj->x; ty+=cthr->cObj->y; }
  BubbleOut(tx,ty);
  return TRUE;
  }

int FnExtractLiquid(C4Thread *cthr, int x, int y)
	{
	if (cthr->cObj) { x+=cthr->cObj->x; y+=cthr->cObj->y; }
	if (!GBackLiquid(x,y)) return MNone;
	return Game.Landscape.ExtractMaterial(x,y);
	}

int FnInsertMaterial(C4Thread *cthr, int mat, int x, int y)
	{
	if (cthr->cObj) { x+=cthr->cObj->x; y+=cthr->cObj->y; }
	return Game.Landscape.InsertMaterial(mat,x,y);
	}

BOOL FnObjectInsertMaterial(C4Thread *cthr, int mat, C4Object *target)
	{
	if (!target) return FALSE;
	if (mat==MNone) return FALSE;

	// If common liquid, fill contained barrels (hardcoded crap)
	C4Object *barrel;
	C4ID barreltype=C4ID_None;
	if (mat==Game.Material.Get("Water")) barreltype=C4Id("WBRL");
	if (mat==Game.Material.Get("Acid")) barreltype=C4Id("ABRL");
	if (mat==Game.Material.Get("Oil")) barreltype=C4Id("OBRL");
	if ((mat==Game.Material.Get("Lava")) || (mat==Game.Material.Get("DuroLava"))) barreltype=C4Id("LBRL");
	if (barreltype)
		if (barrel=ObjectFindFillBarrel(target,barreltype))
			{
			if (barrel->Def->id!=barreltype)
				barrel->ChangeDef(barreltype);
			barrel->BarrelFill++;
			return TRUE;
			}
	
	return Game.Landscape.InsertMaterial(mat,target->x,target->y);
	}

int FnObjectExtractLiquid(C4Thread *cthr, C4Object *from)
	{
	if (!from) return MNone;

	C4ObjectLink *clnk; C4Object *pObj;
	
	// Look for barrel with liquid
	for (clnk=from->Contents.First; clnk && (pObj=clnk->Obj); clnk=clnk->Next)
	 if (pObj->Status)
		{
		if (pObj->Def->id==C4Id("WBRL")) if (pObj->BarrelFill>0)
			{ pObj->BarrelFill--; if (pObj->BarrelFill<1) pObj->ChangeDef(C4Id("BARL"));
				return Game.Material.Get("Water"); }
		if (pObj->Def->id==C4Id("ABRL")) if (pObj->BarrelFill>0)
			{ pObj->BarrelFill--; if (pObj->BarrelFill<1) pObj->ChangeDef(C4Id("BARL"));
				return Game.Material.Get("Acid"); }
		if (pObj->Def->id==C4Id("OBRL")) if (pObj->BarrelFill>0)
			{ pObj->BarrelFill--; if (pObj->BarrelFill<1) pObj->ChangeDef(C4Id("BARL"));
				return Game.Material.Get("Oil"); }
		if (pObj->Def->id==C4Id("LBRL")) if (pObj->BarrelFill>0)
			{ pObj->BarrelFill--; if (pObj->BarrelFill<1) pObj->ChangeDef(C4Id("BARL"));
				return Game.Material.Get("Lava"); }
		}

	return MNone;
	}

int FnGetMaterialCount(C4Thread *cthr, int iMaterial)
	{
	return Game.Landscape.GetMaterialCount(iMaterial);
	}

int FnGetMaterial(C4Thread *cthr, int x, int y)
	{
	if (cthr->cObj) { x+=cthr->cObj->x; y+=cthr->cObj->y; }
	return GBackMat(x,y);
	}

int FnGBackSolid(C4Thread *cthr, int x, int y)
	{
	if (cthr->cObj) { x+=cthr->cObj->x; y+=cthr->cObj->y; }
	return GBackSolid(x,y);
	}

int FnGBackSemiSolid(C4Thread *cthr, int x, int y)
	{
	if (cthr->cObj) { x+=cthr->cObj->x; y+=cthr->cObj->y; }
	return GBackSemiSolid(x,y);
	}

int FnGBackLiquid(C4Thread *cthr, int x, int y)
	{
	if (cthr->cObj) { x+=cthr->cObj->x; y+=cthr->cObj->y; }
	return GBackLiquid(x,y);
	}

int FnExtractMaterialAmount(C4Thread *cthr, int x, int y, int mat, int amount)
	{
	if (cthr->cObj) { x+=cthr->cObj->x; y+=cthr->cObj->y; }
	int extracted; /* port: VC6 for-scope */ for (extracted=0; extracted<amount; extracted++)
		{
		if (GBackMat(x,y)!=mat) return extracted;
		if (Game.Landscape.ExtractMaterial(x,y)!=mat) return extracted;
		}
	return extracted;
	}

int FnBlastObjects(C4Thread *cthr, int iX, int iY, int iLevel, C4Object *pInObj)
	{
	int iCausedBy = NO_OWNER; if (cthr->cObj) iCausedBy = cthr->cObj->Owner;
	Game.BlastObjects(iX,iY,iLevel,pInObj,iCausedBy);
	return TRUE;
	}

int FnSound(C4Thread *cthr, const char *szSound, BOOL fGlobal)
  {
  return SoundEffect(FnStringPar(szSound),0,100,fGlobal ? NULL : cthr->cObj);
  }

int FnMusic(C4Thread *cthr, const char *szSongname)
  {
	if (!szSongname)
		{
		Config.Sound.RXMusic=FALSE;
		Game.MusicSystem.Stop();
		}
	else
		{
		Config.Sound.RXMusic=TRUE;
		Game.MusicSystem.Stop();
		if (!Game.MusicSystem.Play(FnStringPar(szSongname)))
			{
			Config.Sound.RXMusic=FALSE;
			return FALSE;
			}
		}
	return TRUE;
  }

int FnSoundLevel(C4Thread *cthr, const char *szSound, int iLevel)
  {
  return SoundLevel(FnStringPar(szSound),iLevel);
  }

int FnGameOver()
	{
	return Game.DoGameOver();
	}

int FnGainMissionAccess(C4Thread *cthr, const char *szPassword)
	{
	if (SLen(Config.General.MissionAccess)+SLen(FnStringPar(szPassword))+3>CFG_MaxString) return FALSE;
	SAddModule(Config.General.MissionAccess,FnStringPar(szPassword));
	return TRUE;
	}

int FnLog(C4Thread *cthr, const char *szMessage, int iPar0, int iPar1, int iPar2, int iPar3, int iPar4, int iPar5, int iPar6, int iPar7, int iPar8)
	{
	Log(FnStringFormat(szMessage,iPar0,iPar1,iPar2,iPar3,iPar4,iPar5,iPar6,iPar7));
	return TRUE;
	}

const char *FnFormat(C4Thread *cthr, const char *szFormat, int iPar0, int iPar1, int iPar2, int iPar3, int iPar4, int iPar5, int iPar6, int iPar7, int iPar8)
	{
	static char szFnFormatBuf[1024+1];
	SCopy(FnStringFormat(szFormat,iPar0,iPar1,iPar2,iPar3,iPar4,iPar5,iPar6,iPar7,iPar8),szFnFormatBuf,1024);
	return szFnFormatBuf;
	}

C4ID FnC4Id(C4Thread *cthr, const char *szID)
	{
	return(C4Id(FnStringPar(szID)));
	}

int FnMessage(C4Thread *cthr, const char *szMessage, C4Object *pObj, int iPar0, int iPar1, int iPar2, int iPar3, int iPar4, int iPar5, int iPar6, int iPar7)
	{
	char buf[MaxFnStringParLen+1];
	if (!szMessage) return FALSE;
	
	// Speech
	BOOL fSpoken=FALSE;
	if (SCopySegment(FnStringPar(szMessage),1,buf,'$'))
		if (SoundEffect(buf,0,100,cthr->cObj))
			fSpoken=TRUE;

	// Text 
	if (!fSpoken)
		if (SCopySegment(FnStringFormat(szMessage,iPar0,iPar1,iPar2,iPar3,iPar4,iPar5,iPar6,iPar7),0,buf,'$'))
			if (pObj)	GameMsgObject(buf,pObj); 
			else GameMsgGlobal(buf);

	return TRUE;
	}

int FnScriptGo(C4Thread *cthr, int go)
	{
	Game.Script.Go=go;
	return TRUE;
	}

int FnCastPXS(C4Thread *cthr, const char *mat_name, int amt, int level, int tx, int ty)
  {
	if (cthr->cObj) { tx+=cthr->cObj->x; ty+=cthr->cObj->y; }
  Game.PXS.Cast(Game.Material.Get(FnStringPar(mat_name)),amt,tx,ty,level);
  return TRUE;
  }

int FnCastObjects(C4Thread *cthr, C4ID id, int amt, int level, int tx, int ty)
	{
	if (cthr->cObj) { tx+=cthr->cObj->x; ty+=cthr->cObj->y; }
  Game.CastObjects(id,amt,level,tx,ty, cthr->cObj ? cthr->cObj->Owner : NO_OWNER );
	return TRUE;
	}

int FnMaterial(C4Thread *cthr, const char *mat_name)
	{
	return Game.Material.Get(FnStringPar(mat_name));
	}

C4Object* FnPlaceVegetation(C4Thread *cthr, C4ID id, int iX, int iY, int iWdt, int iHgt, int iGrowth)
  {
	// Local call: relative coordinates 
	if (cthr->cObj) { iX+=cthr->cObj->x; iY+=cthr->cObj->y; }
	// Place vegetation
  return Game.PlaceVegetation(id,iX,iY,iWdt,iHgt,iGrowth);
	}

C4Object* FnPlaceAnimal(C4Thread *cthr, C4ID id)
  {
  return Game.PlaceAnimal(id);
	}

int FnDrawVolcanoBranch(C4Thread *cthr, int mat, int fx, int fy, int tx, int ty, int size)
	{
	int cx,cx2,cy;	
	if (!MatValid(mat)) return FALSE; /* port */
	for (cy=ty; cy<fy; cy++)
		{
		cx=fx+(tx-fx)*(cy-fy)/(ty-fy);
		for (cx2=cx-size/2; cx2<cx+size/2; cx2++)
			SBackPix(cx2,cy,Mat2PixColRnd(mat)+GBackIFT(cx2,cy));
		}
	return TRUE;
	}

int FnHostile(C4Thread *cthr, int iPlr1, int iPlr2)
  {
  return Hostile(iPlr1,iPlr2);
  }

int FnSetHostility(C4Thread *cthr, int iPlr, int iPlr2, BOOL fHostile)
  {
	if (!ValidPlr(iPlr)) return FALSE;
	return Game.Players.Get(iPlr)->SetHostility(iPlr2,fHostile);
  }

int FnSetPlrView(C4Thread *cthr, int iPlr, C4Object *tobj)
  {
  if (!ValidPlr(iPlr)) return FALSE;
  Game.Players.Get(iPlr)->SetViewMode(C4PVM_Target,tobj);
  return TRUE;
  }

int FnSetPlrShowControl(C4Thread *cthr, int iPlr, const char *defstring)
  {
  if (!ValidPlr(iPlr)) return FALSE;
  Game.Players.Get(iPlr)->ShowControl=StringBitEval(FnStringPar(defstring));
  return TRUE;
  }

int FnSetPlrShowCommand(C4Thread *cthr, int iPlr, int iCom)
	{
  if (!ValidPlr(iPlr)) return FALSE;
  Game.Players.Get(iPlr)->FlashCom=iCom;
	if (!Config.Graphics.ShowCommands) Config.Graphics.ShowCommands=TRUE;
  return TRUE;
	}

int FnSetPlrShowControlPos(C4Thread *cthr, int iPlr, int pos)
  {
  if (!ValidPlr(iPlr)) return FALSE;
  Game.Players.Get(iPlr)->ShowControlPos=pos;
  return TRUE;
  }

int FnGetPlrView(C4Thread *cthr, int iPlr)
  {
  if (!ValidPlr(iPlr)) return FALSE;
  return Game.Players.Get(iPlr)->ViewMode;
  }

int FnDoHomebaseMaterial(C4Thread *cthr, int iPlr, C4ID id, int iChange)
	{
  if (!ValidPlr(iPlr)) return FALSE;
	int iLastcount = Game.Players.Get(iPlr)->HomeBaseMaterial.GetIDCount(id);
  return Game.Players.Get(iPlr)->HomeBaseMaterial.SetIDCount(id,iLastcount+iChange,TRUE);
	}

int FnGetPlrDownDouble(C4Thread *cthr, int iPlr)
  {
  if (!ValidPlr(iPlr)) return FALSE;
  return Game.Players.Get(iPlr)->LastComDownDouble;
  }

int FnSetPlrKnowledge(C4Thread *cthr, int iPlr, C4ID id)
  {
  if (!ValidPlr(iPlr)) return FALSE;
  return Game.Players.Get(iPlr)->Knowledge.SetIDCount(id,1,TRUE);
  }

BOOL FnSetComponent(C4Thread *cthr, C4ID idComponent, int iCount, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  return pObj->Component.SetIDCount(idComponent,iCount,TRUE);
  }

int FnGetPlrKnowledge(C4Thread *cthr, int iPlr, C4ID id, int iIndex, DWORD dwCategory)
  {
  if (!ValidPlr(iPlr)) return FALSE;
	// Search by id, check if available, return BOOL
	if (id)	return (Game.Players.Get(iPlr)->Knowledge.GetIDCount(id,1) != 0);
	// Search indexed item of given category, return C4ID
	return Game.Players.Get(iPlr)->Knowledge.GetID( Game.Defs, dwCategory, iIndex );
  }

C4ID FnGetDefinition(C4Thread *cthr, int iIndex, DWORD dwCategory)
	{
	C4Def *pDef;
	// Default: all categories
	if (!dwCategory) dwCategory=C4D_All;
	// Get def
	if (!(pDef = Game.Defs.GetDef(iIndex,dwCategory))) return C4ID_None;
	// Return id
	return pDef->id;
	}

int FnGetComponent(C4Thread *cthr, C4ID idComponent, int iIndex, C4Object *pObj, C4ID idDef)
  {
	// Def component
	if (idDef)
		{
		// Get def
		C4Def *pDef=C4Id2Def(idDef); if (!pDef) return 0;
		// Component count
		if (idComponent) return pDef->Component.GetIDCount(idComponent);
		// Indexed component
		return pDef->Component.GetID(iIndex);
		}
	// Object component
	else
		{
		// Get object
		if (!pObj) pObj=cthr->cObj; if (!pObj) return 0;
		// Component count
		if (idComponent) return pObj->Component.GetIDCount(idComponent);
		// Indexed component
		return pObj->Component.GetID(iIndex);
		}
	return 0;
  }

int FnGetHomebaseMaterial(C4Thread *cthr, int iPlr, C4ID id, int iIndex, DWORD dwCategory)
	{
  if (!ValidPlr(iPlr)) return FALSE;
	// Search by id, return available count
	if (id)	return Game.Players.Get(iPlr)->HomeBaseMaterial.GetIDCount(id);
	// Search indexed item of given category, return C4ID
	return Game.Players.Get(iPlr)->HomeBaseMaterial.GetID( Game.Defs, dwCategory, iIndex );	
	}

int FnSetPlrMagic(C4Thread *cthr, int iPlr, C4ID id)
  {
  if (!ValidPlr(iPlr)) return FALSE;
  return Game.Players.Get(iPlr)->Magic.SetIDCount(id,1,TRUE);
  }

int FnGetPlrMagic(C4Thread *cthr, int iPlr, C4ID id, int iIndex)
  {
  if (!ValidPlr(iPlr)) return FALSE;
	// Search by id, check if available, return BOOL
	if (id)	return (Game.Players.Get(iPlr)->Magic.GetIDCount(id,1) != 0);
	// Search indexed item of given category, return C4ID
	return Game.Players.Get(iPlr)->Magic.GetID( Game.Defs, C4D_Magic, iIndex );
  }

int FnGetWealth(C4Thread *cthr, int iPlr)
  {
  if (!ValidPlr(iPlr)) return 0;
  return Game.Players.Get(iPlr)->Wealth;
  }

BOOL FnSetWealth(C4Thread *cthr, int iPlr, int iValue)
  {
  if (!ValidPlr(iPlr)) return FALSE;
  Game.Players.Get(iPlr)->Wealth = BoundBy(iValue,0,100000);
	return TRUE;
  }

BOOL FnDoScore(C4Thread *cthr, int iPlr, int iChange)
  {
  if (!ValidPlr(iPlr)) return FALSE;
  return Game.Players.Get(iPlr)->DoPoints(iChange);
  }

int FnGetPlrValue(C4Thread *cthr, int iPlr)
  {
  if (!ValidPlr(iPlr)) return 0;
  return Game.Players.Get(iPlr)->Value;
  }

int FnGetPlrValueGain(C4Thread *cthr, int iPlr)
  {
  if (!ValidPlr(iPlr)) return 0;
  return Game.Players.Get(iPlr)->ValueGain;
  }

int FnGetScore(C4Thread *cthr, int iPlr)
  {
  if (!ValidPlr(iPlr)) return 0;
  return Game.Players.Get(iPlr)->Points;
  }

C4Object *FnGetHiRank(C4Thread *cthr, int iPlr)
  {
  if (!ValidPlr(iPlr)) return FALSE;
  return Game.Players.Get(iPlr)->GetHiRankActiveCrew();
  }

C4Object *FnGetCrew(C4Thread *cthr, int iPlr, int index)
  {
  if (!ValidPlr(iPlr)) return FALSE;
  return Game.Players.Get(iPlr)->Crew.GetObject(index);
  }

int FnGetCrewCount(C4Thread *cthr, int iPlr)
  {
  if (!ValidPlr(iPlr)) return 0;
  return Game.Players.Get(iPlr)->Crew.ObjectCount();
  }

int FnGetPlayerCount(C4Thread *cthr)
  {
  return Game.Players.GetCount();
  }

BOOL FnEliminatePlayer(C4Thread *cthr, int iPlr)
  {
	C4Player *pPlr=Game.Players.Get(iPlr);
	if (!pPlr) return FALSE;
	if (pPlr->Eliminated) return FALSE;
  pPlr->Eliminate();
	return TRUE;
  }

C4Object *FnGetCursor(C4Thread *cthr, int iPlr)
  {
  if (!ValidPlr(iPlr)) return FALSE;
  return Game.Players.Get(iPlr)->Cursor;
  }

C4Object *FnGetCaptain(C4Thread *cthr, int iPlr)
  {
  if (!ValidPlr(iPlr)) return FALSE;
  return Game.Players.Get(iPlr)->Captain;
  }

BOOL FnSetCursor(C4Thread *cthr, int iPlr, C4Object *pObj)
  {
  if (!ValidPlr(iPlr)) return FALSE;
  Game.Players.Get(iPlr)->SetCursor(pObj);
	return TRUE;
  }

BOOL FnSelectCrew(C4Thread *cthr, int iPlr, C4Object *pObj, BOOL fSelect)
  {
  if (!ValidPlr(iPlr)) return FALSE;
  Game.Players.Get(iPlr)->SelectCrew(pObj,fSelect);
	return TRUE;
  }

int FnGetSelectCount(C4Thread *cthr, int iPlr)
  {
  if (!ValidPlr(iPlr)) return FALSE;
  return Game.Players.Get(iPlr)->SelectCount;
  }

int FnGetWind(C4Thread *cthr, int x, int y)
  {
	if (cthr->cObj) { x+=cthr->cObj->x; y+=cthr->cObj->y; }
  return Game.Weather.GetWind(x,y);
  }

int FnSetWind(C4Thread *cthr, int iWind)
  {
	Game.Weather.SetWind(iWind);
  return TRUE;
  }

int FnSetTemperature(C4Thread *cthr, int iTemperature)
  {
	Game.Weather.SetTemperature(iTemperature);
  return TRUE;
  }

int FnGetTemperature(C4Thread *cthr)
  {
  return Game.Weather.GetTemperature();
  }

int FnSetSeason(C4Thread *cthr, int iSeason)
  {
	Game.Weather.SetSeason(iSeason);
  return TRUE;
  }

int FnGetSeason(C4Thread *cthr)
  {
  return Game.Weather.GetSeason();
  }

int FnSetClimate(C4Thread *cthr, int iClimate)
  {
	Game.Weather.SetClimate(iClimate);
  return TRUE;
  }

int FnGetClimate(C4Thread *cthr)
  {
  return Game.Weather.GetClimate();
  }

BOOL FnSetSkyFade(C4Thread *cthr, int iFromRed, int iFromGreen, int iFromBlue, int iToRed, int iToGreen, int iToBlue)
	{
	// Create color array
	int iColors[6];
	iColors[0]=iFromRed; iColors[1]=iFromGreen; iColors[2]=iFromBlue;
	iColors[3]=iToRed; iColors[4]=iToGreen; iColors[5]=iToBlue;
	// Set sky fade palette
	Game.Landscape.Sky.SetFadePalette(iColors);
	// Copy sky palette to game palette
  MemCopy(Game.Landscape.Sky.Palette,Game.GraphicsResource.GamePalette+3*CSkyDef1,3*20);
	// Update graphics system palette (next frame)
	Game.GraphicsSystem.fSetPalette=TRUE;
	// Done
	return TRUE;
	}

BOOL FnSetSkyColor(C4Thread *cthr, int iIndex, int iRed, int iGreen, int iBlue)
	{
	// Set sky palette
	Game.Landscape.Sky.SetColor(iIndex,iRed,iGreen,iBlue);
	// Copy sky palette to game palette
  MemCopy(Game.Landscape.Sky.Palette,Game.GraphicsResource.GamePalette+3*CSkyDef1,3*20);
	// Update graphics system palette (next frame)
	Game.GraphicsSystem.fSetPalette=TRUE;
	// Done
	return TRUE;
	}

int FnGetSkyColor(C4Thread *cthr, int iIndex, int iRGB)
	{
	if (!Inside(iIndex,0,19) || !Inside(iRGB,0,2)) return 0;
	return Game.Landscape.Sky.Palette[iIndex*3+iRGB];
	}

int FnLandscapeWidth(C4Thread *cthr)
	{
	return GBackWdt;
	}

int FnLandscapeHeight(C4Thread *cthr)
	{
	return GBackHgt;
	}

int FnLaunchLightning(C4Thread *cthr, int x, int y, int xdir, int xrange, int ydir, int yrange)
	{
	return Game.Weather.LaunchLightning(x,y,xdir,xrange,ydir,yrange);
	}

int FnLaunchVolcano(C4Thread *cthr, int x)
	{
	return Game.Weather.LaunchVolcano(
		       Game.Material.Get("Lava"),
					 x,GBackHgt-1,
					 BoundBy(15*GBackHgt/500+Random(10),10,60));
	}

int FnLaunchEarthquake(C4Thread *cthr, int x, int y)
	{
	Game.Weather.LaunchEarthquake(x,y);
	return 1;
	}

int FnShakeFree(C4Thread *cthr, int x, int y, int rad)
	{
	Game.Landscape.ShakeFree(x,y,rad);
	return 1;
	}

int FnShakeObjects(C4Thread *cthr, int x, int y, int rad)
	{
	Game.ShakeObjects(x,y,rad);
	return 1;
	}

int FnDigFree(C4Thread *cthr, int x, int y, int rad, BOOL fRequest)
	{
	Game.Landscape.DigFree(x,y,rad,fRequest,cthr->cObj);
	return 1;
	}

int FnDigFreeRect(C4Thread *cthr, int iX, int iY, int iWdt, int iHgt, BOOL fRequest)
	{
	Game.Landscape.DigFreeRect(iX,iY,iWdt,iHgt,fRequest,cthr->cObj);
	return TRUE;
	}

int FnFreeRect(C4Thread *cthr, int iX, int iY, int iWdt, int iHgt)
	{
	Game.Landscape.ClearRect(iX,iY,iWdt,iHgt);
	return TRUE;
	}

BOOL FnPathFree(C4Thread *cthr, int iX1, int iY1, int iX2, int iY2)
	{
	return PathFree(iX1,iY1,iX2,iY2);
	}

BOOL FnSetTransferZone(C4Thread *cthr, int iX, int iY, int iWdt, int iHgt, C4Object *pObj)
	{
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	iX+=pObj->x; iY+=pObj->y;
	return Game.TransferZones.Set(iX,iY,iWdt,iHgt,pObj);
	}

int FnNot(C4Thread *cthr, int fCondition)
  {
  return !fCondition;
  } 

int FnOr(C4Thread *cthr, int fCon1, int fCon2, int fCon3, int fCon4, int fCon5)
  {
  return (fCon1 || fCon2 || fCon3 || fCon4 || fCon5);
  } 

int FnAnd(C4Thread *cthr, int fCon1, int fCon2)
  {
  return (fCon1 && fCon2);
  } 

int FnBitAnd(C4Thread *cthr, int iVal1, int iVal2)
	{
	return (iVal1 & iVal2);
	}

int FnEqual(C4Thread *cthr, int iVal1, int iVal2)
  {
  return (iVal1==iVal2);
  }

int FnLessThan(C4Thread *cthr, int iVal1, int iVal2)
  {
  return (iVal1<iVal2);
  }

int FnGreaterThan(C4Thread *cthr, int iVal1, int iVal2)
  {
  return (iVal1>iVal2);
  }

int FnSum(C4Thread *cthr, int iVal1, int iVal2, int iVal3, int iVal4)
  {
  return (iVal1+iVal2+iVal3+iVal4);
  }

int FnSub(C4Thread *cthr, int iVal1, int iVal2, int iVal3, int iVal4)
  {
  return (iVal1-iVal2-iVal3-iVal4);
  }

int FnAbs(C4Thread *cthr, int iVal)
  {
  return Abs(iVal);
  }

int FnMul(C4Thread *cthr, int iVal1, int iVal2)
  {
  return (iVal1*iVal2);
  }

int FnDiv(C4Thread *cthr, int iVal1, int iVal2)
  {
  if (!iVal2) return 0;
  if (iVal2==-1) return (int)(0u-(unsigned int)iVal1); /* port: INT_MIN/-1 is a processor exception on x86 */
  return (iVal1/iVal2);
  }

int FnMod(C4Thread *cthr, int iVal1, int iVal2)
  {
  if (!iVal2 || (iVal2==-1)) return 0; /* port: -1 see Div */
  return (iVal1%iVal2);
  }

const double pi = 3.141592654;

int FnSin(C4Thread *cthr, int iAngle, int iRadius)
	{
	return (int) (iRadius * PortSin( 2.0*pi*iAngle/360.0 )); /* port: was sin */
	}

int FnCos(C4Thread *cthr, int iAngle, int iRadius)
	{
	return (int) (iRadius * PortCos( 2.0*pi*iAngle/360.0 )); /* port: was cos */
	}

int FnSqrt(C4Thread *cthr, int iValue)
	{
	if (iValue<0) return 0; /* port: NaN to int differs between processors (network sync); VC6 gave 0 */
	return (int) sqrt((double)iValue);
	}

int FnAngle(C4Thread *cthr, int iX1, int iY1, int iX2, int iY2)
	{
	int iAngle;

	iAngle = (int) ( 180.0 * PortAtan2( Abs(iY1-iY2), Abs(iX1-iX2) ) / pi ); /* port: was atan2 */

	if (iX2>iX1 )
		{
		if (iY2<iY1) iAngle = 90-iAngle;
		else iAngle = 90+iAngle;
		}
	else
		{
		if (iY2<iY1) iAngle = 270+iAngle;
		else iAngle = 270-iAngle;
		}

	return iAngle;
	}

int FnMin(C4Thread *cthr, int iVal1, int iVal2)
  {  
  return Min(iVal1,iVal2);
  }

int FnMax(C4Thread *cthr, int iVal1, int iVal2)
  {  
  return Max(iVal1,iVal2);
  }

int FnDistance(C4Thread *cthr, int iX1, int iY1, int iX2, int iY2)
	{
	return Distance(iX1,iY1,iX2,iY2);
	}

int FnObjectDistance(C4Thread *cthr, C4Object *pObj2, C4Object *pObj)
	{
	if (!pObj) pObj=cthr->cObj; if (!pObj || !pObj2) return 0;
	return Distance(pObj->x,pObj->y,pObj2->x,pObj2->y);
	}

int FnObjectNumber(C4Thread *cthr, C4Object *pObj)
	{
	if (!pObj) pObj=cthr->cObj; if (!pObj) return 0;
	return pObj->Number;
	}

C4Object* FnObject(C4Thread *cthr, int iNumber)
	{
	return Game.Objects.ObjectPointer(iNumber);
	}

BOOL FnShowInfo(C4Thread *cthr, C4Object *pObj)
	{
	if (!cthr->cObj) return FALSE;
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
	return cthr->cObj->ActivateMenu(C4MN_Info,0,0,0,pObj);
	}

int FnBoundBy(C4Thread *cthr, int iVal, int iRange1, int iRange2)
  {
  return BoundBy(iVal,iRange1,iRange2);
  }

int FnInside(C4Thread *cthr, int iVal, int iRange1, int iRange2)
  {
  return Inside(iVal,iRange1,iRange2);
  }

int FnSEqual(C4Thread *cthr, const char *szString1, const char *szString2)
  {
  SCopy(FnStringPar(szString1),pscOSTR);
  return SEqual(pscOSTR,FnStringPar(szString2));
  }

int FnRandom(C4Thread *cthr, int iRange)
  {
  return Random(iRange);
  }

int FnSafeRandom(C4Thread *cthr, int iRange)
  {
  return SafeRandom(iRange);
  }

int FnSetVar(C4Thread *cthr, int iVarIndex, int iValue)
  {
  if (!Inside(iVarIndex,0,C4ThreadMaxVar-1)) return FALSE;
  cthr->Variable[iVarIndex]=iValue;
  return iValue;
  }

int FnIncVar(C4Thread *cthr, int iVarIndex)
  {
  if (!Inside(iVarIndex,0,C4ThreadMaxVar-1)) return FALSE;
  cthr->Variable[iVarIndex]++;
  return cthr->Variable[iVarIndex];
  }

int FnDecVar(C4Thread *cthr, int iVarIndex)
  {
  if (!Inside(iVarIndex,0,C4ThreadMaxVar-1)) return FALSE;
  cthr->Variable[iVarIndex]--;
  return cthr->Variable[iVarIndex];
  }

int FnVar(C4Thread *cthr, int iVarIndex)
  {
  if (!Inside(iVarIndex,0,C4ThreadMaxVar-1)) return FALSE;
  return cthr->Variable[iVarIndex];
  }

int FnSetGlobal(C4Thread *cthr, int iVarIndex, int iValue)
  {
  if (!Inside(iVarIndex,0,C4MaxGlobal-1)) return FALSE;
  Game.Script.Global[iVarIndex]=iValue;
  return iValue;
  }

int FnGlobal(C4Thread *cthr, int iVarIndex)
  {
  if (!Inside(iVarIndex,0,C4MaxGlobal-1)) return FALSE;
  return Game.Script.Global[iVarIndex];
  }

int FnSetLocal(C4Thread *cthr, int iVarIndex, int iValue, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  if (!Inside(iVarIndex,0,C4MaxVariable-1)) return FALSE;
  pObj->Local[iVarIndex]=iValue;
  return iValue;
  }

int FnLocal(C4Thread *cthr, int iVarIndex, C4Object *pObj)
  {
	if (!pObj) pObj=cthr->cObj; if (!pObj) return FALSE;
  if (!Inside(iVarIndex,0,C4MaxVariable-1)) return FALSE;
  return pObj->Local[iVarIndex];
  }

int FnPar(C4Thread *cthr, int iParIndex)
  {
  if (!Inside(iParIndex,0,C4ThreadMaxPar-1)) return FALSE;
  return cthr->Parameter[iParIndex];
  }

int FnCall(C4Thread *cthr, const char *szFunction,
           int par0, int par1, int par2, int par3, int par4,
					 int par5, int par6, int par7, int par8, int par9)
  {
  if (!szFunction) return FALSE;
  if (!cthr->cObj) return NULL;
  return cthr->cObj->Call(FnStringPar(szFunction),par0,par1,par2,par3,par4,par5,par6,par7,par8,par9);
  }

int FnObjectCall(C4Thread *cthr, 
                 C4Object *pObj, const char *szFunction,
								 int par0, int par1, int par2, int par3, int par4,
								 int par5, int par6, int par7, int par8, int par9)
  {
  if (!pObj || !szFunction) return FALSE;
	// Make failsafe
	char szFunc2[500+1]; sprintf(szFunc2,"~%s",FnStringPar(szFunction));
	// Call
  return pObj->Call(cthr,szFunc2,par0,par1,par2,par3,par4,par5,par6,par7,par8,par9);
  }

int FnDefinitionCall(C4Thread *cthr, 
										 C4ID idID, const char *szFunction,
										 int par0, int par1, int par2, int par3, int par4,
										 int par5, int par6, int par7, int par8, int par9)
  {
  if (!idID || !szFunction) return FALSE;
	// Make failsafe
	char szFunc2[500+1]; sprintf(szFunc2,"~%s",FnStringPar(szFunction));
	// Get definition
	C4Def *pDef;
	if (!(pDef=C4Id2Def(idID))) return FALSE;
	// Call
  return pDef->Script.Call(cthr,szFunc2,par0,par1,par2,par3,par4,par5,par6,par7,par8,par9);
  }

int FnGameCall(C4Thread *cthr, 
               const char *szFunction,
							 int par0, int par1, int par2, int par3, int par4,
							 int par5, int par6, int par7, int par8, int par9)
  {
  if (!szFunction) return FALSE;
	// Make failsafe
	char szFunc2[500+1]; sprintf(szFunc2,"~%s",FnStringPar(szFunction));
	// Call
  return Game.Script.Call(cthr,szFunc2,par0,par1,par2,par3,par4,par5,par6,par7,par8,par9);
  }

int FnEditCursor()
	{
	return C4ValueFromObj(Console.EditCursor.GetTarget()); /* port: object handle */
	}

BOOL FnResort(C4Thread *cthr, C4Object *pObj)
	{
  if (!pObj) pObj=cthr->cObj; 
	// Resort single object
	if (pObj)
		pObj->Resort();
	// Resort object list
	else
		Game.Objects.SortByCategory();
	return TRUE;
	}

int FnC4D_All()        { return C4D_All;						 }
int FnC4D_StaticBack() { return C4D_StaticBack;      }
int FnC4D_Structure()  { return C4D_Structure;       }
int FnC4D_Vehicle()    { return C4D_Vehicle;         }
int FnC4D_Living()     { return C4D_Living;          }
int FnC4D_Object()     { return C4D_Object;					 }
int FnC4D_Knowledge()  { return C4D_SelectKnowledge; }
int FnC4D_Goal()			 { return C4D_Goal;						 }
int FnC4D_Rule()			 { return C4D_Rule;						 }

int FnCOMD_None()      { return COMD_None;      }
int FnCOMD_Stop()      { return COMD_Stop;      }
int FnCOMD_Up()        { return COMD_Up;        }
int FnCOMD_UpRight()   { return COMD_UpRight;   }
int FnCOMD_Right()     { return COMD_Right;     }
int FnCOMD_DownRight() { return COMD_DownRight; }
int FnCOMD_Down()      { return COMD_Down;      }
int FnCOMD_DownLeft()  { return COMD_DownLeft;  }
int FnCOMD_Left()      { return COMD_Left;      }
int FnCOMD_UpLeft()    { return COMD_UpLeft ;   }

int FnDIR_Left()       { return DIR_Left;       }
int FnDIR_Right()      { return DIR_Right;      }

int FnOCF_Prey()							{ return OCF_Prey;							}
int FnOCF_Living()						{ return OCF_Living;						}
int FnOCF_Edible()						{ return OCF_Edible;						}
int FnOCF_Collectible()				{ return OCF_Carryable;					}
int FnOCF_Container()					{ return OCF_Container;					}
int FnOCF_NotContained()			{ return OCF_NotContained;			}
int FnOCF_Fullcon()						{ return OCF_FullCon;						}
int FnOCF_CrewMember()				{ return OCF_CrewMember;				}
int FnOCF_Grab()							{ return OCF_Grab;							}
int FnOCF_OnFire()						{ return OCF_OnFire;						}
int FnOCF_Chop()	    				{ return OCF_Chop;							}
int FnOCF_Construct()					{ return OCF_Construct;					}
int FnOCF_InLiquid()					{ return OCF_InLiquid;					}
int FnOCF_InSolid()						{ return OCF_InSolid;						}
int FnOCF_InFree()						{ return OCF_InFree;						}
int FnOCF_Available()					{ return OCF_Available;					}
int FnOCF_PowerConsumer()			{ return OCF_PowerConsumer;			}
int FnOCF_PowerSupply()				{ return OCF_PowerSupply;				}
int FnOCF_AttractLightning()	{ return OCF_AttractLightning;	}

C4Object* FnAnyContainer()		{ return ANY_CONTAINER;	}
C4Object* FnNoContainer()			{ return NO_CONTAINER;	}

//=========================== C4Script Function Map ===================================

/* port: #define MkFn (int (*)(...)) replaced by C4SCRIPT_FN (C4ScriptValue.h) */

C4ScriptFnDef C4ScriptFnMap[]={
  
  { "return",								C4SCRIPT_FN(Fn_return)          				,1},
  { "if",										C4SCRIPT_FN(Fn_if)              				,1},
  { "while",								C4SCRIPT_FN(Fn_while)           				,1},
  { "goto",									C4SCRIPT_FN(Fn_goto)            				,1},
  { "this",									C4SCRIPT_FN(Fn_this)            				,1},
  { "Or",										C4SCRIPT_FN(FnOr)               				,1},
  { "Not",									C4SCRIPT_FN(FnNot)              				,1},
  { "And",									C4SCRIPT_FN(FnAnd)              				,1},
  { "BitAnd",								C4SCRIPT_FN(FnBitAnd)           				,0},
  { "Sum",									C4SCRIPT_FN(FnSum)              				,1},
  { "Sub",									C4SCRIPT_FN(FnSub)              				,1},
  { "Abs",									C4SCRIPT_FN(FnAbs)              				,1},
  { "Min",									C4SCRIPT_FN(FnMin)              				,1},
  { "Max",									C4SCRIPT_FN(FnMax)              				,1},
  { "Mul",									C4SCRIPT_FN(FnMul)              				,1},
  { "Div",									C4SCRIPT_FN(FnDiv)              				,1},
  { "Mod",									C4SCRIPT_FN(FnMod)              				,1},
  { "Sin",									C4SCRIPT_FN(FnSin)              				,1},
  { "Cos",									C4SCRIPT_FN(FnCos)              				,1},
  { "Sqrt",									C4SCRIPT_FN(FnSqrt)             				,1},
  { "LessThan",							C4SCRIPT_FN(FnLessThan)         				,1},
  { "GreaterThan",					C4SCRIPT_FN(FnGreaterThan)      				,1},
  { "BoundBy",							C4SCRIPT_FN(FnBoundBy)          				,1},
  { "Inside",								C4SCRIPT_FN(FnInside)           				,1},
  { "Equal",								C4SCRIPT_FN(FnEqual)            				,1},
  { "SEqual",								C4SCRIPT_FN(FnSEqual)           				,1},
  { "Random",								C4SCRIPT_FN(FnRandom)           				,1},
  { "Var",									C4SCRIPT_FN(FnVar)              				,1},
  { "Par",									C4SCRIPT_FN(FnPar)              				,1},
  { "AssignVar",						C4SCRIPT_FN(FnSetVar)           				,0},
  { "SetVar",								C4SCRIPT_FN(FnSetVar)           				,1},
  { "IncVar",								C4SCRIPT_FN(FnIncVar)           				,1},
  { "DecVar",								C4SCRIPT_FN(FnDecVar)           				,1},
  { "SetGlobal",						C4SCRIPT_FN(FnSetGlobal)        				,1},
  { "Global",								C4SCRIPT_FN(FnGlobal)           				,1},
  { "SetLocal",							C4SCRIPT_FN(FnSetLocal)	       				,1},
  { "Local",								C4SCRIPT_FN(FnLocal)	           				,1},
  { "Explode",							C4SCRIPT_FN(FnExplode)          				,1},
  { "DoCon",								C4SCRIPT_FN(FnDoCon)            				,1},
  { "GetCon",								C4SCRIPT_FN(FnGetCon)            			,1},
  { "DoDamage",							C4SCRIPT_FN(FnDoDamage)            		,1},
  { "DoEnergy",							C4SCRIPT_FN(FnDoEnergy)         				,1},
  { "DoBreath",							C4SCRIPT_FN(FnDoBreath)         				,1},
  { "DoMagicEnergy",				C4SCRIPT_FN(FnDoMagicEnergy)    				,1},
  { "GetMagicEnergy",				C4SCRIPT_FN(FnGetMagicEnergy)    			,1},
  { "EnergyCheck",					C4SCRIPT_FN(FnEnergyCheck)      				,0},
  { "CheckEnergyNeedChain",	C4SCRIPT_FN(FnCheckEnergyNeedChain)		,0},
  { "GetEnergy",						C4SCRIPT_FN(FnGetEnergy)        				,1},
  { "Incinerate",						C4SCRIPT_FN(FnIncinerate)       				,1},
  { "Extinguish",						C4SCRIPT_FN(FnExtinguish)       				,1},
  { "OnFire",								C4SCRIPT_FN(FnOnFire)           				,1},
  { "Smoke",								C4SCRIPT_FN(FnSmoke)            				,1},
  { "Stuck",								C4SCRIPT_FN(FnStuck)            				,1},
  { "InLiquid",							C4SCRIPT_FN(FnInLiquid)         				,1},
  { "Bubble",								C4SCRIPT_FN(FnBubble)           				,1},
  { "GrabContents",					C4SCRIPT_FN(FnGrabContents)     				,0},
  { "Punch",								C4SCRIPT_FN(FnPunch)            				,1},
  { "Fling",								C4SCRIPT_FN(FnFling)            				,1},
  { "Jump",									C4SCRIPT_FN(FnJump)             				,1},
  { "SetAction",						C4SCRIPT_FN(FnSetAction)        				,1},
  { "SetActionData",				C4SCRIPT_FN(FnSetActionData)    				,0},
  { "ChangeDef",						C4SCRIPT_FN(FnChangeDef)								,1},
  { "GetAction",						C4SCRIPT_FN(FnGetAction)        				,1},
  { "GetActTime",						C4SCRIPT_FN(FnGetActTime)       				,1},
  { "GetOwner",							C4SCRIPT_FN(FnGetOwner)         				,1},
  { "GetMass",							C4SCRIPT_FN(FnGetMass)         				,1},
  { "GetBreath",						C4SCRIPT_FN(FnGetBreath)         			,1},
  { "GetX",									C4SCRIPT_FN(FnGetX)             				,1},
  { "GetY",									C4SCRIPT_FN(FnGetY)             				,1},
  { "GetBase",							C4SCRIPT_FN(FnGetBase)          				,1},
  { "GetMenu",							C4SCRIPT_FN(FnGetMenu)          				,0},
	{ "GetVertexNum",					C4SCRIPT_FN(FnGetVertexNum)     				,0},
	{ "GetVertex",						C4SCRIPT_FN(FnGetVertex)        				,0},
	{ "SetVertex",						C4SCRIPT_FN(FnSetVertex)        				,0},
	{ "AddVertex",						C4SCRIPT_FN(FnAddVertex)        				,0},
	{ "AnyContainer",					C4SCRIPT_FN(FnAnyContainer)        		,1},
	{ "NoContainer",					C4SCRIPT_FN(FnNoContainer)        			,1},
  { "GetController",				C4SCRIPT_FN(FnGetController)    				,1},
  { "GetPhase",							C4SCRIPT_FN(FnGetPhase)         				,1},
  { "SetPhase",							C4SCRIPT_FN(FnSetPhase)         				,1},
  { "GetCategory",					C4SCRIPT_FN(FnGetCategory)      				,1},
  { "GetOCF",								C4SCRIPT_FN(FnGetOCF)      						,1},
  { "SetAlive",							C4SCRIPT_FN(FnSetAlive)				 				,1},
  { "GetAlive",							C4SCRIPT_FN(FnGetAlive)				 				,1},
  { "GetDamage",						C4SCRIPT_FN(FnGetDamage)        				,1},
  { "CrewMember",						C4SCRIPT_FN(FnCrewMember)       				,0},
  { "ObjectSetAction",			C4SCRIPT_FN(FnObjectSetAction)  				,0},
  { "ComponentAll",					C4SCRIPT_FN(FnComponentAll)     				,0},
  { "SetComDir",						C4SCRIPT_FN(FnSetComDir)        				,1},
  { "GetComDir",						C4SCRIPT_FN(FnGetComDir)        				,1},
  { "SetDir",								C4SCRIPT_FN(FnSetDir)           				,1},
  { "GetDir",								C4SCRIPT_FN(FnGetDir)           				,1},
  { "SetEntrance",					C4SCRIPT_FN(FnSetEntrance)      				,1},
  { "GetEntrance",					C4SCRIPT_FN(FnGetEntrance)      				,1},
  { "SetCategory",					C4SCRIPT_FN(FnSetCategory)      				,1},
  { "Exit",									C4SCRIPT_FN(FnExit)             				,1},
  { "Enter",								C4SCRIPT_FN(FnEnter)            				,1},
  { "Split2Components",			C4SCRIPT_FN(FnSplit2Components) 				,1},
  { "SetCommand",						C4SCRIPT_FN(FnSetCommand)       				,1},
  { "AddCommand",						C4SCRIPT_FN(FnAddCommand)       				,1},
  { "AppendCommand",				C4SCRIPT_FN(FnAppendCommand)       		,1},
  { "GetCommand",						C4SCRIPT_FN(FnGetCommand)       				,1},
  { "GetDefinition",				C4SCRIPT_FN(FnGetDefinition)    				,1},
  { "ActIdle",							C4SCRIPT_FN(FnActIdle)          				,0},
  { "SetRDir",							C4SCRIPT_FN(FnSetRDir)          				,1},
  { "GetRDir",							C4SCRIPT_FN(FnGetRDir)          				,1},
  { "GetXDir",							C4SCRIPT_FN(FnGetXDir)          				,1},
  { "GetYDir",							C4SCRIPT_FN(FnGetYDir)          				,1},
  { "GetR",									C4SCRIPT_FN(FnGetR)		         				,1},
  { "GetName",							C4SCRIPT_FN(FnGetName)          				,1},
  { "GetDesc",							C4SCRIPT_FN(FnGetDesc)          				,1},
  { "GetPlayerName",				C4SCRIPT_FN(FnGetPlayerName)          	,1},
  { "SetXDir",							C4SCRIPT_FN(FnSetXDir)          				,1},
  { "SetYDir",							C4SCRIPT_FN(FnSetYDir)          				,1},
  { "SetR",									C4SCRIPT_FN(FnSetR)             				,1},
  { "SetOwner",							C4SCRIPT_FN(FnSetOwner)								,1},
  { "CreateObject",					C4SCRIPT_FN(FnCreateObject)						,1},
  { "MakeCrewMember",				C4SCRIPT_FN(FnMakeCrewMember)					,1},
  { "CreateContents",				C4SCRIPT_FN(FnCreateContents)					,1},
  { "ShiftContents",				C4SCRIPT_FN(FnShiftContents)						,0},
  { "ComposeContents",			C4SCRIPT_FN(FnComposeContents)					,1},
  { "CreateConstruction",		C4SCRIPT_FN(FnCreateConstruction)			,1},
  { "GetID",								C4SCRIPT_FN(FnGetID)										,1},
  { "Contents",							C4SCRIPT_FN(FnContents)								,1},
  { "ScrollContents",				C4SCRIPT_FN(FnScrollContents)					,0},
  { "Contained",						C4SCRIPT_FN(FnContained)								,1},
  { "ContentsCount",				C4SCRIPT_FN(FnContentsCount)						,1},
  { "FindContents",					C4SCRIPT_FN(FnFindContents)						,0},
  { "FindConstructionSite",	C4SCRIPT_FN(FnFindConstructionSite)		,0},
  { "FindOtherContents",		C4SCRIPT_FN(FnFindOtherContents)				,0},
  { "FindBase",							C4SCRIPT_FN(FnFindBase)								,1},
  { "PathFree",							C4SCRIPT_FN(FnPathFree)								,1},
  { "Sound",								C4SCRIPT_FN(FnSound)										,1},
  { "Music",								C4SCRIPT_FN(FnMusic)										,1},
  { "SoundLevel",						C4SCRIPT_FN(FnSoundLevel)							,0},
  { "DeathAnnounce",				C4SCRIPT_FN(FnDeathAnnounce)						,0},
  { "FindObject",						C4SCRIPT_FN(FnFindObject)							,1},
  { "ObjectCount",					C4SCRIPT_FN(FnObjectCount)							,1},
  { "ObjectCall",						C4SCRIPT_FN(FnObjectCall)							,1},
  { "GameCall",							C4SCRIPT_FN(FnGameCall)								,1},
  { "DefinitionCall",				C4SCRIPT_FN(FnDefinitionCall)					,1},
  { "AssignRemoval",				C4SCRIPT_FN(FnRemoveObject)						,0},
  { "RemoveObject",					C4SCRIPT_FN(FnRemoveObject)						,1},
  { "GetActionTarget",			C4SCRIPT_FN(FnGetActionTarget)					,1},
  { "Call",									C4SCRIPT_FN(FnCall)										,0},
  { "SetPlrView",						C4SCRIPT_FN(FnSetPlrView)							,1},
  { "SetPlrKnowledge",			C4SCRIPT_FN(FnSetPlrKnowledge)					,1},
  { "GetPlrKnowledge",			C4SCRIPT_FN(FnGetPlrKnowledge)					,1},
  { "SetPlrMagic",					C4SCRIPT_FN(FnSetPlrMagic)							,1},
  { "GetPlrMagic",					C4SCRIPT_FN(FnGetPlrMagic)							,1},
  { "GetPlrDownDouble",			C4SCRIPT_FN(FnGetPlrDownDouble)				,0},
  { "GetPlrView",						C4SCRIPT_FN(FnGetPlrView)							,0},
  { "GetWealth",						C4SCRIPT_FN(FnGetWealth)								,1},
  { "SetWealth",						C4SCRIPT_FN(FnSetWealth)								,1},
  { "SetComponent",					C4SCRIPT_FN(FnSetComponent)						,1},
  { "GetComponent",					C4SCRIPT_FN(FnGetComponent)						,1},
  { "DoScore",							C4SCRIPT_FN(FnDoScore)									,1},
  { "GetScore",							C4SCRIPT_FN(FnGetScore)								,1},
  { "GetPlrValue",					C4SCRIPT_FN(FnGetPlrValue)							,1},
  { "GetPlrValueGain",			C4SCRIPT_FN(FnGetPlrValueGain)					,1},
  { "SetPlrShowControl",		C4SCRIPT_FN(FnSetPlrShowControl)				,0},
  { "SetPlrShowControlPos",	C4SCRIPT_FN(FnSetPlrShowControlPos)		,0},
  { "SetPlrShowCommand",		C4SCRIPT_FN(FnSetPlrShowCommand)				,0},
  { "GetWind",							C4SCRIPT_FN(FnGetWind)									,1},
  { "SetWind",							C4SCRIPT_FN(FnSetWind)									,1},
  { "SetSkyFade",						C4SCRIPT_FN(FnSetSkyFade)							,1},
  { "SetSkyColor",					C4SCRIPT_FN(FnSetSkyColor)							,1},
  { "GetSkyColor",					C4SCRIPT_FN(FnGetSkyColor)							,1},
  { "GetTemperature",				C4SCRIPT_FN(FnGetTemperature)					,1},
  { "SetTemperature",				C4SCRIPT_FN(FnSetTemperature)					,1},
  { "LaunchLightning",			C4SCRIPT_FN(FnLaunchLightning)					,1},
  { "LaunchVolcano",				C4SCRIPT_FN(FnLaunchVolcano)						,1},
  { "LaunchEarthquake",			C4SCRIPT_FN(FnLaunchEarthquake)				,1},
  { "ShakeFree",						C4SCRIPT_FN(FnShakeFree)								,1},
  { "ShakeObjects",					C4SCRIPT_FN(FnShakeObjects)						,0},
  { "DigFree",							C4SCRIPT_FN(FnDigFree)									,1},
  { "FreeRect",							C4SCRIPT_FN(FnFreeRect)								,1},
  { "DigFreeRect",					C4SCRIPT_FN(FnDigFreeRect)							,1},
  { "CastPXS",							C4SCRIPT_FN(FnCastPXS)									,1},
  { "CastObjects",					C4SCRIPT_FN(FnCastObjects)							,1},
  { "Hostile",							C4SCRIPT_FN(FnHostile)									,1},
  { "SetHostility",					C4SCRIPT_FN(FnSetHostility)						,1},
	{ "PlaceVegetation",			C4SCRIPT_FN(FnPlaceVegetation)					,1},
	{ "PlaceAnimal",					C4SCRIPT_FN(FnPlaceAnimal)							,1},
	{ "GameOver",							C4SCRIPT_FN(FnGameOver)								,1},
	{ "Message",							C4SCRIPT_FN(FnMessage)									,1},
	{ "Log",									C4SCRIPT_FN(FnLog)											,1},
	{ "Format",								C4SCRIPT_FN(FnFormat)									,1},
	{ "C4Id",									C4SCRIPT_FN(FnC4Id)										,1},
	{ "ScriptGo",							C4SCRIPT_FN(FnScriptGo)								,1},
	{ "GetHiRank",						C4SCRIPT_FN(FnGetHiRank)								,1},
	{ "GetCrew",							C4SCRIPT_FN(FnGetCrew)									,1},
	{ "GetCrewCount",					C4SCRIPT_FN(FnGetCrewCount)						,1},
	{ "GetPlayerCount",				C4SCRIPT_FN(FnGetPlayerCount)					,1},
	{ "EliminatePlayer",			C4SCRIPT_FN(FnEliminatePlayer)					,1},
	{ "GetCursor",						C4SCRIPT_FN(FnGetCursor)								,1},
	{ "GetCaptain",						C4SCRIPT_FN(FnGetCaptain)							,1},
	{ "SetCursor",						C4SCRIPT_FN(FnSetCursor)								,1},
	{ "SelectCrew",						C4SCRIPT_FN(FnSelectCrew)							,1},
	{ "GetSelectCount",				C4SCRIPT_FN(FnGetSelectCount)					,0},
	{ "ForcePosition",				C4SCRIPT_FN(FnForcePosition)						,1},
	{ "SetPosition",					C4SCRIPT_FN(FnSetPosition)							,1},
	{ "ExtractLiquid",				C4SCRIPT_FN(FnExtractLiquid)						,0},
	{ "ExtractMaterialAmount",C4SCRIPT_FN(FnExtractMaterialAmount)		,0},
	{ "GetMaterial",					C4SCRIPT_FN(FnGetMaterial)							,1},
	{ "GetMaterialCount",			C4SCRIPT_FN(FnGetMaterialCount)				,1},
	{ "GBackSolid",						C4SCRIPT_FN(FnGBackSolid)							,1},
	{ "GBackSemiSolid",       C4SCRIPT_FN(FnGBackSemiSolid)					,1},
	{ "GBackLiquid",					C4SCRIPT_FN(FnGBackLiquid)							,1},
	{ "Material",							C4SCRIPT_FN(FnMaterial)								,1},
	{ "BlastObjects",					C4SCRIPT_FN(FnBlastObjects)						,1},
	{ "InsertMaterial",				C4SCRIPT_FN(FnInsertMaterial)					,1},
	{ "DrawVolcanoBranch",		C4SCRIPT_FN(FnDrawVolcanoBranch)				,0},
	{ "ObjectInsertMaterial",	C4SCRIPT_FN(FnObjectInsertMaterial)		,0},
	{ "ObjectExtractLiquid",	C4SCRIPT_FN(FnObjectExtractLiquid)			,0},
	{ "FlameConsumeMaterial",	C4SCRIPT_FN(FnFlameConsumeMaterial)		,0},
	{ "LandscapeWidth",				C4SCRIPT_FN(FnLandscapeWidth)					,1},
	{ "LandscapeHeight",			C4SCRIPT_FN(FnLandscapeHeight)					,1},
	{ "EditCursor",						C4SCRIPT_FN(FnEditCursor)							,0},
	{ "Resort",								C4SCRIPT_FN(FnResort)									,0},
	{ "CreateMenu",						C4SCRIPT_FN(FnCreateMenu)							,1},
	{ "AddMenuItem",					C4SCRIPT_FN(FnAddMenuItem)							,1},
	{ "SelectMenuItem",				C4SCRIPT_FN(FnSelectMenuItem)					,1},
	{ "SetSolidMask",					C4SCRIPT_FN(FnSetSolidMask)						,1},
	{ "SetGravity",						C4SCRIPT_FN(FnSetGravity)							,1},
	{ "GetGravity",						C4SCRIPT_FN(FnGetGravity)							,1},
	{ "SetSeason",						C4SCRIPT_FN(FnSetSeason)								,1},
	{ "GetSeason",						C4SCRIPT_FN(FnGetSeason)								,1},
	{ "SetClimate",						C4SCRIPT_FN(FnSetClimate)							,1},
	{ "GetClimate",						C4SCRIPT_FN(FnGetClimate)							,1},
	{ "Distance",							C4SCRIPT_FN(FnDistance)								,1},
	{ "ObjectDistance",				C4SCRIPT_FN(FnObjectDistance)					,1},
	{ "GetValue",							C4SCRIPT_FN(FnGetValue)								,1},
	{ "GetRank",							C4SCRIPT_FN(FnGetRank)									,1},
	{ "Value",								C4SCRIPT_FN(FnValue)										,1},
	{ "Angle",								C4SCRIPT_FN(FnAngle)										,1},
	{ "GetHomebaseMaterial",	C4SCRIPT_FN(FnGetHomebaseMaterial)			,1},
	{ "DoHomebaseMaterial",		C4SCRIPT_FN(FnDoHomebaseMaterial)			,1},
	{ "GainMissionAccess",		C4SCRIPT_FN(FnGainMissionAccess)				,1},
	{ "SetPhysical",					C4SCRIPT_FN(FnSetPhysical)							,1},
	{ "GetPhysical",					C4SCRIPT_FN(FnGetPhysical)							,1},
	{ "ResetPhysical",				C4SCRIPT_FN(FnResetPhysical)						,1},
	{ "SetTransferZone",			C4SCRIPT_FN(FnSetTransferZone)					,0},
 
  { "C4D_All",							C4SCRIPT_FN(FnC4D_All)									,1},
  { "C4D_StaticBack",				C4SCRIPT_FN(FnC4D_StaticBack)   				,1},
  { "C4D_Structure",				C4SCRIPT_FN(FnC4D_Structure)						,1},
  { "C4D_Vehicle",					C4SCRIPT_FN(FnC4D_Vehicle)      				,1},
  { "C4D_Living",						C4SCRIPT_FN(FnC4D_Living)       				,1},
  { "C4D_Object",						C4SCRIPT_FN(FnC4D_Object)       				,1},
  { "C4D_Knowledge",				C4SCRIPT_FN(FnC4D_Knowledge)       		,1},
  { "C4D_Goal",							C4SCRIPT_FN(FnC4D_Goal)								,1},
  { "C4D_Rule",							C4SCRIPT_FN(FnC4D_Rule)								,1},

  { "COMD_None",						C4SCRIPT_FN(FnCOMD_None)        				,1},
  { "COMD_Stop",						C4SCRIPT_FN(FnCOMD_Stop)        				,1},
  { "COMD_Up",							C4SCRIPT_FN(FnCOMD_Up)          				,1},
  { "COMD_UpRight",					C4SCRIPT_FN(FnCOMD_UpRight)     				,1},
  { "COMD_Right",						C4SCRIPT_FN(FnCOMD_Right)       				,1},
  { "COMD_DownRight",				C4SCRIPT_FN(FnCOMD_DownRight)   				,1},
  { "COMD_Down",						C4SCRIPT_FN(FnCOMD_Down)        				,1},
  { "COMD_DownLeft",				C4SCRIPT_FN(FnCOMD_DownLeft)    				,1},
  { "COMD_Left",						C4SCRIPT_FN(FnCOMD_Left)        				,1},
  { "COMD_UpLeft",					C4SCRIPT_FN(FnCOMD_UpLeft)      				,1},

  { "DIR_Left",							C4SCRIPT_FN(FnDIR_Left)				 				,1},
  { "DIR_Right",						C4SCRIPT_FN(FnDIR_Right)        				,1},

  { "OCF_Prey",							C4SCRIPT_FN(FnOCF_Prey)         				,1},
  { "OCF_Construct",				C4SCRIPT_FN(FnOCF_Construct)         	,1},
  { "OCF_CrewMember",				C4SCRIPT_FN(FnOCF_CrewMember)   				,1},
  { "OCF_Grab",							C4SCRIPT_FN(FnOCF_Grab)         				,1},
  { "OCF_Fullcon",					C4SCRIPT_FN(FnOCF_Fullcon)      				,1},
  { "OCF_Chop",							C4SCRIPT_FN(FnOCF_Chop)         				,1},
  { "OCF_OnFire",						C4SCRIPT_FN(FnOCF_OnFire)       				,1},
  { "OCF_Living",						C4SCRIPT_FN(FnOCF_Living)       				,1},
  { "OCF_Collectible",			C4SCRIPT_FN(FnOCF_Collectible)  				,1},
  { "OCF_Container",				C4SCRIPT_FN(FnOCF_Container)	  				,1},
  { "OCF_NotContained",			C4SCRIPT_FN(FnOCF_NotContained) 				,1},
  { "OCF_Edible",						C4SCRIPT_FN(FnOCF_Edible)       				,1},
  { "OCF_InLiquid",					C4SCRIPT_FN(FnOCF_InLiquid)       			,0},
  { "OCF_InSolid",					C4SCRIPT_FN(FnOCF_InSolid)       			,0},
  { "OCF_InFree",						C4SCRIPT_FN(FnOCF_InFree)       				,0},
  { "OCF_Available",				C4SCRIPT_FN(FnOCF_Available)       		,1},
  { "OCF_PowerSupply",			C4SCRIPT_FN(FnOCF_PowerSupply)       	,1},
  { "OCF_PowerConsumer",		C4SCRIPT_FN(FnOCF_PowerConsumer)       ,1},
  { "OCF_AttractLightning", C4SCRIPT_FN(FnOCF_AttractLightning)		,1},

  { "Object",								C4SCRIPT_FN(FnObject)				 					,0},
  { "ObjectNumber",					C4SCRIPT_FN(FnObjectNumber)				 		,0},
  { "ShowInfo",							C4SCRIPT_FN(FnShowInfo)								,0},

	{ NULL, NULL, 0 }
	
  };

