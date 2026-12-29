/* Copyright (C) 1998-2000  Matthes Bender  RedWolf Design */

/* A structure for handling 256-color bitmap files */

#pragma pack( push, def_pack )

#pragma pack(1)

class CBitmap256Info
	{
	public:
		CBitmap256Info();
	public:
		BITMAPFILEHEADER Head;
		BITMAPINFOHEADER Info;
		RGBQUAD Colors[256];
	public:
		void Default();
		void Set(int iWdt, int iHgt, BYTE *bypPalette);
		BOOL Valid();
		int FileBitsOffset();
	};

#pragma pack( pop, def_pack )

/* port: on-disk layout must not depend on the compiler/platform */
static_assert(sizeof(CBitmap256Info)==14+40+256*4, "CBitmap256Info layout");

