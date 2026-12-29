/* Copyright (C) 1998-2000  Matthes Bender  RedWolf Design */

/* A wrapper to a tcp/ip stream that sends and receives packets */

#include <C4Include.h>

/* port: skstream replaced by PortSocket */
#include <PlatformSocket.h>
#include <PlatformThread.h>

/* port: client names become parts of filenames and of lists separated by ';' */
void PortSafeClientName(char *szName)
	{
	for (char *c=szName; *c; c++)
		if (((unsigned char)*c)<32 || strchr("\\/:*?\"<>|;%",*c)) *c='_';
	if (szName[0]=='.') szName[0]='_';
	if (!szName[0]) { szName[0]='_'; szName[1]=0; }
	}

C4Stream::C4Stream()
	{
	Default();
	}

C4Stream::C4Stream(PortSocket *pnStream)
	{
	pStream = pnStream;	
	SCopy("LocalUnknown",LocalName);
	SCopy("LocalAddressUnknown",LocalAddress);
	SCopy("PeerUnknown",PeerName);
	SCopy("PeerAddressUnknown",PeerAddress);
	PacketSend=0;
	PacketReceive=0;
	iRecovery=0;
	}

C4Stream::~C4Stream()
	{
	Clear();
	}

void C4Stream::Default()
	{
	pStream = new PortSocket; /* port */	
	SCopy("LocalUnknown",LocalName);
	SCopy("LocalAddressUnknown",LocalAddress);
	SCopy("PeerUnknown",PeerName);
	SCopy("PeerAddressUnknown",PeerAddress);
	PacketSend=0;
	PacketReceive=0;
	iRecovery=0;
	}

void C4Stream::Clear()
	{
	if (pStream) delete pStream; pStream=NULL;
	}

int C4Stream::Connect(const char *szName, int iRole, const char *szAddress, C4Stream **ppAccept, int iPort)
	{
	C4Packet Packet;
	
	// Set local name (local address is told by client)
	SCopy(szName,LocalName,256);
	
	// Connect
	switch (iRole)
		{
		
		case C4STRM_Server:
			// Connect
			pStream->Open(szAddress, iPort, PortSocket::Server); /* port */
			if (!pStream->IsOpen()) return C4STRM_NoOpen;
			// Receive the client's name
			if (ReceivePacket(C4PK_MyName,Packet)!=C4STRM_Ok) return C4STRM_ReceiveError;
			SCopy((const char*)Packet.Data,PeerName,256); PortSafeClientName(PeerName); /* port: untrusted */
			// Receive used local address
			if (ReceivePacket(C4PK_YourAddress,Packet)!=C4STRM_Ok) return C4STRM_ReceiveError;
			SCopy((const char*)Packet.Data,LocalAddress,256);
			// Send name
			Packet.Set(C4PK_MyName,(BYTE*)LocalName,SLen(LocalName));
			if (PutPacket(Packet)!=C4STRM_Ok) return C4STRM_SendError;
			break;
		
		case C4STRM_Client:								
			// Connect
			pStream->Open(szAddress, iPort, PortSocket::Client); /* port */
			if (!pStream->IsOpen()) return C4STRM_NoOpen;
			// Send name
			Packet.Set(C4PK_MyName,(BYTE*)LocalName,SLen(LocalName));
			if (PutPacket(Packet)!=C4STRM_Ok) return C4STRM_SendError;
			// Tell host his own address
			Packet.Set(C4PK_YourAddress,(BYTE*)GetPeerAddress(),SLen(GetPeerAddress()));
			if (PutPacket(Packet)!=C4STRM_Ok) return C4STRM_SendError;
			// Receive the host's name
			if (ReceivePacket(C4PK_MyName,Packet)!=C4STRM_Ok) return C4STRM_ReceiveError;
			SCopy((const char*)Packet.Data,PeerName,256); PortSafeClientName(PeerName); /* port: untrusted */
			break;

		case C4STRM_Listener:
			// Need pointer
			if (!ppAccept) return C4STRM_InvalidParameters;
			*ppAccept=NULL;
			// Create stream socket if necessary
			if (!pStream->HasSocket()) pStream->Create(iPort); /* port */
			if (!pStream->HasSocket()) return C4STRM_NoSocket;
			// Listen and accept new stream
			PortSocket *pNewStream; /* port */
			pStream->Listen(&pNewStream);
			if (!pNewStream) return C4STRM_NoListen;
			// Create accepted stream
			*ppAccept = new C4Stream(pNewStream);
			(*ppAccept)->SetReadTimeout(C4STRM_HandshakeTimeout); /* port: a silent peer must not block the host thread */
			SCopy(szName,(*ppAccept)->LocalName,256);
			// Accepted stream: Receive the client's name
			if ((*ppAccept)->ReceivePacket(C4PK_MyName,Packet)!=C4STRM_Ok) return C4STRM_ReceiveError;
			SCopy((const char*)Packet.Data,(*ppAccept)->PeerName,256); PortSafeClientName((*ppAccept)->PeerName); /* port: untrusted */
			// Accepted stream: Receive used local address
			if ((*ppAccept)->ReceivePacket(C4PK_YourAddress,Packet)!=C4STRM_Ok) return C4STRM_ReceiveError;
			SCopy((const char*)Packet.Data,(*ppAccept)->LocalAddress,256);
			// Accepted stream: Send name
			Packet.Set(C4PK_MyName,(BYTE*)((*ppAccept)->LocalName),SLen((*ppAccept)->LocalName));
			if ((*ppAccept)->PutPacket(Packet)!=C4STRM_Ok) return C4STRM_SendError;
			break;

		}

	// Success
	return C4STRM_Ok;
	}

const char *C4Stream::GetPeerAddress()
	{
	return pStream->GetPeerAddress(PeerAddress,256); /* port */
	}

const char *C4Stream::GetPeerName()
	{
	return PeerName;
	}

const char *C4Stream::GetLocalName()
	{
	return LocalName;
	}

const char *C4Stream::GetLocalAddress()
	{
	return LocalAddress;
	}

int C4Stream::GetPort()
	{
	return pStream->GetPeerPort(); /* port */
	}

void C4Stream::Close()
	{
	pStream->Close(); /* port */
	}

void C4Stream::Reset()
	{
	Clear(); Default();
	}

/* port: wire header is explicit: "C4PK\0", then Type, Size, Number as 32 bit
 * little endian (17 bytes, identical to the original #pragma pack(1) memory image). */
const int C4STRM_WireHeaderSize = 5+4+4+4;

static void DecodeHeader(const BYTE *pb, C4PacketHeader *pHdr, char *szHead)
	{
	memcpy(szHead,pb,5); szHead[4]=0;
	pHdr->Type = (int) PortGetLE32(pb+5);
	pHdr->Size = (int) PortGetLE32(pb+9);
	pHdr->Number = (int) PortGetLE32(pb+13);
	}

int C4Stream::GetPacket(C4Packet &rPacket)
	{
	rPacket.Reset();
	// Get header
	BYTE bHdr[C4STRM_WireHeaderSize];
	if (!pStream->Good()) return C4STRM_NoGood;
	if (!pStream->Read(bHdr,C4STRM_WireHeaderSize)) return C4STRM_NoGood;
	// Check header
	iRecovery = 0; // Reset recovery flag
	if (memcmp(bHdr,C4PK_Head,5)!=0)
		if (!CrapRecovery(bHdr))
			return C4STRM_NoPacket;
	char szHead[5];
	DecodeHeader(bHdr,&rPacket,szHead);
	// Check size (untrusted)
	if (rPacket.Size<0 || rPacket.Size>C4STRM_MaxPacketSize) { rPacket.Size=0; return C4STRM_DataError; }
	// Get data
	if (rPacket.Size)
		{
		if (!(rPacket.Data = new BYTE [rPacket.Size+1])) return C4STRM_NoMemory;
		rPacket.OwnData=TRUE;
		if (!pStream->Read(rPacket.Data,rPacket.Size)) return C4STRM_DataError;
		// Append zero
		rPacket.Data[rPacket.Size]=0;
		}
	// Check reception order
	if (rPacket.Number != PacketReceive++) return C4STRM_OutOfOrder;
	// Success
	return C4STRM_Ok;
	}

int C4Stream::PutPacket(C4Packet &rPacket, void (*fnPrcs)(int))
	{
	// Stamp packet
	rPacket.Number = PacketSend++;
	// Put packet header
	if (!pStream->Good()) return C4STRM_NoGood;
	BYTE bHdr[C4STRM_WireHeaderSize];
	memcpy(bHdr,C4PK_Head,5);
	PortPutLE32(bHdr+5,(unsigned int) rPacket.Type);
	PortPutLE32(bHdr+9,(unsigned int) rPacket.Size);
	PortPutLE32(bHdr+13,(unsigned int) rPacket.Number);
	if (!pStream->Write(bHdr,C4STRM_WireHeaderSize)) return C4STRM_NoGood;
	// Put data (in blocks for progress reporting)
	if (rPacket.Size>0)
		{
		if (!rPacket.Data) return C4STRM_NoData;
		const int iBlock=16384;
		for (int iPos=0; iPos<rPacket.Size; iPos+=iBlock)
			{
			int iChunk = rPacket.Size-iPos; if (iChunk>iBlock) iChunk=iBlock;
			if (!pStream->Write(rPacket.Data+iPos,iChunk)) return C4STRM_NoGood;
			if (fnPrcs) fnPrcs(100*iPos/rPacket.Size+1);
			}
		}
	// Success
	if (!pStream->Flush()) return C4STRM_SendError;
	return C4STRM_Ok;
	}

const char *C4Stream::ResultText(int iResult)
	{
	switch (iResult)
		{
		case C4STRM_Ok: return "No error";
		case C4STRM_NoGood: return "No good";
		case C4STRM_NoPacket: return "No packet";
		case C4STRM_NoData: return "No data";
		case C4STRM_NoMemory: return "No memory";
		case C4STRM_DataError: return "Data error";
		case C4STRM_SendError: return "Send error";
		case C4STRM_ReceiveError: return "Receive error";
		case C4STRM_OutOfOrder: return "Packet out of order";
		case C4STRM_NoOpen: return "Stream not open";
		case C4STRM_Break: return "Break";
		case C4STRM_WrongPacket: return "Incorrect packet type received";
		case C4STRM_NoFile: return "File error";
		case C4STRM_DataMismatch: return "Data mismatch";
		case C4STRM_NoSocket: return "No socket";
		case C4STRM_InvalidParameters: return "Invalid parameters";
		case C4STRM_NoListen: return "No listen";
		}
	return "Undefined result";
	}

int C4Stream::ReceivePacket(int iType, C4Packet &rPacket)
	{
	int iResult;
	// Get packet
	if ((iResult=GetPacket(rPacket))!=C4STRM_Ok) return iResult;
	// Check packet type
	if (rPacket.Type!=iType) return C4STRM_WrongPacket;
	// Success
	return C4STRM_Ok;
	}

int C4Stream::SendFile(const char *szFilename, int iType, void (*fnPrcs)(int))
	{
	int iResult;
	C4Packet Packet;
	// Send filename
	Packet.Set(C4PK_Filename,(BYTE*)GetFilename(szFilename),SLen(GetFilename(szFilename)));
	if ((iResult=PutPacket(Packet))!=C4STRM_Ok) return iResult;
	// Send file
	if (!Packet.Load(iType,szFilename)) return C4STRM_NoFile;
	if ((iResult=PutPacket(Packet,fnPrcs))!=C4STRM_Ok) return iResult;
	// Success
	return C4STRM_Ok;
	}

int C4Stream::ReceiveFile(char *sPath, int iType)
	{
	int iResult;
	C4Packet Packet;
	if (!sPath) return C4STRM_NoData;
	// Receive filename
	if ((iResult=ReceivePacket(C4PK_Filename,Packet))!=C4STRM_Ok) return iResult;
	/* port: filename comes from the peer (untrusted): strip any directory part,
	 * refuse empty/dot names and overlong paths (callers pass _MAX_PATH buffers) */
	const char *szName = (const char *) Packet.Data;
	if (!szName) return C4STRM_DataMismatch;
	for (const char *cp = szName; *cp; cp++) if (*cp=='\\' || *cp=='/' || *cp==':') szName = cp+1;
	if (!szName[0] || SEqual(szName,".") || SEqual(szName,"..")) return C4STRM_DataMismatch;
	if (SLen(sPath) + 1 + SLen(szName) > _MAX_PATH) return C4STRM_DataMismatch;
	if (sPath[0]) AppendBackslash(sPath); SAppend(szName,sPath);
	// Receive file
	if ((iResult=ReceivePacket(iType,Packet))!=C4STRM_Ok) return iResult;
	EraseItem(sPath); // Overwrite any old duplicate
	if (!Packet.Save(sPath)) return C4STRM_NoFile;
	// Success
	return C4STRM_Ok;
	}

int C4Stream::GetLastError()
	{
	return pStream->GetLastError(); /* port */
	}

int C4Stream::SendInteger(int iFlagType, int iValue)
	{
	int iResult;
	C4Packet Packet;
	BYTE bValue[4]; PortPutLE32(bValue,(unsigned int) iValue); /* port: explicit little endian */
	Packet.Set(iFlagType, bValue, 4);
	if ((iResult=PutPacket(Packet))!=C4STRM_Ok) return iResult;
	return C4STRM_Ok;
	}

int C4Stream::ReceiveInteger(int iFlagType, int &riValue)
	{
	int iResult;
	C4Packet Packet;
	if ((iResult=ReceivePacket(iFlagType,Packet))!=C4STRM_Ok) return iResult;
	if (!Packet.Data || (Packet.Size!=sizeof (int))) return C4STRM_DataMismatch;
	riValue = (int) PortGetLE32(Packet.Data); /* port */
	return C4STRM_Ok;
	}

BOOL C4Stream::CrapRecovery(BYTE *pbHeader)
	{
	// Header was received and is incorrect.
	// Try to advance bytes until header id is matched.
	for (iRecovery=0; iRecovery<C4STRM_MaxRecovery; iRecovery++)
		{
		// Get next byte from stream
		BYTE bNext;
		if (!pStream->Good() || !pStream->Read(&bNext,1)) return FALSE;
		// Move first header byte to recovery buffer
		RecoveryBuffer[iRecovery] = pbHeader[0];
		// Shift header data by one byte (overlapping)
		memmove( pbHeader, pbHeader+1, C4STRM_WireHeaderSize - 1 );
		// Put next byte to end of header
		pbHeader[C4STRM_WireHeaderSize - 1] = bNext;
		// Check match
		if (memcmp(pbHeader,C4PK_Head,5)==0) { iRecovery++; return TRUE; }
		}
	// Unable to match
	return FALSE;
	}

BOOL C4Stream::GetRecovery(char *sData)
	{
	// Write recovery data to string 
	sData[0]=0;
	for (int cnt=0; cnt<iRecovery; cnt++)
		sprintf(sData+SLen(sData),"%02X ",RecoveryBuffer[cnt]);
	// Return signal
	return (iRecovery!=0);
	}

BOOL C4Stream::Readable()
	{
	if (!pStream) return FALSE;
	return pStream->IsReadable(); /* port */
	}

BOOL C4Stream::Writeable()
	{
	if (!pStream) return FALSE;
	return pStream->IsWriteable(); /* port */
	}

/* port: maximum time without data while a packet is read */
void C4Stream::SetReadTimeout(int iMilliseconds)
	{
	if (pStream) pStream->SetReadTimeout(iMilliseconds);
	}

BOOL C4Stream::Good()
	{
	if (!pStream) return FALSE;
	return pStream->Good(); /* port: was is_open; also false after I/O error/EOF */
	}