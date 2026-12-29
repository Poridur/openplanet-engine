/* Copyright (C) 1998-2000  Matthes Bender  RedWolf Design */

/* Control packets contain all player input in the message queue */

struct C4ControlPlayerControl
	{
	int Player;
	int Com;
	int Data;
	};

class C4ControlPlayerCommand
	{
	public:
		int Player;
		int Command;
		int X,Y;
		int Target;
		int Target2;
		int Data;
		int AddMode;
	public:
		void Execute();
	};

struct C4ControlSetHostility
	{
	int Player;
	int Opponent;
	int Hostility;
	};

class C4ControlSyncCheck
	{
	public:
		C4ControlSyncCheck();
	public:
		int ControlTime; // (do not compare)
		int Frame;
		int Random3;
		int RandomCount;
		int AllCrewPosX;
		int PXSCount;
		int MassMoverIndex;
		int ObjectCount;
		int ObjectEnumerationIndex;
	public:
		void Set();
		void Execute();
	};

const int C4MaxControlMessage = 1024; /* port: longest message taken from a client */
const int C4MaxWirePath = 260; /* port: Win32 MAX_PATH; fixed length in network packets (original wire format) */

struct C4ControlJoinPlayer
	{
	char Filename[C4MaxWirePath+1]; /* port: was _MAX_PATH (platform dependent) */
	int AtClient;
	char AtClientName[C4MaxTitle+1];
	};

class C4ControlJoinClient
	{
	public:
		C4ControlJoinClient();
	public:
		char Name[C4MaxTitle+1];
		uint32_t StreamID; /* port: was C4Stream *pStream (4 bytes on Win32 wire); host-local stream handle */
	public:
		void Default();
		void Clear();
		void Execute();
		static uint32_t RegisterStream(C4Stream *pStream); /* port */
		static C4Stream *TakeStream(uint32_t iStreamID); /* port */
	};

static_assert(sizeof(C4ControlPlayerControl) == 12, "wire format");     /* port */
static_assert(sizeof(C4ControlPlayerCommand) == 32, "wire format");     /* port */
static_assert(sizeof(C4ControlSetHostility) == 12, "wire format");      /* port */
static_assert(sizeof(C4ControlSyncCheck) == 36, "wire format");         /* port */
static_assert(sizeof(C4ControlJoinPlayer) == 784, "wire format");       /* port: as Win32 original */
static_assert(sizeof(C4ControlJoinClient) == 520, "wire format");       /* port: as Win32 original */

class C4ControlPacket: public C4Packet
	{
	public:
		void Execute();
	};

class C4Control: public C4Packet
	{
	public:
		C4Control();
		~C4Control();
	public:
		void Clear();
		void Default();
		void Execute();
		BOOL AddJoinPlayer(const char *szFilename);
		BOOL AddMessage(const char *szMessage);
		BOOL AddPlayerControl(int iPlayer, int iCom, int iData=0);		
		BOOL AddPlayerSelection(int iPlayer, C4ObjectList &rList);
		BOOL AddSetSyncRate(int iRate);
		BOOL AddSetControlRate(int iRate);
		BOOL AddJoinClient(C4Stream *pStream);
		BOOL AddSyncCheck();
		BOOL AddRemoveClient(int iClient, const char *szName);
		BOOL AddRemovePlayer(int iPlayer);
		BOOL AddSurrenderPlayer(int iPlayer);
		BOOL AddSetHostility(int iPlayer, int iOpponent, int iHostility);
		BOOL AddPlayerCommand(int iPlayer, int iCommand, int iX, int iY, C4Object *pTarget, C4Object *pTarget2=NULL, int iData=0, int iAddMode=C4P_Command_Set);
		BOOL AddControlTime();
		int AddClientControl(C4Packet &rControl, int iClient, const char *szClientName); /* port */
	};

class C4ControlQueue: public C4PacketQueue  
	{
	public:
		C4ControlQueue();
		~C4ControlQueue();
	public:
		BOOL Load(C4Group &hGroup);
		BOOL Save(C4Group &hGroup);
	};




