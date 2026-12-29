/* OpenPlanet Engine - developer mode UI (SDL3 + Dear ImGui)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 * Concept: see ConsoleUI.h. */
#include "ConsoleUI.h"
#include <PlatformWindow.h>
#include <PlatformInput.h>
#include "../frontend/FeScript.h"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <algorithm>
#include <atomic>
#include <deque>
#include <math.h>

HWND PortComponentEditorHandle();

/* ========================================================================= text ====== */

static const unsigned short Cp1252High[32] = {
	0x20AC,0x0081,0x201A,0x0192,0x201E,0x2026,0x2020,0x2021,0x02C6,0x2030,0x0160,0x2039,0x0152,0x008D,0x017D,0x008F,
	0x0090,0x2018,0x2019,0x201C,0x201D,0x2022,0x2013,0x2014,0x02DC,0x2122,0x0161,0x203A,0x0153,0x009D,0x017E,0x0178 };

std::string PortCp1252ToUtf8(const char *szText)
	{
	std::string s;
	if (!szText) return s;
	for (const unsigned char *p = (const unsigned char *) szText; *p; p++)
		{
		unsigned int c = *p;
		if (c >= 0x80 && c < 0xA0) c = Cp1252High[c - 0x80];
		if (c < 0x80) s += (char) c;
		else if (c < 0x800) { s += (char) (0xC0 | (c >> 6)); s += (char) (0x80 | (c & 0x3F)); }
		else { s += (char) (0xE0 | (c >> 12)); s += (char) (0x80 | ((c >> 6) & 0x3F)); s += (char) (0x80 | (c & 0x3F)); }
		}
	return s;
	}

std::string PortUtf8ToCp1252(const char *szText)
	{
	std::string s;
	if (!szText) return s;
	const unsigned char *p = (const unsigned char *) szText;
	while (*p)
		{
		unsigned int c; int n;
		if (*p < 0x80) { c = *p; n = 1; }
		else if ((*p & 0xE0) == 0xC0) { c = *p & 0x1F; n = 2; }
		else if ((*p & 0xF0) == 0xE0) { c = *p & 0x0F; n = 3; }
		else { c = *p & 0x07; n = 4; }
		int i;
		for (i = 1; i < n && p[i]; i++) c = (c << 6) | (p[i] & 0x3F);
		p += i;
		if (c < 0x80 || (c >= 0xA0 && c <= 0xFF)) { s += (char) c; continue; }
		char ch = '?';
		for (int k = 0; k < 32; k++) if (Cp1252High[k] == c) { ch = (char) (0x80 + k); break; }
		s += ch;
		}
	return s;
	}

/* ======================================================================== state ====== */

namespace
	{
	struct ViewportUI
		{
		HWND hWnd = nullptr;
		std::string Caption;            /* UTF-8 */
		std::string Key;                /* ImGui window id (saved position) */
		SDL_Texture *Tex = nullptr;
		int TexW = 0, TexH = 0;
		int Zoom = 1;
		int LastX = -1, LastY = -1; WPARAM LastMK = 0;
		bool Pressed[2] = { false, false };
		float ExpScrollX = -1, ExpScrollY = -1;
		ImVec2 ImgMin = ImVec2(0, 0), ImgMax = ImVec2(0, 0); /* last frame, window points */
		};

	struct UIState
		{
		bool Running = false, InFrame = false;
		HWND hWnd = nullptr;
		SDL_Window *Win = nullptr;
		SDL_Renderer *Ren = nullptr;
		PortEventFilterFn PrevFilter = nullptr;
		std::string IniPath;
		Uint64 LastFrame = 0;
		bool ForceFrame = false;
		std::deque<std::function<void()>> Deferred;
		/* console */
		std::vector<std::string> Log;
		bool LogScroll = true;
		std::string StatusFrame, StatusScript, StatusTime, StatusCursor, Caption;
		std::vector<std::string> ConsoleFns, PropertyFns;
		char Input[4096] = "", PropInput[4096] = "";
		std::string PendingInput;
		std::vector<std::string> History; int HistoryPos = -1;
		bool FocusInput = false, FocusPropInput = false;
		/* windows */
		std::string PropertyText;
		std::vector<ViewportUI> Viewports;
		HWND FocusViewport = nullptr;
		bool WantText = false;
		bool ToolsDirty = true;
		SDL_Texture *PreviewTex = nullptr;
		bool OpenContext = false;
		int PopCombo = 0;
		bool ShowDefs = false;
		char DefFilter[64] = "";
		int DefCategory = 0;
		C4ID SelectedDef = 0;
		C4ComponentHost *EditHost = nullptr;
		std::string EditText;
		bool LastGameOpen = false;
		std::string ShotName;
		};
	UIState S;

	bool English() { return SEqualNoCase(Config.General.Language, "US"); }
	const char *L(const char *szDE, const char *szEN) { return English() ? szEN : szDE; }
	std::string R(WORD id) { return PortCp1252ToUtf8(LoadResStr(id)); }
	std::string U(const char *sz) { return PortCp1252ToUtf8(sz); }

	void Post(WORD idCommand)
		{
		if (Console.hDialog) PostMessage(Console.hDialog, WM_COMMAND, idCommand, 0);
		}

	ViewportUI *FindViewportUI(HWND hWnd)
		{
		for (ViewportUI &v : S.Viewports) if (v.hWnd == hWnd) return &v;
		return nullptr;
		}

	bool ViewportAlive(HWND hWnd) { return hWnd && Game.GraphicsSystem.GetViewport(hWnd); }

	/* menu item that posts a console command (WM_COMMAND with the original id) */
	void CommandItem(const std::string &sLabel, WORD idCommand, bool fEnabled = true, const char *szShortcut = nullptr)
		{
		if (ImGui::MenuItem(sLabel.c_str(), szShortcut, false, fEnabled)) Post(idCommand);
		}

	int HistoryCallback(ImGuiInputTextCallbackData *pData)
		{
		if (pData->EventFlag != ImGuiInputTextFlags_CallbackHistory || S.History.empty()) return 0;
		int iPos = S.HistoryPos;
		if (pData->EventKey == ImGuiKey_UpArrow) iPos = iPos < 0 ? (int) S.History.size() - 1 : SDL_max(0, iPos - 1);
		else if (pData->EventKey == ImGuiKey_DownArrow) iPos = iPos < 0 ? -1 : (iPos + 1 >= (int) S.History.size() ? -1 : iPos + 1);
		if (iPos == S.HistoryPos) return 0;
		S.HistoryPos = iPos;
		pData->DeleteChars(0, pData->BufTextLen);
		if (iPos >= 0) pData->InsertChars(0, S.History[iPos].c_str());
		return 0;
		}

	int StringResizeCallback(ImGuiInputTextCallbackData *pData)
		{
		if (pData->EventFlag == ImGuiInputTextFlags_CallbackResize)
			{
			std::string *pStr = (std::string *) pData->UserData;
			pStr->resize(pData->BufTextLen);
			pData->Buf = (char *) pStr->c_str();
			}
		return 0;
		}

	/* script input line with function list (combo box of the original) */
	bool ScriptInput(const char *szId, char *szBuf, size_t iSize, const std::vector<std::string> &rFns, bool &rFocus, bool fHistory)
		{
		ImGuiStyle &st = ImGui::GetStyle();
		float fOk = ImGui::CalcTextSize("OK").x + st.FramePadding.x * 2;
		float fArrow = ImGui::GetFrameHeight();
		ImGui::PushID(szId);
		ImGui::SetNextItemWidth(-(fOk + fArrow + st.ItemSpacing.x * 2));
		if (rFocus) { ImGui::SetKeyboardFocusHere(); rFocus = false; }
		ImGuiInputTextFlags f = ImGuiInputTextFlags_EnterReturnsTrue;
		if (fHistory) f |= ImGuiInputTextFlags_CallbackHistory;
		bool fSubmit = ImGui::InputText("##in", szBuf, iSize, f, fHistory ? HistoryCallback : nullptr);
		ImGui::SameLine(0, st.ItemSpacing.x);
		ImGui::SetNextWindowSizeConstraints(ImVec2(260, 0), ImVec2(FLT_MAX, 420));
		if (ImGui::BeginCombo("##fns", nullptr, ImGuiComboFlags_NoPreview | ImGuiComboFlags_PopupAlignLeft))
			{
			for (const std::string &sFn : rFns)
				{
				if (sFn == "----------") { ImGui::Separator(); continue; }
				std::string s = U(sFn.c_str());
				if (ImGui::Selectable(s.c_str())) { SDL_strlcpy(szBuf, s.c_str(), iSize); rFocus = true; }
				}
			ImGui::EndCombo();
			}
		ImGui::SameLine(0, st.ItemSpacing.x);
		if (ImGui::Button("OK")) fSubmit = true;
		ImGui::PopID();
		return fSubmit;
		}

	/* ImGui::Begin, keeping the window inside the work area (main window resized,
	   layout saved with a bigger window) */
	bool BeginKept(const char *szName, bool *pOpen = nullptr, ImGuiWindowFlags iFlags = 0)
		{
		ImGuiWindow *pWin = ImGui::FindWindowByName(szName);
		ImGuiViewport *pMain = ImGui::GetMainViewport();
		if (pWin && !pWin->Collapsed && pWin->WasActive)
			{
			ImVec2 a = pMain->WorkPos, b = ImVec2(pMain->WorkPos.x + pMain->WorkSize.x, pMain->WorkPos.y + pMain->WorkSize.y);
			ImVec2 sz = pWin->Size, pos = pWin->Pos;
			bool fSize = false;
			if (!(iFlags & ImGuiWindowFlags_AlwaysAutoResize))
				{
				if (sz.x > b.x - a.x) { sz.x = SDL_max(100.0f, b.x - a.x); fSize = true; }
				if (sz.y > b.y - a.y) { sz.y = SDL_max(80.0f, b.y - a.y); fSize = true; }
				}
			ImVec2 np(SDL_max(a.x, SDL_min(pos.x, b.x - sz.x)), SDL_max(a.y, SDL_min(pos.y, b.y - sz.y)));
			if (fSize) ImGui::SetNextWindowSize(sz);
			if (np.x != pos.x || np.y != pos.y) ImGui::SetNextWindowPos(np);
			}
		return ImGui::Begin(szName, pOpen, iFlags);
		}

	enum { ICON_PLAY, ICON_PAUSE };

	bool IconButton(const char *szId, int iIcon, bool fSelected, bool fEnabled, const char *szTip)
		{
		float h = ImGui::GetFrameHeight();
		ImGui::BeginDisabled(!fEnabled);
		if (fSelected) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
		bool fPressed = ImGui::Button(szId, ImVec2(h * 1.4f, h));
		if (fSelected) ImGui::PopStyleColor();
		ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
		ImVec2 c((a.x + b.x) / 2, (a.y + b.y) / 2);
		float r = h * 0.28f;
		ImU32 col = ImGui::GetColorU32(ImGuiCol_Text);
		ImDrawList *dl = ImGui::GetWindowDrawList();
		if (iIcon == ICON_PLAY) dl->AddTriangleFilled(ImVec2(c.x - r * 0.8f, c.y - r), ImVec2(c.x - r * 0.8f, c.y + r), ImVec2(c.x + r, c.y), col);
		else { dl->AddRectFilled(ImVec2(c.x - r, c.y - r), ImVec2(c.x - r * 0.25f, c.y + r), col); dl->AddRectFilled(ImVec2(c.x + r * 0.25f, c.y - r), ImVec2(c.x + r, c.y + r), col); }
		ImGui::EndDisabled();
		if (szTip && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("%s", szTip);
		return fPressed;
		}

	bool ToggleButton(const char *szLabel, bool fSelected, bool fEnabled, const char *szTip = nullptr)
		{
		ImGui::BeginDisabled(!fEnabled);
		if (fSelected) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
		bool fPressed = ImGui::Button(szLabel);
		if (fSelected) ImGui::PopStyleColor();
		ImGui::EndDisabled();
		if (szTip && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("%s", szTip);
		return fPressed;
		}

	void ApplyStyle(float fScale)
		{
		ImGuiStyle &st = ImGui::GetStyle();
		ImGui::StyleColorsDark();
		st.WindowRounding = 5; st.FrameRounding = 3; st.GrabRounding = 3; st.PopupRounding = 4; st.TabRounding = 3;
		st.WindowPadding = ImVec2(7, 7); st.FramePadding = ImVec2(6, 4); st.ItemSpacing = ImVec2(7, 5);
		ImVec4 *c = st.Colors;
		/* warm tones like the start menu */
		c[ImGuiCol_WindowBg] = ImVec4(0.11f, 0.09f, 0.07f, 0.97f);
		c[ImGuiCol_ChildBg] = ImVec4(0.08f, 0.07f, 0.05f, 1.00f);
		c[ImGuiCol_PopupBg] = ImVec4(0.13f, 0.11f, 0.08f, 0.98f);
		c[ImGuiCol_MenuBarBg] = ImVec4(0.17f, 0.13f, 0.09f, 1.00f);
		c[ImGuiCol_TitleBg] = ImVec4(0.20f, 0.14f, 0.08f, 1.00f);
		c[ImGuiCol_TitleBgActive] = ImVec4(0.42f, 0.27f, 0.10f, 1.00f);
		c[ImGuiCol_TitleBgCollapsed] = ImVec4(0.20f, 0.14f, 0.08f, 0.80f);
		c[ImGuiCol_FrameBg] = ImVec4(0.24f, 0.18f, 0.12f, 1.00f);
		c[ImGuiCol_FrameBgHovered] = ImVec4(0.36f, 0.26f, 0.15f, 1.00f);
		c[ImGuiCol_FrameBgActive] = ImVec4(0.46f, 0.32f, 0.16f, 1.00f);
		c[ImGuiCol_Button] = ImVec4(0.33f, 0.23f, 0.12f, 1.00f);
		c[ImGuiCol_ButtonHovered] = ImVec4(0.55f, 0.37f, 0.15f, 1.00f);
		c[ImGuiCol_ButtonActive] = ImVec4(0.78f, 0.52f, 0.18f, 1.00f);
		c[ImGuiCol_Header] = ImVec4(0.45f, 0.30f, 0.13f, 0.80f);
		c[ImGuiCol_HeaderHovered] = ImVec4(0.58f, 0.39f, 0.16f, 0.90f);
		c[ImGuiCol_HeaderActive] = ImVec4(0.75f, 0.50f, 0.18f, 1.00f);
		c[ImGuiCol_CheckMark] = ImVec4(0.96f, 0.75f, 0.32f, 1.00f);
		c[ImGuiCol_SliderGrab] = ImVec4(0.86f, 0.62f, 0.25f, 1.00f);
		c[ImGuiCol_SliderGrabActive] = ImVec4(0.96f, 0.75f, 0.32f, 1.00f);
		c[ImGuiCol_Separator] = ImVec4(0.40f, 0.30f, 0.18f, 0.60f);
		c[ImGuiCol_ResizeGrip] = ImVec4(0.55f, 0.37f, 0.15f, 0.30f);
		c[ImGuiCol_ResizeGripHovered] = ImVec4(0.70f, 0.48f, 0.18f, 0.70f);
		c[ImGuiCol_ResizeGripActive] = ImVec4(0.90f, 0.62f, 0.22f, 0.90f);
		c[ImGuiCol_Border] = ImVec4(0.40f, 0.30f, 0.18f, 0.50f);
		c[ImGuiCol_Text] = ImVec4(0.96f, 0.92f, 0.84f, 1.00f);
		c[ImGuiCol_TextDisabled] = ImVec4(0.55f, 0.50f, 0.44f, 1.00f);
		st.ScaleAllSizes(fScale);
		st.FontScaleDpi = fScale;
		st.FontSizeBase = 15.0f;
		}
	}

/* ===================================================================== lifecycle ===== */

HWND PortConsoleUI::CreateConsoleWindow()
	{
	if (S.Running) return S.hWnd;
	int iW = 1280, iH = 800;
	if (const char *szSize = SDL_getenv("OPENPLANET_WINDOW_SIZE"))
		{
		int a = 0, b = 0;
		if (SDL_sscanf(szSize, "%dx%d", &a, &b) == 2 && a >= 400 && b >= 300) { iW = a; iH = b; }
		}
	HWND hWnd = PortCreateMainWindow("OpenPlanet Engine", iW, iH, false);
	if (!hWnd || !hWnd->Window || !hWnd->Renderer) { if (hWnd) PortDestroyMainWindow(hWnd); return NULL; }
	S = UIState();
	S.hWnd = hWnd; S.Win = hWnd->Window; S.Ren = hWnd->Renderer;
	S.StatusFrame = "Frame: 0"; S.StatusScript = "Script: 0"; S.StatusTime = "00:00:00 (0 FPS)";
	/* the start menu window may come back fullscreen or small */
	int iCurW = 0, iCurH = 0;
	SDL_GetWindowSize(S.Win, &iCurW, &iCurH);
	if (iCurW < 900 || iCurH < 600 || SDL_getenv("OPENPLANET_WINDOW_SIZE")) { SDL_SetWindowSize(S.Win, iW, iH); SDL_SetWindowPosition(S.Win, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED); }
	SDL_SetWindowMinimumSize(S.Win, 640, 420);
	SDL_SetWindowTitle(S.Win, "OpenPlanet Engine");
	SDL_ShowWindow(S.Win);
	SDL_RaiseWindow(S.Win);
	SDL_SetRenderVSync(S.Ren, 0);
	SDL_SetRenderLogicalPresentation(S.Ren, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
	SDL_ShowCursor();

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO &io = ImGui::GetIO();
	/* window layout is kept like the registry entries of the original (StoreWindowPosition) */
	char szPath[_MAX_PATH + 1];
	S.IniPath = std::string(PortPath(PortGetConfigDir(), szPath)) + "editor.ini";
	io.IniFilename = S.IniPath.c_str();
	float fScale = SDL_GetDisplayContentScale(SDL_GetDisplayForWindow(S.Win));
	if (fScale <= 0) fScale = 1;
	ApplyStyle(fScale);
	io.Fonts->AddFontDefaultVector();
	ImGui_ImplSDL3_InitForSDLRenderer(S.Win, S.Ren);
	ImGui_ImplSDLRenderer3_Init(S.Ren);

	/* one frame for the bars only: the work area of the other windows is known from the start */
	ImGui_ImplSDLRenderer3_NewFrame();
	ImGui_ImplSDL3_NewFrame();
	ImGui::NewFrame();
	{ float fBar = 0; DrawMenuBar(); DrawToolBar(0, fBar); DrawStatusBar(); }
	ImGui::EndFrame();

	S.PrevFilter = PortGetEventFilter();
	PortSetEventFilter(EventFilter);
	S.Running = true;
	/* scripted tests (OPENPLANET_MENU_SCRIPT) also drive the developer mode */
	SDL_GetWindowSize(S.Win, &iCurW, &iCurH);
	FeScriptSetWindow(SDL_GetWindowID(S.Win), iCurW, iCurH);
	FeScriptStart();
	return hWnd;
	}

void PortConsoleUI::Shutdown()
	{
	if (!S.Running) return;
	for (ViewportUI &v : S.Viewports) if (v.Tex) SDL_DestroyTexture(v.Tex);
	if (S.PreviewTex) SDL_DestroyTexture(S.PreviewTex);
	ImGui_ImplSDLRenderer3_Shutdown();
	ImGui_ImplSDL3_Shutdown();
	ImGui::DestroyContext();
	PortSetEventFilter(S.PrevFilter);
	SDL_SetRenderScale(S.Ren, 1, 1);
	S = UIState();
	}

bool PortConsoleUI::Running() { return S.Running; }

void PortConsoleUI::Defer(std::function<void()> fn) { S.Deferred.push_back(std::move(fn)); }

void PortConsoleUI::GameReplacing() { S.LastGameOpen = false; }

/* ====================================================================== state in ===== */

void PortConsoleUI::AddLog(const char *szText)
	{
	std::string s = PortCp1252ToUtf8(szText);
	size_t iStart = 0;
	for (;;)
		{
		size_t i = s.find('\n', iStart);
		std::string sLine = s.substr(iStart, i == std::string::npos ? std::string::npos : i - iStart);
		if (!sLine.empty() && sLine.back() == '\r') sLine.pop_back();
		S.Log.push_back(sLine);
		if (i == std::string::npos) break;
		iStart = i + 1;
		}
	if (S.Log.size() > 20000) S.Log.erase(S.Log.begin(), S.Log.begin() + (S.Log.size() - 20000));
	S.LogScroll = true;
	/* long operations (opening a scenario) log their progress: show it */
	if (S.Running && !S.InFrame && SDL_GetTicks() - S.LastFrame > 250) { S.ForceFrame = true; Frame(); }
	}

void PortConsoleUI::SetStatus(int idCtrl, const char *szText)
	{
	std::string s = PortCp1252ToUtf8(szText);
	switch (idCtrl)
		{
		case IDC_STATICFRAME: S.StatusFrame = s; break;
		case IDC_STATICSCRIPT: S.StatusScript = s; break;
		case IDC_STATICTIME: S.StatusTime = s; break;
		case IDC_STATICCURSOR: S.StatusCursor = s; break;
		}
	}

void PortConsoleUI::SetCaption(const char *szText)
	{
	S.Caption = PortCp1252ToUtf8(szText);
	if (S.Win) SDL_SetWindowTitle(S.Win, (S.Caption + " - OpenPlanet Engine").c_str());
	}

void PortConsoleUI::SetInputFunctions(int idDlg, const std::vector<std::string> &rFunctions)
	{
	if (idDlg == IDD_CONSOLE) S.ConsoleFns = rFunctions; else S.PropertyFns = rFunctions;
	}

void PortConsoleUI::TakeInput(int idCtrl, char *szBuffer, int iMaxLen)
	{
	SCopy(S.PendingInput.c_str(), szBuffer, iMaxLen - 1);
	S.PendingInput.clear();
	}

void PortConsoleUI::SetPropertyText(const char *szText) { S.PropertyText = PortCp1252ToUtf8(szText); }
void PortConsoleUI::ToolsChanged() { S.ToolsDirty = true; }
void PortConsoleUI::PopCombo(int idCtrl) { S.PopCombo = idCtrl; }
void PortConsoleUI::OpenContextMenu() { S.OpenContext = true; }

void PortConsoleUI::EditComponent(C4ComponentHost *pHost)
	{
	if (!pHost) return;
	if (S.EditHost && S.EditHost != pHost && S.EditHost->hDialog == PortComponentEditorHandle()) S.EditHost->Close();
	S.EditHost = pHost;
	pHost->hDialog = PortComponentEditorHandle();
	std::string s = PortCp1252ToUtf8(pHost->Data ? pHost->Data : "");
	S.EditText.clear();
	for (char c : s) if (c != '\r') S.EditText += c;
	}

void PortConsoleUI::CloseComponentEditor()
	{
	if (S.EditHost && S.EditHost->hDialog == PortComponentEditorHandle()) S.EditHost->Close();
	S.EditHost = nullptr;
	}

void PortConsoleUI::AddViewport(HWND hWnd, const char *szCaption)
	{
	ViewportUI v;
	v.hWnd = hWnd;
	v.Caption = PortCp1252ToUtf8(szCaption);
	int n = 0;
	for (;;)
		{
		char szKey[300]; SDL_snprintf(szKey, sizeof(szKey), "vp_%s_%d", v.Caption.c_str(), n);
		bool fUsed = false;
		for (ViewportUI &o : S.Viewports) if (o.Key == szKey) fUsed = true;
		if (!fUsed) { v.Key = szKey; break; }
		n++;
		}
	S.Viewports.push_back(v);
	}

void PortConsoleUI::RemoveViewport(HWND hWnd)
	{
	for (size_t i = 0; i < S.Viewports.size(); i++)
		if (S.Viewports[i].hWnd == hWnd)
			{
			if (S.Viewports[i].Tex) SDL_DestroyTexture(S.Viewports[i].Tex);
			S.Viewports.erase(S.Viewports.begin() + i);
			break;
			}
	if (S.FocusViewport == hWnd) S.FocusViewport = nullptr;
	}

/* ======================================================================= dialogs ===== */

bool PortConsoleUI::ShowMessage(const char *szMessage, bool fQuery, bool fInfo)
	{
	std::string sMsg;
	for (char c : PortCp1252ToUtf8(szMessage)) if (c != '\r') sMsg += c;
	fprintf(stderr, "[Console] %s\n", sMsg.c_str());
	if (SDL_getenv("OPENPLANET_EDITOR_NODIALOGS")) return true;
	std::string sOK = R(IDS_BTN_OK), sCancel = R(IDS_BTN_CANCEL);
	SDL_MessageBoxButtonData Buttons[2];
	Buttons[0].flags = SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT; Buttons[0].buttonID = 1; Buttons[0].text = sOK.c_str();
	Buttons[1].flags = SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT; Buttons[1].buttonID = 0; Buttons[1].text = sCancel.c_str();
	SDL_MessageBoxData d; SDL_zero(d);
	d.flags = (fInfo ? SDL_MESSAGEBOX_INFORMATION : SDL_MESSAGEBOX_WARNING) | SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT;
	d.window = S.Win; d.title = "OpenPlanet Engine"; d.message = sMsg.c_str();
	d.numbuttons = fQuery ? 2 : 1; d.buttons = Buttons;
	int iButton = 1;
	if (!SDL_ShowMessageBox(&d, &iButton)) return true; /* no dialog possible (headless): like OK */
	return iButton == 1;
	}

namespace
	{
	struct FileDialogResult
		{
		std::atomic<int> Done{0};
		std::vector<std::string> Files;
		};

	void SDLCALL FileDialogCallback(void *pUser, const char *const *pFiles, int)
		{
		FileDialogResult *r = (FileDialogResult *) pUser;
		if (pFiles) for (int i = 0; pFiles[i]; i++) r->Files.push_back(pFiles[i]);
		r->Done = 1;
		}
	}

bool PortConsoleUI::FileSelect(char *sFilename, int iSize, const char *szFilter, DWORD dwFlags, bool fSave)
	{
	std::vector<std::string> Files;
	std::string sAnswer;
	if (FeScriptTakeFileAnswer(sAnswer))
		{
		/* scripted test: answer without dialog */
		if (!sAnswer.empty()) Files.push_back(sAnswer);
		}
	else
		{
		if (SDL_getenv("OPENPLANET_EDITOR_NODIALOGS")) return false;
		/* Win32 filter "Name\0*.a;*.b\0...\0\0" -> SDL filters "a;b" */
		std::vector<std::string> Names, Patterns;
		for (const char *p = szFilter; p && *p; )
			{
			std::string sName = p; p += sName.size() + 1;
			if (!*p) break;
			std::string sPat = p; p += sPat.size() + 1;
			std::string sOut;
			for (size_t i = 0; i < sPat.size(); i++)
				{
				if (sPat[i] == '*' || sPat[i] == '.') continue;
				sOut += sPat[i];
				}
			Names.push_back(PortCp1252ToUtf8(sName.c_str())); Patterns.push_back(sOut);
			}
		std::vector<SDL_DialogFileFilter> Filters;
		for (size_t i = 0; i < Names.size(); i++) Filters.push_back({ Names[i].c_str(), Patterns[i].c_str() });
		char szDefault[_MAX_PATH + 1] = "";
		if (sFilename[0]) PortPath(sFilename, szDefault);
		FileDialogResult r;
		const char *szLoc = szDefault[0] ? szDefault : nullptr;
		if (fSave) SDL_ShowSaveFileDialog(FileDialogCallback, &r, S.Win, Filters.data(), (int) Filters.size(), szLoc);
		else SDL_ShowOpenFileDialog(FileDialogCallback, &r, S.Win, Filters.data(), (int) Filters.size(), szLoc, (dwFlags & OFN_ALLOWMULTISELECT) != 0);
		/* modal like GetOpenFileName: wait, the game does not run meanwhile */
		bool fQuit = false;
		while (!r.Done)
			{
			SDL_Event ev;
			while (SDL_PollEvent(&ev)) if (ev.type == SDL_EVENT_QUIT) fQuit = true;
			SDL_Delay(10);
			}
		if (fQuit) { SDL_Event ev; SDL_zero(ev); ev.type = SDL_EVENT_QUIT; SDL_PushEvent(&ev); }
		Files = r.Files;
		}
	if (Files.empty()) return false;
	/* result in the GetOpenFileName format: one file, or folder\0name\0name\0\0 */
	std::vector<std::string> Internal;
	for (const std::string &f : Files)
		{
		char szBuf[_MAX_PATH + 1]; SCopy(f.c_str(), szBuf, _MAX_PATH);
		PortInternalPath(szBuf);
		Internal.push_back(szBuf);
		}
	std::string sOut;
	if (Internal.size() == 1) { sOut = Internal[0]; sOut += '\0'; }
	else
		{
		std::string sDir = Internal[0];
		size_t iSep = sDir.rfind('\\');
		sDir = iSep == std::string::npos ? std::string(".") : sDir.substr(0, iSep);
		sOut = sDir; sOut += '\0';
		for (const std::string &f : Internal) { sOut += GetFilename(f.c_str()); sOut += '\0'; }
		}
	sOut += '\0';
	if ((int) sOut.size() > iSize) return false;
	memcpy(sFilename, sOut.data(), sOut.size());
	return true;
	}

/* ===================================================================== events ======== */

bool PortConsoleUI::EventFilter(const SDL_Event &ev)
	{
	if (!S.Running) return S.PrevFilter ? S.PrevFilter(ev) : false;
	if (ev.type == FeScriptShotEvent())
		{
		char *sz = (char *) ev.user.data1;
		if (sz) { S.ShotName = sz; SDL_free(sz); }
		S.ForceFrame = true;
		return true;
		}
	if (FeScriptHandleEvent(ev)) return true; /* menu script test hook: resize */
	/* gamepads (players with gamepad control) and timers go the usual way */
	if (ev.type >= SDL_EVENT_JOYSTICK_AXIS_MOTION && ev.type < SDL_EVENT_FINGER_DOWN) return false;
	switch (ev.type)
		{
		case SDL_EVENT_QUIT:
			return false; /* WM_CLOSE to the console window: FileQuit */
		case SDL_EVENT_WINDOW_FOCUS_GAINED: case SDL_EVENT_WINDOW_FOCUS_LOST:
			ImGui_ImplSDL3_ProcessEvent(&ev);
			return false; /* WM_ACTIVATEAPP */
		case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP:
			{
			ImGui_ImplSDL3_ProcessEvent(&ev);
			PortInputProcessEvent(&ev); /* key state (GetKeyState) */
			/* keys go to the focused viewport window unless a text field has the focus */
			HWND hVp = S.FocusViewport;
			if (hVp && !S.WantText && ViewportAlive(hVp))
				{
				WORD vk = PortKeyToVK(ev.key);
				bool fAlt = (ev.key.mod & SDL_KMOD_ALT) != 0;
				if (vk)
					{
					if (ev.type == SDL_EVENT_KEY_DOWN) SendMessage(hVp, fAlt ? WM_SYSKEYDOWN : WM_KEYDOWN, vk, ev.key.repeat ? 0x40000001 : 1);
					else SendMessage(hVp, fAlt ? WM_SYSKEYUP : WM_KEYUP, vk, 0xC0000001);
					}
				}
			S.ForceFrame = true;
			return true;
			}
		case SDL_EVENT_DROP_FILE:
			{
			/* file dropped on a viewport (WM_DROPFILES): definitions create objects */
			for (ViewportUI &v : S.Viewports)
				if (ev.drop.x >= v.ImgMin.x && ev.drop.y >= v.ImgMin.y && ev.drop.x < v.ImgMax.x && ev.drop.y < v.ImgMax.y && ViewportAlive(v.hWnd))
					{
					char szFile[_MAX_PATH + 1]; SCopy(PortUtf8ToCp1252(ev.drop.data).c_str(), szFile, _MAX_PATH);
					PortInternalPath(szFile);
					PortDropFile d = { szFile, (int) ((ev.drop.x - v.ImgMin.x) / v.Zoom), (int) ((ev.drop.y - v.ImgMin.y) / v.Zoom) };
					SendMessage(v.hWnd, WM_DROPFILES, (WPARAM) &d, 0);
					break;
					}
			return true;
			}
		default:
			ImGui_ImplSDL3_ProcessEvent(&ev);
			if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN || ev.type == SDL_EVENT_MOUSE_BUTTON_UP || ev.type == SDL_EVENT_TEXT_INPUT) S.ForceFrame = true;
			return true;
		}
	}

/* ====================================================================== frame ======== */

void PortConsoleUI::UpdateViewportTextures()
	{
	for (ViewportUI &v : S.Viewports)
		{
		HWND h = v.hWnd;
		if (!h->Frame || h->TexWdt <= 0 || h->TexHgt <= 0) continue;
		if (!v.Tex || v.TexW != h->TexWdt || v.TexH != h->TexHgt)
			{
			if (v.Tex) SDL_DestroyTexture(v.Tex);
			v.Tex = SDL_CreateTexture(S.Ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, h->TexWdt, h->TexHgt);
			if (!v.Tex) continue;
			SDL_SetTextureScaleMode(v.Tex, SDL_SCALEMODE_NEAREST);
			v.TexW = h->TexWdt; v.TexH = h->TexHgt;
			}
		SDL_UpdateTexture(v.Tex, nullptr, h->Frame, h->TexWdt * 4);
		}
	}

/* C4ToolsDlg::UpdatePreview of the original, drawn into an own surface */
void PortConsoleUI::UpdateToolPreview()
	{
	S.ToolsDirty = false;
	C4ToolsDlg &T = Console.ToolsDlg;
	if (!T.hDialog || !Console.fGameOpen) return;
	const int iPrvWdt = 50, iPrvHgt = 50;
	SURFACE sfcPreview;
	if (!(sfcPreview = CreateSurface(iPrvWdt, iPrvHgt))) return;
	Engine.DDraw.DrawBox(sfcPreview, 0, 0, iPrvWdt - 1, iPrvHgt - 1, CGray4);
	BYTE bCol = Mat2PixCol(Game.Material.Get(T.Material));
	if (SEqual(T.Material, C4TLS_MatSky))
		Engine.DDraw.DefinePattern(Game.Landscape.Sky.Surface);
	else
		Engine.DDraw.DefinePattern(Game.TextureMap.GetTexture(T.Texture));
	if (Game.Landscape.Mode >= C4LSC_Static)
		Engine.DDraw.DrawCircle(sfcPreview, iPrvWdt / 2, iPrvHgt / 2, T.Grade, bCol);
	Engine.DDraw.NoPattern();
	if (!S.PreviewTex)
		{
		S.PreviewTex = SDL_CreateTexture(S.Ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, iPrvWdt, iPrvHgt);
		if (S.PreviewTex) SDL_SetTextureScaleMode(S.PreviewTex, SDL_SCALEMODE_NEAREST);
		}
	if (S.PreviewTex)
		{
		const DWORD *pPal = Engine.DDraw.GetPrimaryPaletteARGB();
		std::vector<uint32_t> Px((size_t) iPrvWdt * iPrvHgt);
		for (int y = 0; y < iPrvHgt; y++)
			for (int x = 0; x < iPrvWdt; x++)
				Px[(size_t) y * iPrvWdt + x] = pPal[sfcPreview->Bits[(size_t) y * sfcPreview->Pitch + x]];
		SDL_UpdateTexture(S.PreviewTex, nullptr, Px.data(), iPrvWdt * 4);
		}
	DestroySurface(sfcPreview);
	}

void PortConsoleUI::SaveShot(const char *szName)
	{
	SDL_Surface *pSfc = SDL_RenderReadPixels(S.Ren, nullptr);
	if (!pSfc) { SDL_Log("editor: screenshot failed: %s", SDL_GetError()); return; }
	const char *szDir = SDL_getenv("OPENPLANET_SHOT_DIR");
	std::string sPath = std::string(szDir && *szDir ? szDir : ".") + "/" + szName + ".png";
	if (!SDL_SavePNG(pSfc, sPath.c_str())) SDL_Log("editor: screenshot %s failed: %s", sPath.c_str(), SDL_GetError());
	SDL_DestroySurface(pSfc);
	}

void PortConsoleUI::Frame()
	{
	if (!S.Running || S.InFrame) return;
	/* engine actions requested by the last frame */
	if (!S.InFrame)
		{
		S.InFrame = true;
		while (!S.Deferred.empty())
			{
			std::function<void()> fn = std::move(S.Deferred.front());
			S.Deferred.pop_front();
			fn();
			if (!S.Running) return; /* console closed */
			}
		S.InFrame = false;
		}
	/* developer mode convenience: a freshly opened scenario without players gets a viewport */
	if (Console.fGameOpen && !S.LastGameOpen && !Game.GraphicsSystem.GetViewportCount())
		Game.CreateViewport(NO_OWNER);
	S.LastGameOpen = Console.fGameOpen != FALSE;
	Uint64 tNow = SDL_GetTicks();
	if (!S.ForceFrame && tNow - S.LastFrame < 16) return;
	if (SDL_GetWindowFlags(S.Win) & SDL_WINDOW_MINIMIZED) { S.LastFrame = tNow; return; }
	S.LastFrame = tNow; S.ForceFrame = false;
	S.InFrame = true;
	if (S.ToolsDirty) UpdateToolPreview();
	UpdateViewportTextures();
	ImGui_ImplSDLRenderer3_NewFrame();
	ImGui_ImplSDL3_NewFrame();
	ImGui::NewFrame();
	DrawUI();
	ImGui::Render();
	ImGuiIO &io = ImGui::GetIO();
	SDL_SetRenderLogicalPresentation(S.Ren, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
	SDL_SetRenderViewport(S.Ren, nullptr);
	SDL_SetRenderClipRect(S.Ren, nullptr);
	SDL_SetRenderScale(S.Ren, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
	SDL_SetRenderDrawColor(S.Ren, 24, 19, 14, 255);
	SDL_RenderClear(S.Ren);
	ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), S.Ren);
	if (!S.ShotName.empty()) { SaveShot(S.ShotName.c_str()); S.ShotName.clear(); }
	SDL_RenderPresent(S.Ren);
	S.WantText = io.WantTextInput;
	S.InFrame = false;
	}

/* ==================================================================== drawing ======== */

void PortConsoleUI::DrawUI()
	{
	ImGuiViewport *pMain = ImGui::GetMainViewport();
	/* Escape closes menus and popups (keyboard navigation is off: keys belong to the viewports) */
	if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId))
		ImGui::ClosePopupsExceptModals();
	DrawMenuBar();
	float fTop = pMain->WorkPos.y, fBar = 0;
	DrawToolBar(fTop, fBar);
	DrawStatusBar();
	DrawLogWindow();
	DrawViewports();
	DrawToolsWindow();
	DrawPropertyWindow();
	DrawDefinitionsWindow();
	DrawComponentEditor();
	DrawContextMenu();
	}

void PortConsoleUI::DrawMenuBar()
	{
	if (!ImGui::BeginMainMenuBar()) return;
	BOOL fEnable = Console.fGameOpen;
	bool fLobby = Game.Network.Lobby || Game.Network.WaitingForLobby;
	bool fEditing = Console.Editing != FALSE;
	// File
	if (ImGui::BeginMenu((R(IDS_MNU_FILE) + "###file").c_str()))
		{
		CommandItem(R(IDS_MNU_OPEN), IDM_FILE_OPEN, !fLobby);
		CommandItem(R(IDS_MNU_OPENWPLRS), IDM_FILE_OPENWPLRS, !fLobby);
		ImGui::Separator();
		CommandItem(R(IDS_MNU_SAVESCENARIO), IDM_FILE_SAVE, fEnable);
		CommandItem(R(IDS_MNU_SAVESCENARIOAS), IDM_FILE_SAVEAS, fEnable);
		CommandItem(R(IDS_MNU_SAVEGAME), IDM_FILE_SAVEGAME, fEnable && Game.Players.GetCount());
		CommandItem(R(IDS_MNU_SAVEGAMEAS), IDM_FILE_SAVEGAMEAS, fEnable && Game.Players.GetCount());
		ImGui::Separator();
		CommandItem(R(IDS_MNU_CLOSE), IDM_FILE_CLOSE, fEnable);
		ImGui::Separator();
		CommandItem(R(IDS_MNU_QUIT), IDM_FILE_QUIT);
		ImGui::EndMenu();
		}
	// Components
	if (ImGui::BeginMenu((R(IDS_MNU_COMPONENTS) + "###components").c_str()))
		{
		CommandItem(R(IDS_MNU_SCRIPT), IDM_COMPONENTS_SCRIPT, fEnable && fEditing);
		CommandItem(R(IDS_MNU_TITLE), IDM_COMPONENTS_TITLE, fEnable && fEditing);
		CommandItem(R(IDS_MNU_INFO), IDM_COMPONENTS_INFO, fEnable && fEditing);
		ImGui::EndMenu();
		}
	// Player
	if (ImGui::BeginMenu((R(IDS_MNU_PLAYER) + "###player").c_str()))
		{
		CommandItem(R(IDS_MNU_JOIN), IDM_PLAYER_JOIN, fEnable);
		bool fFirst = true;
		for (C4Player *pPlr = Game.Players.First; pPlr; pPlr = pPlr->Next)
			{
			if (fFirst) { ImGui::Separator(); fFirst = false; }
			if (Game.Network.Active) sprintf(OSTR, LoadResStr(IDS_CNS_PLRQUITNET), pPlr->Name, pPlr->AtClientName);
			else sprintf(OSTR, LoadResStr(IDS_CNS_PLRQUIT), pPlr->Name);
			ImGui::PushID(pPlr->Number);
			CommandItem(U(OSTR), IDM_PLAYER_QUIT1 + pPlr->Number, !Game.Network.Active || Game.Network.Host);
			ImGui::PopID();
			}
		ImGui::EndMenu();
		}
	// Viewport
	if (ImGui::BeginMenu((R(IDS_MNU_VIEWPORT) + "###viewport").c_str()))
		{
		CommandItem(R(IDS_MNU_NEW), IDM_VIEWPORT_NEW, fEnable);
		bool fFirst = true;
		for (C4Player *pPlr = Game.Players.First; pPlr; pPlr = pPlr->Next)
			{
			if (fFirst) { ImGui::Separator(); fFirst = false; }
			sprintf(OSTR, LoadResStr(IDS_CNS_NEWPLRVIEWPORT), pPlr->Name);
			ImGui::PushID(pPlr->Number);
			CommandItem(U(OSTR), IDM_VIEWPORT_NEW1 + pPlr->Number, fEnable);
			ImGui::PopID();
			}
		ImGui::EndMenu();
		}
	/* network menu (IDM_NET_CLIENT*) left out: network games are not run from the developer mode of the port */
	// port: windows of the developer mode
	if (ImGui::BeginMenu(L("Fenster###windows", "Windows###windows")))
		{
		bool fTools = Console.ToolsDlg.hDialog != NULL, fProps = Console.PropertyDlg.hDialog != NULL;
		if (ImGui::MenuItem(R(IDS_CNS_TOOLS).c_str(), nullptr, fTools, fEnable != FALSE))
			Defer([fTools] { if (fTools) Console.ToolsDlg.Clear(); else Console.ToolsDlg.Open(); });
		if (ImGui::MenuItem(R(IDS_CNS_PROPERTIES).c_str(), nullptr, fProps, fEnable != FALSE))
			Defer([fProps] { if (fProps) Console.PropertyDlg.Clear(); else { Console.PropertyDlg.Open(); Console.PropertyDlg.Update(Console.EditCursor.Selection); } });
		ImGui::MenuItem(L("Objekte", "Objects"), nullptr, &S.ShowDefs, fEnable != FALSE);
		ImGui::EndMenu();
		}
	// Help
	if (ImGui::BeginMenu("?###help"))
		{
		CommandItem(R(IDS_MNU_ABOUT), IDM_HELP_ABOUT);
		ImGui::EndMenu();
		}
	ImGui::EndMainMenuBar();
	}

void PortConsoleUI::DrawToolBar(float fTop, float &rHeight)
	{
	ImGuiViewport *pMain = ImGui::GetMainViewport();
	ImGuiStyle &st = ImGui::GetStyle();
	rHeight = ImGui::GetFrameHeight() + st.WindowPadding.y * 2;
	(void) fTop;
	/* side bars take their room from the work area of the other windows */
	ImGuiWindowFlags f = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings
		| ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
	if (ImGui::BeginViewportSideBar("##toolbar", pMain, ImGuiDir_Up, rHeight, f))
		{
		BOOL fEnable = Console.fGameOpen;
		bool fHaltCtl = Game.Network.Lobby || fEnable;
		bool fEditing = Console.Editing != FALSE;
		if (IconButton("##play", ICON_PLAY, fEnable && !Game.Halt, fHaltCtl, L("Spiel laufen lassen", "Run the game"))) Post(IDC_BUTTONPLAY);
		ImGui::SameLine();
		if (IconButton("##halt", ICON_PAUSE, fEnable && Game.Halt, fHaltCtl, L("Spiel anhalten (Pause)", "Halt the game (Pause)"))) Post(IDC_BUTTONHALT);
		ImGui::SameLine(0, st.ItemSpacing.x * 3);
		int iMode = Console.EditCursor.GetMode();
		const char *szTip = L("Leertaste im Sichtfenster wechselt den Modus", "Space in a viewport switches the mode");
		if (ToggleButton(L("Spielen", "Play"), fEnable && iMode == C4CNS_ModePlay, fEnable != FALSE, szTip)) Post(IDC_BUTTONMODEPLAY);
		ImGui::SameLine();
		if (ToggleButton(L("Bearbeiten", "Edit"), fEnable && iMode == C4CNS_ModeEdit, fEnable && fEditing, szTip)) Post(IDC_BUTTONMODEEDIT);
		ImGui::SameLine();
		if (ToggleButton(L("Zeichnen", "Draw"), fEnable && iMode == C4CNS_ModeDraw, fEnable && fEditing, szTip)) Post(IDC_BUTTONMODEDRAW);
		ImGui::SameLine(0, st.ItemSpacing.x * 3);
		std::string sPropTools = (iMode == C4CNS_ModeDraw) ? R(IDS_CNS_TOOLS) : R(IDS_CNS_PROPERTIES);
		ImGui::BeginDisabled(!fEnable);
		if (ImGui::Button((sPropTools + "###proptools").c_str())) Defer([] { Console.EditCursor.OpenPropTools(); });
		ImGui::SameLine();
		if (ToggleButton(L("Objekte", "Objects"), S.ShowDefs, fEnable != FALSE)) S.ShowDefs = !S.ShowDefs;
		ImGui::EndDisabled();
		if (!S.Caption.empty())
			{
			float w = ImGui::CalcTextSize(S.Caption.c_str()).x;
			ImGui::SameLine(SDL_max(ImGui::GetCursorPosX() + st.ItemSpacing.x * 2, ImGui::GetWindowWidth() - w - st.WindowPadding.x * 2));
			ImGui::AlignTextToFramePadding();
			ImGui::TextDisabled("%s", S.Caption.c_str());
			}
		}
	ImGui::End();
	ImGui::PopStyleVar(2);
	}

void PortConsoleUI::DrawStatusBar()
	{
	ImGuiViewport *pMain = ImGui::GetMainViewport();
	ImGuiStyle &st = ImGui::GetStyle();
	float h = ImGui::GetTextLineHeight() + st.WindowPadding.y * 2;
	ImGuiWindowFlags f = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings
		| ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0);
	ImGui::PushStyleColor(ImGuiCol_WindowBg, ImGui::GetStyleColorVec4(ImGuiCol_MenuBarBg));
	if (ImGui::BeginViewportSideBar("##statusbar", pMain, ImGuiDir_Down, h, f))
		{
		float x = 0, fCol = 150 * ImGui::GetStyle().FontScaleDpi;
		const std::string *pTexts[4] = { &S.StatusFrame, &S.StatusScript, &S.StatusTime, &S.StatusCursor };
		for (int i = 0; i < 4; i++)
			{
			if (i) ImGui::SameLine(x);
			ImGui::TextUnformatted(pTexts[i]->c_str());
			x += (i == 2 ? 1.4f : 1.0f) * fCol;
			}
		}
	ImGui::End();
	ImGui::PopStyleColor();
	ImGui::PopStyleVar();
	}

void PortConsoleUI::DrawLogWindow()
	{
	ImGuiViewport *pMain = ImGui::GetMainViewport();
	float fH = SDL_min(240.0f * ImGui::GetStyle().FontScaleDpi, pMain->WorkSize.y * 0.35f);
	ImGui::SetNextWindowPos(ImVec2(pMain->WorkPos.x + 8, pMain->WorkPos.y + pMain->WorkSize.y - fH - 8), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSize(ImVec2(pMain->WorkSize.x * 0.64f, fH), ImGuiCond_FirstUseEver);
	if (BeginKept((R(IDS_DLG_CONSOLE) + "###console").c_str()))
		{
		float fInput = ImGui::GetFrameHeightWithSpacing();
		if (ImGui::BeginChild("##log", ImVec2(0, -fInput), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar))
			{
			bool fAtBottom = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 2;
			ImGuiListClipper Clip;
			Clip.Begin((int) S.Log.size());
			while (Clip.Step())
				for (int i = Clip.DisplayStart; i < Clip.DisplayEnd; i++) ImGui::TextUnformatted(S.Log[i].c_str());
			if (S.LogScroll && fAtBottom) ImGui::SetScrollHereY(1.0f);
			S.LogScroll = false;
			}
		ImGui::EndChild();
		bool fInput2 = Console.fGameOpen && Console.Editing;
		ImGui::BeginDisabled(!fInput2);
		if (ScriptInput("console", S.Input, sizeof(S.Input), S.ConsoleFns, S.FocusInput, true))
			{
			/* IDOK of the original dialog: ConsoleDlgProc reads the text (PortConsoleGetInput) */
			S.PendingInput = PortUtf8ToCp1252(S.Input);
			if (S.Input[0] && (S.History.empty() || S.History.back() != S.Input)) S.History.push_back(S.Input);
			S.HistoryPos = -1;
			S.Input[0] = 0;
			S.FocusInput = true;
			Post(IDOK);
			}
		ImGui::EndDisabled();
		}
	ImGui::End();
	}

void PortConsoleUI::DrawViewports()
	{
	S.FocusViewport = nullptr;
	int i = 0;
	for (C4Viewport *cvp = Game.GraphicsSystem.FirstViewport; cvp; cvp = cvp->Next, i++)
		if (cvp->hWnd) DrawViewport(cvp, i);
	}

void PortConsoleUI::ViewportMouse(C4Viewport *cvp, float fImgX, float fImgY, float fZoom, bool fHovered, bool fActive)
	{
	ViewportUI *v = FindViewportUI(cvp->hWnd);
	if (!v) return;
	ImGuiIO &io = ImGui::GetIO();
	HWND h = cvp->hWnd;
	int iMaxX = SDL_max(1, cvp->ViewWdt ? cvp->ViewWdt : cvp->OutWdt) - 1, iMaxY = SDL_max(1, cvp->ViewHgt ? cvp->ViewHgt : cvp->OutHgt) - 1;
	int x = (int) SDL_clamp(floorf((io.MousePos.x - fImgX) / fZoom), 0.0f, (float) iMaxX); /* -FLT_MAX without a mouse */
	int y = (int) SDL_clamp(floorf((io.MousePos.y - fImgY) / fZoom), 0.0f, (float) iMaxY);
	WPARAM mk = 0;
	if (io.MouseDown[0]) mk |= MK_LBUTTON;
	if (io.MouseDown[1]) mk |= MK_RBUTTON;
	if (io.KeyShift) mk |= MK_SHIFT;
	if (io.KeyCtrl || io.KeySuper) mk |= MK_CONTROL; /* Cmd on macOS */
	LPARAM pos = MAKELONG(x, y);
	bool fMouseCtl = Console.EditCursor.GetMode() == C4CNS_ModePlay && Game.MouseControl.IsViewport(cvp);
	if (fHovered && fMouseCtl) ImGui::SetMouseCursor(ImGuiMouseCursor_None); /* the engine draws its cursor */
	if ((fHovered || fActive) && (x != v->LastX || y != v->LastY || mk != v->LastMK))
		{
		/* the UI samples the mouse once per frame: fill in the path of a brush stroke
		   (Win32 delivered every mouse move), steps of half the brush size */
		if ((mk & MK_LBUTTON) && (v->LastMK & MK_LBUTTON) && v->LastX >= 0 && Console.EditCursor.GetMode() == C4CNS_ModeDraw && Console.ToolsDlg.Tool == C4TLS_Brush)
			{
			int dx = x - v->LastX, dy = y - v->LastY;
			int iStep = SDL_max(1, Console.ToolsDlg.Grade / 2);
			int n = SDL_max(abs(dx), abs(dy)) / iStep;
			for (int i = 1; i < n; i++)
				{
				LPARAM ipos = MAKELONG(v->LastX + dx * i / n, v->LastY + dy * i / n);
				Defer([h, mk, ipos] { if (ViewportAlive(h)) SendMessage(h, WM_MOUSEMOVE, mk, ipos); });
				}
			}
		v->LastX = x; v->LastY = y; v->LastMK = mk;
		Defer([h, mk, pos] { if (ViewportAlive(h)) SendMessage(h, WM_MOUSEMOVE, mk, pos); });
		}
	static const UINT DownMsg[2] = { WM_LBUTTONDOWN, WM_RBUTTONDOWN }, UpMsg[2] = { WM_LBUTTONUP, WM_RBUTTONUP }, DblMsg[2] = { WM_LBUTTONDBLCLK, WM_RBUTTONDBLCLK };
	for (int b = 0; b < 2; b++)
		{
		if (fHovered && ImGui::IsMouseClicked(b))
			{
			UINT msg = (fMouseCtl && ImGui::IsMouseDoubleClicked(b)) ? DblMsg[b] : DownMsg[b];
			v->Pressed[b] = true;
			Defer([h, msg, mk, pos] { if (ViewportAlive(h)) SendMessage(h, msg, mk, pos); });
			}
		if (v->Pressed[b] && !io.MouseDown[b])
			{
			v->Pressed[b] = false;
			UINT msg = UpMsg[b];
			Defer([h, msg, mk, pos] { if (ViewportAlive(h)) SendMessage(h, msg, mk, pos); });
			}
		}
	}

void PortConsoleUI::DrawViewport(C4Viewport *cvp, int iIndex)
	{
	ViewportUI *v = FindViewportUI(cvp->hWnd);
	if (!v) return;
	HWND h = cvp->hWnd;
	ImGuiViewport *pMain = ImGui::GetMainViewport();
	float fOff = 26.0f * (iIndex % 8);
	ImGui::SetNextWindowPos(ImVec2(pMain->WorkPos.x + 8 + fOff, pMain->WorkPos.y + 8 + fOff), ImGuiCond_FirstUseEver);
	float fLogH = SDL_min(240.0f * ImGui::GetStyle().FontScaleDpi, pMain->WorkSize.y * 0.35f);
	ImGui::SetNextWindowSize(ImVec2(pMain->WorkSize.x * 0.64f, pMain->WorkSize.y - fLogH - 24 - fOff), ImGuiCond_FirstUseEver);
	std::string sTitle = v->Caption + "###" + v->Key;
	bool fOpen = true;
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
	bool fVisible = BeginKept(sTitle.c_str(), &fOpen, ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
	ImGui::PopStyleVar();
	if (fVisible)
		{
		bool fLocked = cvp->PlayerLock && ValidPlr(cvp->Player);
		if (ImGui::BeginMenuBar())
			{
			if (ValidPlr(cvp->Player))
				{
				bool fLock = cvp->PlayerLock != FALSE;
				if (ImGui::Checkbox(L("Spieler folgen", "Follow player"), &fLock)) Defer([h] { C4Viewport *p = Game.GraphicsSystem.GetViewport(h); if (p) { p->TogglePlayerLock(); if (Game.Halt) p->Execute(); } });
				}
			ImGui::SetNextItemWidth(ImGui::CalcTextSize("4x").x + ImGui::GetFrameHeight() * 2);
			char szZoom[8]; SDL_snprintf(szZoom, sizeof(szZoom), "%dx", v->Zoom);
			if (ImGui::BeginCombo("##zoom", szZoom))
				{
				for (int z = 1; z <= 4; z++) { char sz[8]; SDL_snprintf(sz, sizeof(sz), "%dx", z); if (ImGui::Selectable(sz, z == v->Zoom)) v->Zoom = z; }
				ImGui::EndCombo();
				}
			if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", L("Vergr\xc3\xb6\xc3\x9f" "erung", "Zoom"));
			ImGui::EndMenuBar();
			}
		float z = (float) v->Zoom;
		ImGuiWindowFlags cf = fLocked ? (ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)
		                              : (ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_AlwaysHorizontalScrollbar | ImGuiWindowFlags_AlwaysVerticalScrollbar);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
		ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(14, 12, 10, 255));
		if (ImGui::BeginChild("##canvas", ImVec2(0, 0), ImGuiChildFlags_None, cf))
			{
			ImGuiWindow *pWin = ImGui::GetCurrentWindow();
			ImRect Inner = pWin->InnerRect;
			int iOutW = SDL_max(1, (int) (Inner.GetWidth() / z)), iOutH = SDL_max(1, (int) (Inner.GetHeight() / z));
			if (iOutW != h->WinBufWdt || iOutH != h->WinBufHgt)
				Defer([h, iOutW, iOutH]
					{
					C4Viewport *p = Game.GraphicsSystem.GetViewport(h);
					if (!p) return;
					PortSetOffscreenSize(h, iOutW, iOutH);
					SendMessage(h, WM_SIZE, 0, 0);
					SendMessage(h, WM_PAINT, 0, 0); /* halted: redraw */
					});
			/* scroll bars of unlocked viewports (WM_HSCROLL / WM_VSCROLL of the original) */
			if (!fLocked)
				{
				ImGui::Dummy(ImVec2(GBackWdt * z, GBackHgt * z));
				float sx = ImGui::GetScrollX(), sy = ImGui::GetScrollY();
				bool fUser = v->ExpScrollX >= 0 && (fabsf(sx - v->ExpScrollX) > 0.5f || fabsf(sy - v->ExpScrollY) > 0.5f);
				/* middle mouse drag pans */
				if (fUser)
					{
					int vx = (int) (sx / z), vy = (int) (sy / z);
					Defer([h, vx, vy] { if (!ViewportAlive(h)) return; SendMessage(h, WM_HSCROLL, MAKELONG(4, vx), 0); SendMessage(h, WM_VSCROLL, MAKELONG(4, vy), 0); });
					v->ExpScrollX = sx; v->ExpScrollY = sy;
					}
				else
					{
					float ex = SDL_min(cvp->ViewX * z, ImGui::GetScrollMaxX()), ey = SDL_min(cvp->ViewY * z, ImGui::GetScrollMaxY());
					if (fabsf(ex - sx) > 0.5f) ImGui::SetScrollX(ex);
					if (fabsf(ey - sy) > 0.5f) ImGui::SetScrollY(ey);
					v->ExpScrollX = ex; v->ExpScrollY = ey;
					}
				}
			else v->ExpScrollX = v->ExpScrollY = -1;
			/* image */
			ImDrawList *dl = ImGui::GetWindowDrawList();
			ImVec2 p0 = Inner.Min;
			if (v->Tex)
				{
				int vw = SDL_min(cvp->ViewWdt, v->TexW), vh = SDL_min(cvp->ViewHgt, v->TexH);
				if (vw > 0 && vh > 0)
					dl->AddImage(ImTextureRef((ImTextureID) (intptr_t) v->Tex), p0, ImVec2(p0.x + vw * z, p0.y + vh * z),
					             ImVec2(0, 0), ImVec2((float) vw / v->TexW, (float) vh / v->TexH));
				}
			v->ImgMin = p0; v->ImgMax = ImVec2(p0.x + cvp->ViewWdt * z, p0.y + cvp->ViewHgt * z);
			/* input */
			ImGui::SetCursorScreenPos(p0);
			ImGui::InvisibleButton("##input", ImVec2(SDL_max(1.0f, Inner.GetWidth()), SDL_max(1.0f, Inner.GetHeight())),
			                       ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
			bool fHovered = ImGui::IsItemHovered(), fActive = ImGui::IsItemActive();
			if (!fLocked && fActive && ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0))
				{
				ImVec2 d = ImGui::GetIO().MouseDelta;
				ImGui::SetScrollX(ImGui::GetScrollX() - d.x); ImGui::SetScrollY(ImGui::GetScrollY() - d.y);
				}
			ViewportMouse(cvp, p0.x, p0.y, z, fHovered, fActive);
			/* definitions dragged from the object list: WM_USER_DROPDEF of the original frontend */
			if (ImGui::BeginDragDropTarget())
				{
				if (const ImGuiPayload *pl = ImGui::AcceptDragDropPayload("C4ID"))
					{
					C4ID id = *(const C4ID *) pl->Data;
					ImVec2 m = ImGui::GetIO().MousePos;
					int x = (int) ((m.x - p0.x) / z), y = (int) ((m.y - p0.y) / z);
					Defer([h, id, x, y] { if (ViewportAlive(h)) SendMessage(h, WM_USER_DROPDEF, MAKELONG(x, y), (LPARAM) id); });
					}
				ImGui::EndDragDropTarget();
				}
			/* brush outline in draw mode */
			if (fHovered && Console.EditCursor.GetMode() == C4CNS_ModeDraw && Game.Landscape.Mode >= C4LSC_Static)
				{
				int iTool = Console.ToolsDlg.Tool;
				if (iTool == C4TLS_Brush || iTool == C4TLS_Line)
					{
					float r = (Game.Landscape.Mode == C4LSC_Static ? 2.0f : 1.0f) * Console.ToolsDlg.Grade * z;
					dl->AddCircle(ImGui::GetIO().MousePos, SDL_max(2.0f, r), IM_COL32(255, 255, 255, 140), 0, 1.0f);
					}
				}
			}
		ImGui::EndChild();
		ImGui::PopStyleColor();
		ImGui::PopStyleVar();
		if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) S.FocusViewport = h;
		}
	ImGui::End();
	if (!fOpen) Defer([h] { if (ViewportAlive(h)) SendMessage(h, WM_CLOSE, 0, 0); });
	}

void PortConsoleUI::DrawToolsWindow()
	{
	C4ToolsDlg &T = Console.ToolsDlg;
	if (!T.hDialog) return;
	if (!Console.fGameOpen) return;
	int iMode = Game.Landscape.Mode;
	ImGuiViewport *pMain = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(ImVec2(pMain->WorkPos.x + pMain->WorkSize.x - 8, pMain->WorkPos.y + 8), ImGuiCond_FirstUseEver, ImVec2(1, 0));
	std::string sTitle = R(iMode == C4LSC_Dynamic ? IDS_DLG_DYNAMIC : iMode == C4LSC_Static ? IDS_DLG_STATIC : IDS_DLG_EXACT) + "###tools";
	bool fOpen = true;
	if (BeginKept(sTitle.c_str(), &fOpen, ImGuiWindowFlags_AlwaysAutoResize))
		{
		// Landscape mode
		ImGui::TextDisabled("%s", L("Landschaft", "Landscape"));
		struct { const char *de, *en; int mode; bool en2; WORD tip; } Modes[3] = {
			{ "Dynamisch", "Dynamic", C4LSC_Dynamic, iMode == C4LSC_Dynamic, IDS_DLG_DYNAMIC },
			{ "Statisch", "Static", C4LSC_Static, Game.Landscape.Map != NULL, IDS_DLG_STATIC },
			{ "Exakt", "Exact", C4LSC_Exact, true, IDS_DLG_EXACT } };
		for (int i = 0; i < 3; i++)
			{
			if (i) ImGui::SameLine();
			ImGui::BeginDisabled(!Modes[i].en2);
			int m = Modes[i].mode;
			if (ImGui::RadioButton(L(Modes[i].de, Modes[i].en), iMode == m) && iMode != m) Defer([m] { Console.ToolsDlg.SetLandscapeMode(m); });
			ImGui::EndDisabled();
			if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("%s", R(Modes[i].tip).c_str());
			}
		ImGui::Separator();
		bool fDraw = iMode >= C4LSC_Static;
		// Tools
		struct { const char *de, *en; int tool; bool en2; } Tools[5] = {
			{ "Pinsel", "Brush", C4TLS_Brush, fDraw }, { "Linie", "Line", C4TLS_Line, fDraw }, { "Rechteck", "Rectangle", C4TLS_Rect, fDraw },
			{ "F\xc3\xbcllen", "Fill", C4TLS_Fill, iMode >= C4LSC_Exact }, { "Pipette", "Picker", C4TLS_Picker, fDraw } };
		for (int i = 0; i < 5; i++)
			{
			if (i) ImGui::SameLine();
			int t = Tools[i].tool;
			if (ToggleButton(L(Tools[i].de, Tools[i].en), T.Tool == t, Tools[i].en2)) Defer([t] { Console.ToolsDlg.SetTool(t); });
			}
		// IFT
		ImGui::BeginDisabled(!fDraw);
		if (ImGui::RadioButton(L("Untergrund (Tunnel dahinter)", "Underground (tunnel behind)"), T.ModeIFT != 0)) Defer([] { Console.ToolsDlg.SetIFT(TRUE); });
		if (ImGui::RadioButton(L("Oberfl\xc3\xa4" "che (Himmel dahinter)", "Surface (sky behind)"), T.ModeIFT == 0)) Defer([] { Console.ToolsDlg.SetIFT(FALSE); });
		// Material
		ImGui::SetNextItemWidth(200 * ImGui::GetStyle().FontScaleDpi);
		std::string sMat = U(T.Material);
		if (S.PopCombo == IDC_COMBOMATERIAL) { ImGui::SetNextWindowFocus(); }
		if (ImGui::BeginCombo(R(IDS_CTL_MATERIAL).c_str(), sMat.c_str(), ImGuiComboFlags_HeightLarge))
			{
			if (ImGui::Selectable(C4TLS_MatSky, SEqual(T.Material, C4TLS_MatSky))) Defer([] { Console.ToolsDlg.SetMaterial(C4TLS_MatSky); });
			for (int cnt = 0; cnt < Game.Material.Num; cnt++)
				{
				const char *szName = Game.Material.Map[cnt].Name;
				if (ImGui::Selectable(U(szName).c_str(), SEqual(T.Material, szName)))
					{ std::string s = szName; Defer([s] { Console.ToolsDlg.SetMaterial(s.c_str()); }); }
				}
			ImGui::EndCombo();
			}
		// Texture
		ImGui::BeginDisabled(SEqual(T.Material, C4TLS_MatSky));
		ImGui::SetNextItemWidth(200 * ImGui::GetStyle().FontScaleDpi);
		if (ImGui::BeginCombo(R(IDS_CTL_TEXTURE).c_str(), U(T.Texture).c_str(), ImGuiComboFlags_HeightLarge))
			{
			const char *szTexture;
			for (int cnt = 0; (szTexture = Game.TextureMap.GetTexture(cnt)); cnt++)
				if (ImGui::Selectable(U(szTexture).c_str(), SEqual(T.Texture, szTexture)))
					{ std::string s = szTexture; Defer([s] { Console.ToolsDlg.SetTexture(s.c_str()); }); }
			ImGui::EndCombo();
			}
		ImGui::EndDisabled();
		// Grade
		int iGrade = T.Grade;
		ImGui::SetNextItemWidth(200 * ImGui::GetStyle().FontScaleDpi);
		if (ImGui::SliderInt(L("Gr\xc3\xb6\xc3\x9f" "e", "Size"), &iGrade, C4TLS_GradeMin, C4TLS_GradeMax)) Defer([iGrade] { Console.ToolsDlg.SetGrade(iGrade); });
		// Preview
		if (S.PreviewTex)
			{
			float s = 100 * ImGui::GetStyle().FontScaleDpi;
			ImGui::Image(ImTextureRef((ImTextureID) (intptr_t) S.PreviewTex), ImVec2(s, s));
			}
		ImGui::EndDisabled();
		}
	ImGui::End();
	/* Ctrl+M / Ctrl+T in a viewport (C4Console::Keydown): pick from a list at the mouse */
	if (S.PopCombo)
		{
		ImGui::OpenPopup("##popcombo");
		S.PopCombo = S.PopCombo == IDC_COMBOMATERIAL ? -1 : -2;
		}
	if (ImGui::BeginPopup("##popcombo"))
		{
		if (S.PopCombo == -1)
			{
			if (ImGui::Selectable(C4TLS_MatSky)) Defer([] { Console.ToolsDlg.SelectMaterial(C4TLS_MatSky); });
			for (int cnt = 0; cnt < Game.Material.Num; cnt++)
				if (ImGui::Selectable(U(Game.Material.Map[cnt].Name).c_str()))
					{ std::string s = Game.Material.Map[cnt].Name; Defer([s] { Console.ToolsDlg.SelectMaterial(s.c_str()); }); }
			}
		else
			{
			const char *szTexture;
			for (int cnt = 0; (szTexture = Game.TextureMap.GetTexture(cnt)); cnt++)
				if (ImGui::Selectable(U(szTexture).c_str()))
					{ std::string s = szTexture; Defer([s] { Console.ToolsDlg.SelectTexture(s.c_str()); }); }
			}
		ImGui::EndPopup();
		}
	else if (S.PopCombo < 0) S.PopCombo = 0;
	if (!fOpen) Defer([] { Console.ToolsDlg.Clear(); }); /* WM_CLOSE */
	}

void PortConsoleUI::DrawPropertyWindow()
	{
	C4PropertyDlg &P = Console.PropertyDlg;
	if (!P.hDialog) return;
	ImGuiViewport *pMain = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(ImVec2(pMain->WorkPos.x + pMain->WorkSize.x - 8, pMain->WorkPos.y + 8), ImGuiCond_FirstUseEver, ImVec2(1, 0));
	ImGui::SetNextWindowSize(ImVec2(390, 360), ImGuiCond_FirstUseEver);
	bool fOpen = true;
	if (BeginKept((R(IDS_DLG_PROPERTIES) + "###properties").c_str(), &fOpen))
		{
		float fBottom = ImGui::GetFrameHeightWithSpacing() * 2;
		if (ImGui::BeginChild("##text", ImVec2(0, -fBottom), ImGuiChildFlags_Borders))
			ImGui::TextWrapped("%s", S.PropertyText.c_str());
		ImGui::EndChild();
		bool fEditing = Console.Editing != FALSE;
		ImGui::BeginDisabled(!fEditing);
		if (ScriptInput("prop", S.PropInput, sizeof(S.PropInput), S.PropertyFns, S.FocusPropInput, false))
			{
			/* IDOK of the original property dialog */
			std::string s = PortUtf8ToCp1252(S.PropInput);
			S.FocusPropInput = true;
			Defer([s] { if (s[0]) Console.EditCursor.In(s.c_str()); Console.EditCursor.UpdateGraphicsSystem(); });
			}
		ImGui::BeginDisabled(P.idSelectedDef == C4ID_None);
		if (ImGui::Button(L("Definition neu laden", "Reload definition"))) { C4ID id = P.idSelectedDef; Defer([id] { Game.ReloadDef(id); }); }
		ImGui::EndDisabled();
		ImGui::EndDisabled();
		}
	ImGui::End();
	if (!fOpen) Defer([] { Console.PropertyDlg.Clear(); }); /* WM_CLOSE */
	}

void PortConsoleUI::DrawDefinitionsWindow()
	{
	if (!S.ShowDefs) return;
	if (!Console.fGameOpen) return;
	ImGuiViewport *pMain = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(ImVec2(pMain->WorkPos.x + pMain->WorkSize.x - 8, pMain->WorkPos.y + pMain->WorkSize.y * 0.45f), ImGuiCond_FirstUseEver, ImVec2(1, 0));
	ImGui::SetNextWindowSize(ImVec2(300 * ImGui::GetStyle().FontScaleDpi, pMain->WorkSize.y * 0.55f - 8), ImGuiCond_FirstUseEver);
	if (BeginKept(L("Objekte###defs", "Objects###defs"), &S.ShowDefs))
		{
		bool fEditing = Console.Editing != FALSE;
		const char *Cats[] = { L("Alle", "All"), L("Geb\xc3\xa4ude", "Structures"), L("Fahrzeuge", "Vehicles"), L("Lebewesen", "Living"), L("Gegenst\xc3\xa4nde", "Items"), L("Sonstige", "Other") };
		static const DWORD CatMask[] = { C4D_All, C4D_Structure, C4D_Vehicle, C4D_Living, C4D_Object, (DWORD) ~(C4D_Structure | C4D_Vehicle | C4D_Living | C4D_Object) };
		ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.42f);
		ImGui::Combo("##cat", &S.DefCategory, Cats, 6);
		ImGui::SameLine();
		ImGui::SetNextItemWidth(-1);
		ImGui::InputTextWithHint("##filter", L("Suchen", "Search"), S.DefFilter, sizeof(S.DefFilter));
		float fBottom = ImGui::GetTextLineHeightWithSpacing() * 2 + ImGui::GetStyle().ItemSpacing.y;
		std::string sFilter = PortUtf8ToCp1252(S.DefFilter);
		if (ImGui::BeginChild("##list", ImVec2(0, -fBottom), ImGuiChildFlags_Borders))
			{
			/* sorted by name */
			std::vector<C4Def *> Defs;
			C4Def *pDef;
			for (int i = 0; (pDef = Game.Defs.GetDef(i)); i++) Defs.push_back(pDef);
			std::stable_sort(Defs.begin(), Defs.end(), [](C4Def *a, C4Def *b) { return SDL_strcasecmp(a->Name, b->Name) < 0; });
			for (size_t i = 0; i < Defs.size(); i++)
				{
				pDef = Defs[i];
				if (!(pDef->Category & CatMask[S.DefCategory])) continue;
				if (sFilter.size() && !SSearchNoCase(pDef->Name, sFilter.c_str()) && !SSearchNoCase(C4IdText(pDef->id), sFilter.c_str())) continue;
				char szLabel[C4D_MaxName + 32]; sprintf(szLabel, "%s  (%s)", pDef->Name, C4IdText(pDef->id));
				ImGui::PushID((int) i);
				if (ImGui::Selectable(U(szLabel).c_str(), S.SelectedDef == pDef->id, ImGuiSelectableFlags_AllowDoubleClick))
					{
					S.SelectedDef = pDef->id;
					if (ImGui::IsMouseDoubleClicked(0) && fEditing)
						{
						C4ID id = pDef->id;
						HWND h = S.FocusViewport;
						Defer([id, h]
							{
							C4Viewport *p = h ? Game.GraphicsSystem.GetViewport(h) : nullptr;
							if (!p) for (p = Game.GraphicsSystem.FirstViewport; p && !p->hWnd; p = p->Next);
							if (p) SendMessage(p->hWnd, WM_USER_DROPDEF, MAKELONG(p->ViewWdt / 2, p->ViewHgt / 2), (LPARAM) id);
							});
						}
					}
				if (fEditing && ImGui::BeginDragDropSource())
					{
					C4ID id = pDef->id;
					ImGui::SetDragDropPayload("C4ID", &id, sizeof(id));
					ImGui::TextUnformatted(U(pDef->Name).c_str());
					ImGui::EndDragDropSource();
					}
				ImGui::PopID();
				}
			}
		ImGui::EndChild();
		ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
		ImGui::TextWrapped("%s", L("In ein Sichtfenster ziehen oder doppelklicken, um das Objekt zu erzeugen.", "Drag into a viewport or double-click to create the object."));
		ImGui::PopStyleColor();
		}
	ImGui::End();
	}

void PortConsoleUI::DrawComponentEditor()
	{
	C4ComponentHost *pHost = S.EditHost;
	if (!pHost) return;
	if (pHost->hDialog != PortComponentEditorHandle()) { S.EditHost = nullptr; return; } /* closed by the engine (game closed) */
	ImGuiViewport *pMain = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(ImVec2(pMain->WorkPos.x + pMain->WorkSize.x * 0.2f, pMain->WorkPos.y + 70), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSize(ImVec2(pMain->WorkSize.x * 0.55f, pMain->WorkSize.y * 0.6f), ImGuiCond_FirstUseEver);
	bool fOpen = true;
	std::string sTitle = U(pHost->Name) + "###component";
	if (BeginKept(sTitle.c_str(), &fOpen))
		{
		float fBottom = ImGui::GetFrameHeightWithSpacing();
		ImGui::InputTextMultiline("##data", (char *) S.EditText.c_str(), S.EditText.capacity() + 1, ImVec2(-1, -fBottom),
		                          ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_AllowTabInput, StringResizeCallback, &S.EditText);
		if (ImGui::Button(R(IDS_BTN_OK).c_str()))
			{
			/* IDOK of the original component dialog */
			std::string sText;
			for (char c : S.EditText) { if (c == '\n') sText += '\r'; sText += c; }
			std::string sData = PortUtf8ToCp1252(sText.c_str());
			Defer([pHost, sData]
				{
				if (pHost->hDialog != PortComponentEditorHandle()) return;
				pHost->Modified = TRUE;
				if (pHost->Data) delete [] pHost->Data; pHost->Data = NULL;
				pHost->Size = SLen(sData.c_str());
				if (pHost->Size) { pHost->Data = new char [pHost->Size + 1]; SCopy(sData.c_str(), pHost->Data); }
				pHost->Close();
				});
			S.EditHost = nullptr;
			}
		ImGui::SameLine();
		if (ImGui::Button(R(IDS_BTN_CANCEL).c_str())) fOpen = false;
		}
	ImGui::End();
	if (!fOpen) { Defer([pHost] { if (pHost->hDialog == PortComponentEditorHandle()) pHost->Close(); }); S.EditHost = nullptr; }
	}

void PortConsoleUI::DrawContextMenu()
	{
	if (S.OpenContext) { ImGui::OpenPopup("##vpcontext"); S.OpenContext = false; }
	if (!ImGui::BeginPopup("##vpcontext")) return;
	C4EditCursor &E = Console.EditCursor;
	BOOL fObjectSelected = E.Selection.ObjectCount();
	bool fEditing = Console.Editing != FALSE;
	if (ImGui::MenuItem(R(IDS_MNU_DELETE).c_str(), "Del", false, fObjectSelected && fEditing)) Defer([] { Console.EditCursor.Delete(); });
	if (ImGui::MenuItem(R(IDS_MNU_DUPLICATE).c_str(), nullptr, false, fObjectSelected && fEditing)) Defer([] { Console.EditCursor.Duplicate(); });
	if (ImGui::MenuItem(R(IDS_MNU_CONTENTS).c_str(), nullptr, false, fObjectSelected && E.Selection.GetObject()->Contents.ObjectCount() && fEditing))
		Defer([] { Console.EditCursor.GrabContents(); Console.EditCursor.UpdateGraphicsSystem(); });
	ImGui::Separator();
	if (ImGui::MenuItem(R(E.GetMode() == C4CNS_ModeEdit ? IDS_CNS_PROPERTIES : IDS_CNS_TOOLS).c_str(), nullptr, false, E.GetMode() != C4CNS_ModePlay))
		Defer([] { Console.EditCursor.OpenPropTools(); });
	ImGui::EndPopup();
	}
