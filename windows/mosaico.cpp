// Mosaico para Windows: gestor de janelas em tiling (dwindle) ao estilo Hyprland/Omarchy.
// Um único ficheiro C++ Win32, sem dependências externas.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <exdisp.h>
#include <shldisp.h>
#include <shlguid.h>
#include <servprov.h>
#include <shellscalingapi.h>
#include <commctrl.h>
#include <commdlg.h>
#include <uxtheme.h>
#include <vssym32.h>
#include <winhttp.h>
#include <wtsapi32.h>
#ifdef _MSC_VER
// compilar com: cl /O2 /EHsc /std:c++17 /utf-8 mosaico.cpp /link /SUBSYSTEM:WINDOWS
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "shcore.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "uuid.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "msimg32.lib")
#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "wtsapi32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <share.h>
#include <cstdarg>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#define APP_NAME L"Mosaico"
#define VERSION L"0.9.0"

// ---------------------------------------------------------------- constantes
static const UINT WM_APP_ACTION = WM_APP + 1;
static const UINT WM_APP_TRAY = WM_APP + 2;
static const UINT WM_APP_QUIT = WM_APP + 3, WM_APP_SETTINGS = WM_APP + 4;
static const UINT_PTR TIMER_REAPPLY1 = 1, TIMER_REAPPLY2 = 2, TIMER_SAFETY = 3, TIMER_RECONCILE = 4, TIMER_HOVER = 5, TIMER_DESKFOCUS = 6, TIMER_LAUNCHER = 7, TIMER_REINDEX = 8, TIMER_DESKSTEP = 9, TIMER_KBHOOK = 10, TIMER_REVEAL = 11, TIMER_OSD = 12, TIMER_TRAYCLICK = 13, TIMER_DISPLAY = 14, TIMER_UPDATE = 15, TIMER_UPDCHECK = 16, TIMER_FIT = 17, TIMER_CLOSEWATCH = 18, TIMER_FGRETRY = 19, TIMER_ICONWARM = 20;
static const UINT WM_APP_DISPLAY_SETTLED = WM_APP + 40, WM_APP_UPDCHECKED = WM_APP + 41;
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE_
#define DWMWA_WINDOW_CORNER_PREFERENCE_ 33
#endif
#ifndef EVENT_OBJECT_CLOAKED
#define EVENT_OBJECT_CLOAKED 0x8017
#define EVENT_OBJECT_UNCLOAKED 0x8018
#endif

enum Action {
    A_NONE, A_FOCUS_L, A_FOCUS_R, A_FOCUS_U, A_FOCUS_D, A_SWAP_L, A_SWAP_R, A_SWAP_U, A_SWAP_D,
    A_CLOSE, A_QUIT, A_FLOAT, A_FULL, A_TOGGLE_SPLIT, A_SHRINK, A_GROW, A_SHRINK_V, A_GROW_V,
    A_TERMINAL, A_MON_L, A_MON_R, A_PAUSE,
    A_LAUNCHER, A_DESK_PREV, A_DESK_NEXT, A_DESK_NEW, A_MOVE_DESK_PREV, A_MOVE_DESK_NEXT, A_DESK_1, A_DESK_9 = A_DESK_1 + 8,
    A_MOVE_1, A_MOVE_9 = A_MOVE_1 + 8, A_MINIMIZE
};

// ---------------------------------------------------------------- atalhos configuráveis
static std::wstring Lower(std::wstring s) { for (auto& c : s) c = towlower(c); return s; }
enum { M_WIN = 1, M_CTRL = 2, M_ALT = 4, M_SHIFT = 8 };
struct Bind { int action; const wchar_t* key; const wchar_t* label; const wchar_t* def; UINT mods; UINT vk; };
static Bind gBinds[] = {
    { A_FOCUS_L, L"focar_esquerda", L"Foco para a esquerda", L"Win+Left" },
    { A_FOCUS_R, L"focar_direita", L"Foco para a direita", L"Win+Right" },
    { A_FOCUS_U, L"focar_cima", L"Foco para cima", L"Win+Up" },
    { A_FOCUS_D, L"focar_baixo", L"Foco para baixo", L"Win+Down" },
    { A_SWAP_L, L"trocar_esquerda", L"Trocar com a janela à esquerda", L"Win+Shift+Left" },
    { A_SWAP_R, L"trocar_direita", L"Trocar com a janela à direita", L"Win+Shift+Right" },
    { A_SWAP_U, L"trocar_cima", L"Trocar com a janela de cima", L"Win+Shift+Up" },
    { A_SWAP_D, L"trocar_baixo", L"Trocar com a janela de baixo", L"Win+Shift+Down" },
    { A_MON_L, L"monitor_esquerda", L"Foco no monitor da esquerda", L"Win+Alt+Left" },
    { A_MON_R, L"monitor_direita", L"Foco no monitor da direita", L"Win+Alt+Right" },
    { A_CLOSE, L"fechar", L"Fechar janela", L"Win+W" },
    { A_QUIT, L"terminar_app", L"Terminar aplicação", L"Win+Q" },
    { A_MINIMIZE, L"minimizar", L"Minimizar a janela ativa", L"Alt+Down" },
    { A_FLOAT, L"flutuar", L"Flutuar / voltar ao mosaico", L"Win+T" },
    { A_FULL, L"ecra_inteiro", L"Ecrã inteiro", L"Win+F" },
    { A_TOGGLE_SPLIT, L"trocar_divisao", L"Trocar divisão (lado a lado / empilhado)", L"Win+J" },
    { A_SHRINK, L"encolher", L"Encolher na horizontal", L"Win+-" },
    { A_GROW, L"aumentar", L"Aumentar na horizontal", L"Win+=" },
    { A_SHRINK_V, L"encolher_vertical", L"Encolher na vertical", L"Win+Shift+-" },
    { A_GROW_V, L"aumentar_vertical", L"Aumentar na vertical", L"Win+Shift+=" },
    { A_TERMINAL, L"terminal", L"Abrir terminal", L"Win+Enter" },
    { A_LAUNCHER, L"lancador", L"Lançador de aplicações", L"Ctrl+Space" },
    { A_PAUSE, L"pausa", L"Pausar / retomar o Mosaico", L"Win+Shift+Space" },
    { A_DESK_PREV, L"ambiente_anterior", L"Área anterior", L"Win+Ctrl+Left" },
    { A_DESK_NEXT, L"ambiente_seguinte", L"Área seguinte", L"Win+Ctrl+Right" },
    { A_DESK_NEW, L"ambiente_novo", L"Área vazia", L"Win+Ctrl+D" },
    { A_MOVE_DESK_PREV, L"mover_ambiente_anterior", L"Mover janela para a área anterior", L"Win+Ctrl+Shift+Left" },
    { A_MOVE_DESK_NEXT, L"mover_ambiente_seguinte", L"Mover janela para a área seguinte", L"Win+Ctrl+Shift+Right" },
    { A_DESK_1 + 0, L"ambiente_1", L"Ir para a área 1", L"Win+1" },
    { A_DESK_1 + 1, L"ambiente_2", L"Ir para a área 2", L"Win+2" },
    { A_DESK_1 + 2, L"ambiente_3", L"Ir para a área 3", L"Win+3" },
    { A_DESK_1 + 3, L"ambiente_4", L"Ir para a área 4", L"Win+4" },
    { A_DESK_1 + 4, L"ambiente_5", L"Ir para a área 5", L"Win+5" },
    { A_DESK_1 + 5, L"ambiente_6", L"Ir para a área 6", L"Win+6" },
    { A_DESK_1 + 6, L"ambiente_7", L"Ir para a área 7", L"Win+7" },
    { A_DESK_1 + 7, L"ambiente_8", L"Ir para a área 8", L"Win+8" },
    { A_DESK_1 + 8, L"ambiente_9", L"Ir para a área 9", L"Win+9" },
    { A_MOVE_1 + 0, L"mover_para_1", L"Mover janela para a área 1", L"Win+Ctrl+Shift+1" },
    { A_MOVE_1 + 1, L"mover_para_2", L"Mover janela para a área 2", L"Win+Ctrl+Shift+2" },
    { A_MOVE_1 + 2, L"mover_para_3", L"Mover janela para a área 3", L"Win+Ctrl+Shift+3" },
    { A_MOVE_1 + 3, L"mover_para_4", L"Mover janela para a área 4", L"Win+Ctrl+Shift+4" },
    { A_MOVE_1 + 4, L"mover_para_5", L"Mover janela para a área 5", L"Win+Ctrl+Shift+5" },
    { A_MOVE_1 + 5, L"mover_para_6", L"Mover janela para a área 6", L"Win+Ctrl+Shift+6" },
    { A_MOVE_1 + 6, L"mover_para_7", L"Mover janela para a área 7", L"Win+Ctrl+Shift+7" },
    { A_MOVE_1 + 7, L"mover_para_8", L"Mover janela para a área 8", L"Win+Ctrl+Shift+8" },
    { A_MOVE_1 + 8, L"mover_para_9", L"Mover janela para a área 9", L"Win+Ctrl+Shift+9" },
};
static const int kNumBinds = sizeof gBinds / sizeof gBinds[0];

static std::wstring VkName(UINT vk) {
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return std::wstring(1, (wchar_t)vk);
    if (vk >= VK_F1 && vk <= VK_F24) return L"F" + std::to_wstring(vk - VK_F1 + 1);
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return L"Num" + std::to_wstring(vk - VK_NUMPAD0);
    switch (vk) {
    case VK_LEFT: return L"Left"; case VK_RIGHT: return L"Right"; case VK_UP: return L"Up"; case VK_DOWN: return L"Down";
    case VK_RETURN: return L"Enter"; case VK_SPACE: return L"Space"; case VK_TAB: return L"Tab"; case VK_ESCAPE: return L"Esc";
    case VK_BACK: return L"Backspace"; case VK_DELETE: return L"Delete"; case VK_INSERT: return L"Insert";
    case VK_HOME: return L"Home"; case VK_END: return L"End"; case VK_PRIOR: return L"PageUp"; case VK_NEXT: return L"PageDown";
    case VK_OEM_MINUS: return L"-"; case VK_OEM_PLUS: return L"="; case VK_OEM_COMMA: return L","; case VK_OEM_PERIOD: return L".";
    case VK_ADD: return L"NumPlus"; case VK_SUBTRACT: return L"NumMinus";
    }
    wchar_t b[16]; swprintf(b, 16, L"VK%02X", vk); return b;
}
static std::wstring VkDisplay(UINT vk) {
    switch (vk) { case VK_LEFT: return L"\u2190"; case VK_RIGHT: return L"\u2192"; case VK_UP: return L"\u2191"; case VK_DOWN: return L"\u2193";
    case VK_SPACE: return L"Espaço"; }
    if ((vk >= VK_OEM_1 && vk <= VK_OEM_3) || (vk >= VK_OEM_4 && vk <= VK_OEM_8) || vk == VK_OEM_102 || vk == VK_OEM_MINUS || vk == VK_OEM_PLUS || vk == VK_OEM_COMMA || vk == VK_OEM_PERIOD) {
        UINT c = MapVirtualKeyW(vk, MAPVK_VK_TO_CHAR) & 0xFFFF; if (c) return std::wstring(1, (wchar_t)towupper(c));
    }
    return VkName(vk);
}
static std::wstring ComboText(UINT mods, UINT vk, bool display) {
    if (!vk) return display ? L"(nenhum)" : L"";
    std::wstring r, sep = display ? L" + " : L"+";
    if (mods & M_WIN) r += L"Win" + sep;
    if (mods & M_CTRL) r += L"Ctrl" + sep;
    if (mods & M_ALT) r += L"Alt" + sep;
    if (mods & M_SHIFT) r += L"Shift" + sep;
    return r + (display ? VkDisplay(vk) : VkName(vk));
}
static bool ParseCombo(const std::wstring& txt, UINT& mods, UINT& vk) {
    mods = 0; vk = 0;
    std::wstring t; for (wchar_t c : txt) if (c != L' ') t += c;
    if (t.empty()) return true; // vazio = sem atalho
    std::vector<std::wstring> parts; std::wstring cur;
    for (size_t i = 0; i < t.size(); i++) {
        if (t[i] == L'+' && !cur.empty()) { parts.push_back(cur); cur.clear(); }
        else cur += t[i];
    }
    if (!cur.empty()) parts.push_back(cur);
    for (size_t i = 0; i + 1 < parts.size(); i++) {
        std::wstring m = Lower(parts[i]);
        if (m == L"win" || m == L"super") mods |= M_WIN; else if (m == L"ctrl" || m == L"control") mods |= M_CTRL;
        else if (m == L"alt") mods |= M_ALT; else if (m == L"shift") mods |= M_SHIFT; else return false;
    }
    std::wstring k = Lower(parts.back());
    if (k == L"+" || k == L"plus") { vk = VK_OEM_PLUS; return mods != 0; }
    for (UINT v = 1; v < 255; v++) if (Lower(VkName(v)) == k) { vk = v; break; }
    return vk != 0 && mods != 0;
}

// ---------------------------------------------------------------- configuração
struct Config {
    int areaOsdMs = 1800; int gap = 10, border = 3, animMs = 140, borderMs = 120, deskStepMs = 110;
    bool anim = true, borderOn = true, warpCursor = true, focusFollowsMouse = true, followMovedWindow = true, areas = true, areaOsd = true;
    COLORREF c1 = 0x33ccff, c2 = 0x00ff99; // RGB
    int borderAlpha = 238;
    int borderStyle = 0; // animação da borda: 0 deslize, 1 fade, 2 nenhuma
    bool autoUpdate = false; // instalar versões novas sem perguntar (desligado por defeito)
    std::wstring terminal = L"wt.exe";
    std::wstring rdpMac; // ip:porta do Mosaico do Mac, para o ponteiro acompanhar o foco por RDP
    std::vector<std::wstring> floatClasses, floatExes, ignoreExes;
} cfg;

static std::wstring gDir, gIni, gLog;
static FILE* gLogF = nullptr;

static void Log(const wchar_t* fmt, ...) {
    if (!gLogF) return;
    static SRWLOCK lock = SRWLOCK_INIT; // o hook de teclado escreve de outra thread
    AcquireSRWLockExclusive(&lock);
    SYSTEMTIME st; GetLocalTime(&st);
    fwprintf(gLogF, L"%02d:%02d:%02d.%03d ", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    va_list ap; va_start(ap, fmt); vfwprintf(gLogF, fmt, ap); va_end(ap);
    fputwc(L'\n', gLogF); fflush(gLogF);
    ReleaseSRWLockExclusive(&lock);
}

static std::vector<std::wstring> SplitList(const std::wstring& s) {
    std::vector<std::wstring> out; std::wstring cur;
    for (wchar_t c : s + L",") {
        if (c == L',' || c == L';') {
            size_t a = cur.find_first_not_of(L" \t"), b = cur.find_last_not_of(L" \t");
            if (a != std::wstring::npos) out.push_back(Lower(cur.substr(a, b - a + 1)));
            cur.clear();
        } else cur += c;
    }
    return out;
}
static std::wstring IniStr(const wchar_t* sec, const wchar_t* key, const wchar_t* def) {
    wchar_t buf[2048]; GetPrivateProfileStringW(sec, key, def, buf, 2048, gIni.c_str()); return buf;
}
static COLORREF ParseHex(const std::wstring& s, COLORREF def) {
    std::wstring t = s; if (!t.empty() && t[0] == L'#') t = t.substr(1);
    if (t.size() != 6) return def;
    wchar_t* end; unsigned long v = wcstoul(t.c_str(), &end, 16); return *end ? def : (COLORREF)v;
}

static const char* kDefaultIni =
    "; Mosaico - configuracao. Depois de mudar, usa \"Recarregar configuracao\" no icone da bandeja.\r\n"
    "[geral]\r\n"
    "; espaco entre janelas e a volta do ecra (px a 100%)\r\n"
    "gaps=10\r\n"
    "; animacoes das janelas: 1 ligado, 0 desligado (por RDP pode valer a pena desligar)\r\n"
    "animacoes=1\r\n"
    "duracao_ms=140\r\n"
    "; borda da janela com foco\r\n"
    "borda=1\r\n"
    "borda_px=3\r\n"
    "borda_ms=120\r\n"
    "; animacao da borda ao mudar de janela: deslize, fade ou nenhuma\r\n"
    "animacao_borda=deslize\r\n"
    "; instalar versoes novas sozinho, sem perguntar: 1 ligado, 0 desligado\r\n"
    "atualizar_sozinho=0\r\n"
    "cor1=33ccff\r\n"
    "cor2=00ff99\r\n"
    "opacidade_borda=238\r\n"
    "; mover o rato para a janela quando o foco muda de monitor pelo teclado\r\n"
    "mover_rato=1\r\n"
    "; o foco segue o rato: a janela por baixo do ponteiro fica com o foco ao passar (como no Hyprland)\r\n"
    "foco_segue_rato=1\r\n"
    "; ao mover uma janela para outro ambiente virtual, ir com ela\r\n"
    "seguir_janela_movida=1\r\n"
    "; areas por monitor (como no Hyprland): Win+1..9 troca so o monitor onde estas. 0 = usar os ambientes do Windows\r\n"
    "areas_por_monitor=1\r\n"
    "; mostrar o numero da area no centro do monitor ao trocar\r\n"
    "indicador_area=1\r\n"
    "indicador_area_ms=1800\r\n"
    "; Win+número: intervalo entre os deslizes por cada ambiente do meio (ms)\r\n"
    "ambientes_passo_ms=110\r\n"
    "terminal=wt.exe\r\n"
    "\r\n"
    "[janelas]\r\n"
    "; classes ou programas (.exe) que ficam sempre a flutuar, separados por virgulas\r\n"
    "flutuar_classes=\r\n"
    "flutuar_programas=\r\n"
    "; programas que o Mosaico ignora por completo\r\n"
    "ignorar_programas=\r\n"
    "\r\n"
    "[rdp]\r\n"
    "; ip:porta do Mosaico do Mac (ex. 192.168.1.10:47811): por RDP o ponteiro e do Mac, e o Mosaico avisa-o\r\n"
    "; para onde o levar quando muda o foco pelo teclado. Vazio = desligado\r\n"
    "mac=\r\n";

static void LoadConfig() {
    if (GetFileAttributesW(gIni.c_str()) == INVALID_FILE_ATTRIBUTES) {
        HANDLE f = CreateFileW(gIni.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
        if (f != INVALID_HANDLE_VALUE) { DWORD w; WriteFile(f, kDefaultIni, (DWORD)strlen(kDefaultIni), &w, nullptr); CloseHandle(f); }
    }
    const wchar_t* g = L"geral";
    cfg.gap = GetPrivateProfileIntW(g, L"gaps", 10, gIni.c_str());
    cfg.anim = GetPrivateProfileIntW(g, L"animacoes", 1, gIni.c_str()) != 0;
    cfg.animMs = std::max(1, (int)GetPrivateProfileIntW(g, L"duracao_ms", 140, gIni.c_str()));
    cfg.borderOn = GetPrivateProfileIntW(g, L"borda", 1, gIni.c_str()) != 0;
    cfg.border = std::max(1, (int)GetPrivateProfileIntW(g, L"borda_px", 3, gIni.c_str()));
    cfg.borderMs = std::max(1, (int)GetPrivateProfileIntW(g, L"borda_ms", 120, gIni.c_str()));
    { std::wstring st = Lower(IniStr(g, L"animacao_borda", L"deslize")); cfg.borderStyle = st == L"fade" ? 1 : st == L"nenhuma" ? 2 : 0; }
    cfg.c1 = ParseHex(IniStr(g, L"cor1", L"33ccff"), 0x33ccff);
    cfg.c2 = ParseHex(IniStr(g, L"cor2", L"00ff99"), 0x00ff99);
    cfg.borderAlpha = std::min(255, std::max(0, (int)GetPrivateProfileIntW(g, L"opacidade_borda", 238, gIni.c_str())));
    cfg.warpCursor = GetPrivateProfileIntW(g, L"mover_rato", 1, gIni.c_str()) != 0;
    cfg.focusFollowsMouse = GetPrivateProfileIntW(g, L"foco_segue_rato", 1, gIni.c_str()) != 0;
    cfg.followMovedWindow = GetPrivateProfileIntW(g, L"seguir_janela_movida", 1, gIni.c_str()) != 0;
    cfg.autoUpdate = GetPrivateProfileIntW(g, L"atualizar_sozinho", 0, gIni.c_str()) != 0;
    cfg.areas = GetPrivateProfileIntW(g, L"areas_por_monitor", 1, gIni.c_str()) != 0;
    cfg.areaOsd = GetPrivateProfileIntW(g, L"indicador_area", 1, gIni.c_str()) != 0;
    cfg.areaOsdMs = std::min(10000, std::max(200, (int)GetPrivateProfileIntW(g, L"indicador_area_ms", 1800, gIni.c_str())));
    cfg.terminal = IniStr(g, L"terminal", L"wt.exe");
    cfg.rdpMac = IniStr(L"rdp", L"mac", L"");
    cfg.deskStepMs = std::min(1000, std::max(0, (int)GetPrivateProfileIntW(g, L"ambientes_passo_ms", 110, gIni.c_str())));
    cfg.floatClasses = SplitList(IniStr(L"janelas", L"flutuar_classes", L""));
    cfg.floatExes = SplitList(IniStr(L"janelas", L"flutuar_programas", L""));
    cfg.ignoreExes = SplitList(IniStr(L"janelas", L"ignorar_programas", L""));
    for (auto& b : gBinds) {
        UINT m, v;
        if (!ParseCombo(IniStr(L"atalhos", b.key, b.def), m, v)) ParseCombo(b.def, m, v);
        // 0.5.1: os atalhos Ctrl+Alt passaram a Ctrl+Win (Ctrl+Alt+setas fica para o Mac, por RDP), e mover para a área N a Ctrl+Win+Shift+N
        static const struct { const wchar_t *key, *old; } kMoved[] = {
            { L"ambiente_anterior", L"Ctrl+Alt+Left" }, { L"ambiente_seguinte", L"Ctrl+Alt+Right" }, { L"ambiente_novo", L"Ctrl+Alt+D" },
            { L"mover_ambiente_anterior", L"Ctrl+Alt+Shift+Left" }, { L"mover_ambiente_seguinte", L"Ctrl+Alt+Shift+Right" },
            { L"mover_para_1", L"Win+Shift+1" }, { L"mover_para_2", L"Win+Shift+2" }, { L"mover_para_3", L"Win+Shift+3" }, { L"mover_para_4", L"Win+Shift+4" }, { L"mover_para_5", L"Win+Shift+5" }, { L"mover_para_6", L"Win+Shift+6" }, { L"mover_para_7", L"Win+Shift+7" }, { L"mover_para_8", L"Win+Shift+8" }, { L"mover_para_9", L"Win+Shift+9" } };
        for (auto& mv : kMoved) {
            UINT om, ov;
            if (!wcscmp(b.key, mv.key) && ParseCombo(mv.old, om, ov) && om == m && ov == v) {
                ParseCombo(b.def, m, v); WritePrivateProfileStringW(L"atalhos", b.key, b.def, gIni.c_str());
            }
        }
        b.mods = m; b.vk = v;
    }
}

// ---------------------------------------------------------------- estado
struct Node {
    HWND hwnd = nullptr;           // folha se != null
    Node *parent = nullptr, *a = nullptr, *b = nullptr;
    bool side = true;              // true: filhos lado a lado; false: um por cima do outro
    double ratio = 0.5;
    RECT rect{};
};
struct Mon { HMONITOR h; std::wstring name; RECT full, work; UINT dpi; };
struct Ws { std::wstring mon; GUID desk; int area = 1; Node* root = nullptr; HWND last = nullptr; HWND full = nullptr; };
struct Win { Ws* ws = nullptr; bool floating = false; GUID desk{}; int area = 1; std::wstring fmon; }; // fmon/area: janelas a flutuar

static HINSTANCE gInst;
static HWND gMsgWnd, gBorder;
static HHOOK gKbHook;
static HWINEVENTHOOK gEvHook1, gEvHook2, gEvHook3, gLocHook;
static DWORD gLocPid = 0;
static IVirtualDesktopManager* gVdm = nullptr;
static bool gPaused = false;
static std::vector<Mon> gMons;
static std::map<std::wstring, Ws*> gWs;
static std::unordered_map<HWND, Win> gWins;
static std::deque<HWND> gMru;
static GUID gCurDesk{};
static HWND gDragging = nullptr; static RECT gDragStart{};
static UINT gTaskbarCreated;
static NOTIFYICONDATAW gNid{};
static HICON gIcon;
static LARGE_INTEGER gFreq;

static double Now() { LARGE_INTEGER c; QueryPerformanceCounter(&c); return (double)c.QuadPart / gFreq.QuadPart; }
static int Scale(int v, UINT dpi) { return MulDiv(v, dpi, 96); }
static int W(const RECT& r) { return r.right - r.left; }
static int H(const RECT& r) { return r.bottom - r.top; }
static bool Eq(const RECT& a, const RECT& b) { return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom; }
static std::wstring GuidStr(const GUID& g) { wchar_t b[64]; StringFromGUID2(g, b, 64); return b; }

// ---------------------------------------------------------------- informação das janelas
static std::wstring ClassOf(HWND h) { wchar_t b[256] = {}; GetClassNameW(h, b, 256); return b; }
static std::wstring ExeOf(HWND h) {
    DWORD pid = 0; GetWindowThreadProcessId(h, &pid);
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!p) return L"";
    wchar_t b[MAX_PATH]; DWORD n = MAX_PATH; std::wstring r;
    if (QueryFullProcessImageNameW(p, 0, b, &n)) { r = b; size_t s = r.find_last_of(L"\\/"); if (s != std::wstring::npos) r = r.substr(s + 1); }
    CloseHandle(p); return Lower(r);
}
static bool Cloaked(HWND h) { DWORD c = 0; return SUCCEEDED(DwmGetWindowAttribute(h, DWMWA_CLOAKED, &c, sizeof c)) && c; }
static RECT Visual(HWND h) {
    RECT r{}; if (FAILED(DwmGetWindowAttribute(h, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof r))) GetWindowRect(h, &r); return r;
}
static RECT Margins(HWND h) { // diferença entre o retângulo da janela e o visível (bordas invisíveis)
    RECT wr; GetWindowRect(h, &wr); RECT v = Visual(h);
    return RECT{ v.left - wr.left, v.top - wr.top, wr.right - v.right, wr.bottom - v.bottom };
}
static HWND gLauncherWnd = nullptr;
static bool IsOwn(HWND h) { return h == gMsgWnd || h == gBorder || (h && h == gLauncherWnd); }

static bool BlacklistedClass(const std::wstring& c) {
    static const wchar_t* bl[] = { L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd", L"Progman", L"WorkerW",
        L"Windows.UI.Core.CoreWindow", L"XamlExplorerHostIslandWindow", L"TopLevelWindowForOverflowXamlIsland",
        L"ForegroundStaging", L"MultitaskingViewFrame", L"TaskListThumbnailWnd", L"NotifyIconOverflowWindow",
        L"#32768", L"tooltips_class32", L"Windows.Internal.Shell.TabProxyWindow", L"SysShadow",
        L"Shell_InputSwitchTopLevelWindow", L"LauncherTipWnd" };
    for (auto* b : bl) if (c == b) return true;
    return false;
}
// Janela de topo "normal": candidata a borda e a navegação.
static bool Eligible(HWND h) {
    if (!h || IsOwn(h) || !IsWindowVisible(h) || IsIconic(h)) return false;
    if (GetAncestor(h, GA_ROOT) != h) return false;
    LONG st = GetWindowLongW(h, GWL_STYLE), ex = GetWindowLongW(h, GWL_EXSTYLE);
    if (st & WS_CHILD) return false;
    if (ex & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) return false;
    if ((st & WS_CAPTION) != WS_CAPTION && !(st & WS_THICKFRAME)) return false;
    if (BlacklistedClass(ClassOf(h))) return false;
    RECT r = Visual(h); if (W(r) < 40 || H(r) < 30) return false;
    return true;
}
// Janela que o Mosaico gere (em mosaico ou a flutuar).
static bool Manageable(HWND h) {
    if (!Eligible(h)) return false;
    if (GetWindow(h, GW_OWNER)) return false; // diálogos com dono flutuam por natureza
    if (!cfg.ignoreExes.empty()) { auto e = ExeOf(h); for (auto& x : cfg.ignoreExes) if (x == e) return false; }
    return true;
}
// Janela de um programa aberto como administrador, com o Mosaico sem o ser: o Windows não deixa
// mexer-lhe, por isso fica a flutuar em vez de ocupar um lugar no mosaico que nunca consegue tomar.
static bool gElevated;
static bool HigherIntegrity(HWND h) {
    if (gElevated) return false;
    DWORD pid = 0; GetWindowThreadProcessId(h, &pid);
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (!p) return true;
    HANDLE t = nullptr; bool hi = false;
    if (OpenProcessToken(p, TOKEN_QUERY, &t)) {
        TOKEN_ELEVATION e{}; DWORD n = 0;
        hi = GetTokenInformation(t, TokenElevation, &e, sizeof e, &n) && e.TokenIsElevated;
        CloseHandle(t);
    } else hi = true;
    CloseHandle(p); return hi;
}
static bool ShouldFloat(HWND h) {
    if (HigherIntegrity(h)) return true;
    LONG st = GetWindowLongW(h, GWL_STYLE), ex = GetWindowLongW(h, GWL_EXSTYLE);
    if (!(st & WS_THICKFRAME)) return true;              // não redimensiona
    if (ex & (WS_EX_DLGMODALFRAME | WS_EX_TOPMOST)) return true;
    std::wstring c = ClassOf(h);
    if (c == L"#32770" || c == L"OperationStatusWindow") return true;
    auto lc = Lower(c); for (auto& x : cfg.floatClasses) if (x == lc) return true;
    if (!cfg.floatExes.empty()) { auto e = ExeOf(h); for (auto& x : cfg.floatExes) if (x == e) return true; }
    return false;
}
static const GUID& CurDesk();
static GUID DeskOf(HWND h) {
    GUID g{};
    if (gVdm && SUCCEEDED(gVdm->GetWindowDesktopId(h, &g)) && !IsEqualGUID(g, GUID_NULL)) return g;
    return CurDesk();
}
static double Now();
static void SetForegroundDesk(HWND h) {
    GUID g{}; double t0 = Now();
    if (gVdm && SUCCEEDED(gVdm->GetWindowDesktopId(h, &g)) && !IsEqualGUID(g, GUID_NULL)) gCurDesk = g;
    double ms = (Now() - t0) * 1000; if (ms > 20) Log(L"ambiente virtual demorou %.0f ms", ms);
}
// A pergunta "em que ambiente de trabalho virtual está esta janela" vai ao Explorador e pode
// demorar centenas de ms. Por isso não se faz a cada mudança de foco: guarda-se a janela e
// só se pergunta quando for mesmo preciso (abrir/mover janelas).
static HWND gDeskHint = nullptr;
static const GUID& CurDesk() {
    if (gDeskHint) { HWND h = gDeskHint; gDeskHint = nullptr; if (IsWindow(h)) SetForegroundDesk(h); }
    return gCurDesk;
}

// ---------------------------------------------------------------- monitores
static BOOL CALLBACK MonEnum(HMONITOR hm, HDC, LPRECT, LPARAM) {
    MONITORINFOEXW mi{}; mi.cbSize = sizeof mi; GetMonitorInfoW(hm, &mi);
    UINT dx = 96, dy = 96; GetDpiForMonitor(hm, MDT_EFFECTIVE_DPI, &dx, &dy);
    gMons.push_back(Mon{ hm, mi.szDevice, mi.rcMonitor, mi.rcWork, dx });
    return TRUE;
}
static Mon* MonByName(const std::wstring& n) { for (auto& m : gMons) if (m.name == n) return &m; return nullptr; }
static Mon* MonOfHandle(HMONITOR h) { for (auto& m : gMons) if (m.h == h) return &m; return gMons.empty() ? nullptr : &gMons[0]; }
static Mon* MonOfWindow(HWND h) { return MonOfHandle(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST)); }
static Mon* MonOfPoint(POINT p) { return MonOfHandle(MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST)); }
static Mon* MonPrimary() { return MonOfPoint(POINT{ 0, 0 }); }

// Áreas por monitor (como os workspaces do Hyprland): cada monitor tem a sua área ativa, de 1 a 9.
static std::map<std::wstring, int> gArea;
static int AreaOf(const std::wstring& mon) {
    if (!cfg.areas) return 1;
    auto it = gArea.find(mon); return it == gArea.end() ? 1 : it->second;
}
static Ws* GetWsA(const std::wstring& mon, const GUID& desk, int area) {
    std::wstring k = mon + L"|" + GuidStr(desk) + L"|" + std::to_wstring(area);
    auto it = gWs.find(k); if (it != gWs.end()) return it->second;
    Ws* w = new Ws; w->mon = mon; w->desk = desk; w->area = area; gWs[k] = w; return w;
}
static Ws* GetWs(const std::wstring& mon, const GUID& desk) { return GetWsA(mon, desk, AreaOf(mon)); }
// janelas escondidas por estarem noutra área: método usado (1 cloak do Explorador, 2 ShowWindow)
static std::map<HWND, int> gHidden;
static std::set<HWND> gHiding; // a deslizar para fora, escondem-se no fim da animação

// ---------------------------------------------------------------- árvore dwindle
static Node* FindLeaf(Node* n, HWND h) {
    if (!n) return nullptr;
    if (n->hwnd) return n->hwnd == h ? n : nullptr;
    Node* r = FindLeaf(n->a, h); return r ? r : FindLeaf(n->b, h);
}
static void Leaves(Node* n, std::vector<Node*>& out) {
    if (!n) return;
    if (n->hwnd) { out.push_back(n); return; }
    Leaves(n->a, out); Leaves(n->b, out);
}
static void Compute(Node* n, RECT r, int gap) {
    n->rect = r; if (n->hwnd) return;
    if (n->side) {
        int w = W(r) - gap, wa = (int)lround(w * n->ratio);
        Compute(n->a, RECT{ r.left, r.top, r.left + wa, r.bottom }, gap);
        Compute(n->b, RECT{ r.left + wa + gap, r.top, r.right, r.bottom }, gap);
    } else {
        int h = H(r) - gap, ha = (int)lround(h * n->ratio);
        Compute(n->a, RECT{ r.left, r.top, r.right, r.top + ha }, gap);
        Compute(n->b, RECT{ r.left, r.top + ha + gap, r.right, r.bottom }, gap);
    }
}
static int GapFor(Mon* m) { return Scale(cfg.gap, m ? m->dpi : 96); }
static void ComputeWs(Ws* ws) {
    Mon* m = MonByName(ws->mon); if (!m || !ws->root) return;
    int g = GapFor(m);
    RECT r{ m->work.left + g, m->work.top + g, m->work.right - g, m->work.bottom - g };
    Compute(ws->root, r, g);
}
static void Replace(Ws* ws, Node* oldN, Node* newN) {
    Node* p = oldN->parent; newN->parent = p;
    if (!p) ws->root = newN; else if (p->a == oldN) p->a = newN; else p->b = newN;
}
static void InsertLeaf(Ws* ws, HWND h, HWND target) {
    Node* leaf = new Node; leaf->hwnd = h;
    if (!ws->root) { ws->root = leaf; return; }
    ComputeWs(ws);
    Node* t = FindLeaf(ws->root, target);
    if (!t) t = FindLeaf(ws->root, ws->last);
    if (!t) { std::vector<Node*> ls; Leaves(ws->root, ls); t = ls.back(); }
    Node* s = new Node;
    s->side = W(t->rect) >= H(t->rect);
    Replace(ws, t, s);
    s->a = t; s->b = leaf; t->parent = s; leaf->parent = s;
}
static void RemoveLeaf(Ws* ws, HWND h) {
    Node* n = FindLeaf(ws->root, h); if (!n) return;
    if (n == ws->root) { ws->root = nullptr; delete n; }
    else {
        Node* p = n->parent; Node* sib = p->a == n ? p->b : p->a;
        Replace(ws, p, sib); delete p; delete n;
    }
    if (ws->last == h) ws->last = nullptr;
    if (ws->full == h) ws->full = nullptr;
}

// ---------------------------------------------------------------- animação
struct Anim { HWND h; RECT from, to, margins, lastSent; double t0; int skipped; bool hideEnd = false; RECT restore{}; };
static std::vector<Anim> gAnims;
static double EaseOut(double t) { double u = 1 - t; return 1 - u * u * u; }
static RECT Lerp(const RECT& a, const RECT& b, double e) {
    return RECT{ (LONG)lround(a.left + (b.left - a.left) * e), (LONG)lround(a.top + (b.top - a.top) * e),
                 (LONG)lround(a.right + (b.right - a.right) * e), (LONG)lround(a.bottom + (b.bottom - a.bottom) * e) };
}
static Anim* FindAnim(HWND h) { for (auto& a : gAnims) if (a.h == h) return &a; return nullptr; }
static RECT AnimCurrent(const Anim& a, double now) {
    double t = std::min(1.0, (now - a.t0) / (cfg.animMs / 1000.0)); return Lerp(a.from, a.to, EaseOut(t));
}
// Retângulo visível "vivo" (a meio de uma animação devolve a posição interpolada)
static RECT LiveRect(HWND h) { Anim* a = FindAnim(h); return a ? AnimCurrent(*a, Now()) : Visual(h); }
static RECT FinalRect(HWND h) { Anim* a = FindAnim(h); return a ? a->to : Visual(h); }

static void PlaceRaw(HWND h, const RECT& vis, const RECT& m, bool async) {
    RECT w{ vis.left - m.left, vis.top - m.top, vis.right + m.right, vis.bottom + m.bottom };
    SetWindowPos(h, nullptr, w.left, w.top, W(w), H(w),
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER | (async ? SWP_ASYNCWINDOWPOS : 0));
}
static void BorderTick(double now);
static bool gBorderAnimating();

static void MoveTo(HWND h, RECT to, bool animate) {
    if (IsIconic(h)) return;
    if (IsZoomed(h)) ShowWindow(h, SW_SHOWNOACTIVATE);
    Anim* ex = FindAnim(h);
    double now = Now();
    if (!animate || !cfg.anim || Cloaked(h)) {
        if (ex) gAnims.erase(gAnims.begin() + (ex - gAnims.data()));
        if (!Eq(Visual(h), to)) PlaceRaw(h, to, Margins(h), true);
        return;
    }
    RECT from = ex ? AnimCurrent(*ex, now) : Visual(h);
    if (ex) { if (Eq(ex->to, to)) return; ex->from = from; ex->to = to; ex->t0 = now; ex->skipped = 0; ex->hideEnd = false; return; }
    if (Eq(from, to)) return;
    RECT m = Margins(h);
    gAnims.push_back(Anim{ h, from, to, m, RECT{ -99999, 0, 0, 0 }, now, 0 });
}
static void FinishHide(HWND h, RECT back, RECT m);
static void AnimTick(double now) {
    double dur = cfg.animMs / 1000.0;
    for (size_t i = 0; i < gAnims.size();) {
        Anim& a = gAnims[i];
        if (!IsWindow(a.h)) { gAnims.erase(gAnims.begin() + i); continue; }
        double t = std::min(1.0, (now - a.t0) / dur);
        RECT r = Lerp(a.from, a.to, EaseOut(t));
        bool last = t >= 1.0;
        // apps lentas: se ainda não aplicaram o último pedido, salta frames em vez de acumular
        if (!last && a.lastSent.left != -99999 && a.skipped < 2) {
            RECT wr; GetWindowRect(a.h, &wr);
            if (!Eq(wr, a.lastSent)) { a.skipped++; i++; continue; }
        }
        a.skipped = 0;
        PlaceRaw(a.h, r, a.margins, true);
        a.lastSent = RECT{ r.left - a.margins.left, r.top - a.margins.top, r.right + a.margins.right, r.bottom + a.margins.bottom };
        if (last) {
            if (a.hideEnd) { HWND h = a.h; RECT back = a.restore, m = a.margins; gAnims.erase(gAnims.begin() + i); FinishHide(h, back, m); continue; }
            gAnims.erase(gAnims.begin() + i); continue;
        }
        i++;
    }
}
static bool LauncherAnimating();
static bool Animating() { return !gAnims.empty() || gBorderAnimating() || LauncherAnimating(); }

// ---------------------------------------------------------------- borda
static HDC gBDC; static HBITMAP gBBmp, gBOld; static uint32_t* gBBits; static int gBW = 0, gBH = 0;
static HWND gBTarget = nullptr; static bool gBVisible = false;
static RECT gBCur{}; static int gBRadius = 0, gBThick = 0, gBPrevW = 0, gBPrevH = 0, gBPrevBand = 0;
// animações da borda: 1 deslizar para a janela nova, 2 aparecer (esbater + crescer), 3 desaparecer (esbater),
// 4 fade (esbate na janela antiga e aparece na nova)
enum { BA_NONE, BA_SLIDE, BA_APPEAR, BA_VANISH, BA_FADE };
static int gBMode = BA_NONE; static double gBT0 = -1; static RECT gBFrom{}; static BYTE gBAlpha = 255, gBAlphaFrom = 255;

static bool gBorderAnimating() { return gBMode != BA_NONE; }

static int CornerRadius(HWND h, UINT dpi) {
    static int build = -1;
    if (build < 0) {
        build = 0; typedef LONG(WINAPI * RtlGetVersionFn)(PRTL_OSVERSIONINFOW);
        auto fn = (RtlGetVersionFn)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
        RTL_OSVERSIONINFOW vi{}; vi.dwOSVersionInfoSize = sizeof vi; if (fn && fn(&vi) == 0) build = vi.dwBuildNumber;
    }
    if (build < 22000 || IsZoomed(h)) return 0;
    DWORD pref = 0; DwmGetWindowAttribute(h, DWMWA_WINDOW_CORNER_PREFERENCE_, &pref, sizeof pref);
    if (pref == 1) return 0;            // DWMWCP_DONOTROUND
    if (pref == 3) return Scale(4, dpi); // DWMWCP_ROUNDSMALL
    return Scale(8, dpi);
}
static void EnsureDib(int w, int h) {
    if (w <= gBW && h <= gBH && gBBits) return;
    int nw = std::max(w, gBW), nh = std::max(h, gBH);
    BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = nw; bi.bmiHeader.biHeight = -nh;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr; HBITMAP bmp = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bmp) return;
    if (!gBDC) gBDC = CreateCompatibleDC(nullptr);
    if (gBBmp) { SelectObject(gBDC, gBOld); DeleteObject(gBBmp); }
    gBOld = (HBITMAP)SelectObject(gBDC, bmp); gBBmp = bmp; gBBits = (uint32_t*)bits; gBW = nw; gBH = nh;
    memset(gBBits, 0, (size_t)nw * nh * 4); gBPrevW = gBPrevH = 0;
}
template <class F> static void ForBand(int w, int h, int band, F f) {
    for (int y = 0; y < h; y++) {
        if (y < band || y >= h - band) { for (int x = 0; x < w; x++) f(x, y); }
        else { for (int x = 0; x < std::min(band, w); x++) f(x, y); for (int x = std::max(band, w - band); x < w; x++) f(x, y); }
    }
}
static float SdRound(float px, float py, float cx, float cy, float hx, float hy, float r) {
    float qx = fabsf(px - cx) - (hx - r), qy = fabsf(py - cy) - (hy - r);
    float mx = std::max(qx, 0.f), my = std::max(qy, 0.f);
    return sqrtf(mx * mx + my * my) + std::min(std::max(qx, qy), 0.f) - r;
}
static void BorderRender(int w, int h, int radius, int thick) {
    EnsureDib(w, h); if (!gBBits) return;
    if (gBPrevW) ForBand(gBPrevW, gBPrevH, gBPrevBand, [&](int x, int y) { gBBits[(size_t)y * gBW + x] = 0; });
    int band = std::max(radius, thick) + 2;
    float cx = w / 2.f, cy = h / 2.f, hx = w / 2.f, hy = h / 2.f;
    float ri = std::max(0.f, (float)radius - thick);
    int r1 = GetRValue(cfg.c1), g1 = GetGValue(cfg.c1), b1 = GetBValue(cfg.c1); // COLORREF guardado como 0xRRGGBB
    // cfg.c1/c2 são 0xRRGGBB, por isso GetRValue lê o B: troca aqui
    std::swap(r1, b1);
    int r2 = GetRValue(cfg.c2), g2 = GetGValue(cfg.c2), b2 = GetBValue(cfg.c2); std::swap(r2, b2);
    float denom = (float)std::max(1, w + h);
    ForBand(w, h, band, [&](int x, int y) {
        float px = x + .5f, py = y + .5f;
        float co = std::min(1.f, std::max(0.f, .5f - SdRound(px, py, cx, cy, hx, hy, (float)radius)));
        float ci = std::min(1.f, std::max(0.f, .5f - SdRound(px, py, cx, cy, hx - thick, hy - thick, ri)));
        float a = co - ci;
        if (a <= 0.f) { gBBits[(size_t)y * gBW + x] = 0; return; }
        float t = (x + y) / denom;
        float A = a * cfg.borderAlpha;
        uint32_t R = (uint32_t)((r1 + (r2 - r1) * t) * A / 255.f), G = (uint32_t)((g1 + (g2 - g1) * t) * A / 255.f),
                 B = (uint32_t)((b1 + (b2 - b1) * t) * A / 255.f);
        gBBits[(size_t)y * gBW + x] = ((uint32_t)A << 24) | (R << 16) | (G << 8) | B;
    });
    gBPrevW = w; gBPrevH = h; gBPrevBand = band;
}
static HWND BorderInsertAfter() {
    if (!gBTarget) return HWND_TOP;
    LONG ex = GetWindowLongW(gBTarget, GWL_EXSTYLE);
    if (ex & WS_EX_TOPMOST) return HWND_TOPMOST;
    HWND prev = GetWindow(gBTarget, GW_HWNDPREV);
    while (prev == gBorder) prev = GetWindow(prev, GW_HWNDPREV);
    if (prev && !(GetWindowLongW(prev, GWL_EXSTYLE) & WS_EX_TOPMOST)) return prev;
    return HWND_TOP;
}
static void BorderPut(RECT r, BYTE alpha) {
    if (W(r) <= 0 || H(r) <= 0) return;
    Mon* m = MonOfWindow(gBTarget);
    UINT dpi = m ? m->dpi : 96;
    int radius = CornerRadius(gBTarget, dpi), thick = Scale(cfg.border, dpi);
    bool redraw = W(r) != W(gBCur) || H(r) != H(gBCur) || radius != gBRadius || thick != gBThick || !gBVisible;
    if (redraw || alpha != gBAlpha) {
        if (redraw) { BorderRender(W(r), H(r), radius, thick); gBRadius = radius; gBThick = thick; }
        POINT pt{ r.left, r.top }, src{ 0, 0 }; SIZE sz{ W(r), H(r) };
        BLENDFUNCTION bf{ AC_SRC_OVER, 0, alpha, AC_SRC_ALPHA };
        UpdateLayeredWindow(gBorder, nullptr, &pt, &sz, gBDC, &src, 0, &bf, ULW_ALPHA);
        gBAlpha = alpha;
    }
    SetWindowPos(gBorder, BorderInsertAfter(), r.left, r.top, 0, 0,
                 SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_SHOWWINDOW);
    gBCur = r; gBVisible = true;
}
static void BorderHide() { // esconde já (mudar de ambiente virtual, pausa)
    if (gBVisible) ShowWindow(gBorder, SW_HIDE);
    gBVisible = false; gBMode = BA_NONE;
}
static void BorderFadeOut() { // desaparece em esbatido (minimizar, fechar, foco numa janela sem borda)
    if (!gBVisible || cfg.borderStyle == 2) { BorderHide(); return; }
    if (gBMode == BA_VANISH) return;
    gBMode = BA_VANISH; gBT0 = Now(); gBAlphaFrom = gBAlpha;
}
static bool BorderWanted(HWND h) {
    if (!cfg.borderOn || gPaused || !h || !Eligible(h) || Cloaked(h)) return false;
    auto it = gWins.find(h);
    if (it != gWins.end() && it->second.ws && it->second.ws->full == h) return false;
    // ecrã inteiro "real" (jogos, vídeo, RDP em ecrã inteiro): sem borda
    Mon* m = MonOfWindow(h); RECT v = Visual(h);
    if (m && Eq(v, m->full)) return false;
    return true;
}
// Porque é que uma janela que recebeu o foco fica sem borda (vai para o registo, uma vez por janela)
static void LogNoBorder(HWND h) {
    static std::set<HWND> seen; if (!h || seen.count(h)) return; seen.insert(h); if (seen.size() > 500) seen.clear();
    const wchar_t* why = !cfg.borderOn ? L"borda desligada" : gPaused ? L"em pausa" : !IsWindowVisible(h) ? L"invisível"
        : IsIconic(h) ? L"minimizada" : GetAncestor(h, GA_ROOT) != h ? L"não é de topo" : Cloaked(h) ? L"escondida pelo Windows (cloaked)" : nullptr;
    LONG st = GetWindowLongW(h, GWL_STYLE), ex = GetWindowLongW(h, GWL_EXSTYLE); RECT r = Visual(h);
    if (!why) why = (st & WS_CHILD) ? L"filha" : (ex & WS_EX_TOOLWINDOW) ? L"janela de ferramentas" : (ex & WS_EX_NOACTIVATE) ? L"não ativável"
        : ((st & WS_CAPTION) != WS_CAPTION && !(st & WS_THICKFRAME)) ? L"sem moldura" : BlacklistedClass(ClassOf(h)) ? L"classe excluída"
        : (W(r) < 40 || H(r) < 30) ? L"muito pequena" : L"ecrã inteiro";
    Log(L"sem borda %p: %s (classe %s, %s, estilo %08lx/%08lx, %ldx%ld)", h, why, ClassOf(h).c_str(), ExeOf(h).c_str(), st, ex, W(r), H(r));
}
static void BorderSetTarget(HWND h) {
    if (!BorderWanted(h)) { LogNoBorder(h); gBTarget = h; BorderFadeOut(); return; }
    if (h == gBTarget && gBVisible && gBMode != BA_VANISH) return;
    bool wasVisible = gBVisible;
    gBTarget = h;
    Log(L"borda -> %p", h);
    if (cfg.borderStyle == 2) { gBMode = BA_NONE; BorderPut(LiveRect(h), 255); return; }
    gBT0 = Now(); gBFrom = gBCur; gBAlphaFrom = wasVisible ? gBAlpha : 0;
    gBMode = !wasVisible ? BA_APPEAR : cfg.borderStyle == 1 ? BA_FADE : BA_SLIDE;
}
static RECT Inset(RECT r, int d) { return RECT{ r.left + d, r.top + d, r.right - d, r.bottom - d }; }
static void BorderTick(double now) {
    if (gBMode == BA_NONE && !gBTarget) return;
    double dur = (gBMode == BA_VANISH ? cfg.borderMs * 0.8 : cfg.borderMs) / 1000.0;
    double t = gBMode == BA_NONE ? 1.0 : std::min(1.0, (now - gBT0) / dur), e = EaseOut(t);
    if (gBMode == BA_VANISH) {
        BorderPut(gBCur, (BYTE)lround(gBAlphaFrom * (1 - e)));
        if (t >= 1.0) BorderHide();
        return;
    }
    if (!gBTarget) return;
    if (!BorderWanted(gBTarget)) { BorderFadeOut(); return; }
    RECT live = LiveRect(gBTarget);
    if (gBMode == BA_SLIDE) {
        BorderPut(Lerp(gBFrom, live, e), (BYTE)lround(gBAlphaFrom + (255 - gBAlphaFrom) * e));
    } else if (gBMode == BA_FADE) { // primeira metade: esbate no sítio antigo; segunda: aparece no novo
        if (t < 0.5) BorderPut(gBFrom, (BYTE)lround(gBAlphaFrom * (1 - t * 2)));
        else BorderPut(live, (BYTE)lround(255 * EaseOut((t - 0.5) * 2)));
    } else if (gBMode == BA_APPEAR) {
        Mon* m = MonOfWindow(gBTarget);
        int grow = cfg.borderStyle == 0 ? Scale(8, m ? m->dpi : 96) : 0; // no fade só esbate, sem crescer
        BorderPut(Inset(live, (int)lround(grow * (1 - e))), (BYTE)lround(255 * e));
    } else if (!Eq(live, gBCur) || !gBVisible || gBAlpha != 255) BorderPut(live, 255);
    if (gBMode != BA_NONE && t >= 1.0) {
        Log(L"borda animada em %.0f ms", (now - gBT0) * 1000);
        gBMode = BA_NONE; BorderPut(live, 255);
    }
}
static void BorderFollow() { // a janela com foco mexeu-se (arrasto, redimensionar, a própria app)
    if (!gBTarget || FindAnim(gBTarget) || gBMode != BA_NONE) return;
    if (!BorderWanted(gBTarget)) { BorderFadeOut(); return; }
    RECT v = Visual(gBTarget);
    if (!Eq(v, gBCur) || !gBVisible) BorderPut(v, 255);
}

// ---------------------------------------------------------------- layout
// Janelas com tamanho mínimo maior do que o espaço que o mosaico lhes dá (ex.: Configurações, algumas apps):
// o Windows não as deixa encolher e elas sairiam para o monitor ao lado. O Mosaico aprende o tamanho que
// cada uma recusou (gMinSz) e passa a pô-la desse tamanho, empurrada para dentro do monitor.
static std::map<HWND, SIZE> gMinSz;
// Uma janela só "recusou" encolher se for vista duas vezes seguidas com o mesmo tamanho a mais (gFitSeen):
// à primeira pode só ainda não ter respondido ao pedido (apps lentas, sobretudo logo a seguir a religar por RDP).
static std::map<HWND, SIZE> gFitSeen;
// Monitores a mudar (RDP a ligar/desligar): até esta hora não se aprende nada, as janelas ainda vêm do arranjo antigo
static double gFitQuietUntil = 0;
static RECT FitTarget(HWND h, RECT to, Mon* m) {
    auto it = gMinSz.find(h); if (it == gMinSz.end() || !m) return to;
    RECT r = to;
    if (W(r) < it->second.cx) r.right = r.left + it->second.cx;
    if (H(r) < it->second.cy) r.bottom = r.top + it->second.cy;
    int g = GapFor(m); RECT wa{ m->work.left + g, m->work.top + g, m->work.right - g, m->work.bottom - g };
    if (r.right > wa.right) OffsetRect(&r, wa.right - r.right, 0);
    if (r.left < wa.left) OffsetRect(&r, wa.left - r.left, 0);
    if (r.bottom > wa.bottom) OffsetRect(&r, 0, wa.bottom - r.bottom);
    if (r.top < wa.top) OffsetRect(&r, 0, wa.top - r.top);
    return r;
}
static void Layout(Ws* ws, bool animate) {
    if (!ws || gPaused) return;
    Mon* m = MonByName(ws->mon); if (!m) return;
    ComputeWs(ws);
    std::vector<Node*> ls; Leaves(ws->root, ls);
    for (Node* n : ls) {
        if (!IsWindow(n->hwnd) || gHiding.count(n->hwnd)) continue;
        bool anim = animate && !gHidden.count(n->hwnd);
        if (n->hwnd == ws->full) {
            MoveTo(n->hwnd, m->full, anim);
            SetWindowPos(n->hwnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
        } else MoveTo(n->hwnd, FitTarget(n->hwnd, n->rect, m), anim);
    }
    SetTimer(gMsgWnd, TIMER_FIT, 350, nullptr); // depois de as janelas assentarem, confirma que nenhuma saiu do monitor
}
// Confirma o tamanho real das janelas em mosaico: a que ficou maior do que o pedido e sai do monitor
// fica registada em gMinSz e o mosaico desse monitor é refeito (já a contar com isso)
static void FitCheck() {
    if (gPaused || !gAnims.empty()) { SetTimer(gMsgWnd, TIMER_FIT, 200, nullptr); return; }
    if (Now() < gFitQuietUntil) { SetTimer(gMsgWnd, TIMER_FIT, 500, nullptr); return; }
    std::set<Ws*> redo;
    for (auto& kv : gWins) {
        HWND h = kv.first; Ws* ws = kv.second.ws;
        if (!ws || kv.second.floating || ws->full == h || !IsWindowVisible(h) || IsIconic(h) || Cloaked(h) || gHidden.count(h) || gHiding.count(h)) continue;
        Mon* m = MonByName(ws->mon); if (!m) continue;
        RECT v = Visual(h), wa = m->work;
        bool out = v.right > wa.right + 1 || v.left < wa.left - 1 || v.bottom > wa.bottom + 1 || v.top < wa.top - 1;
        if (!out) { gFitSeen.erase(h); continue; }
        // nunca maior do que o espaço do monitor: uma janela que nem aí cabe não se estica para os monitores ao lado
        int g = GapFor(m);
        SIZE need{ std::min((LONG)W(v), (LONG)std::max(1, W(wa) - 2 * g)), std::min((LONG)H(v), (LONG)std::max(1, H(wa) - 2 * g)) }; auto it = gMinSz.find(h);
        if (it != gMinSz.end() && it->second.cx >= need.cx && it->second.cy >= need.cy) continue; // já contava com isto
        // só é recusa se ficou maior do que o pedido...
        Node* leaf = FindLeaf(ws->root, h); if (!leaf) continue;
        ComputeWs(ws); RECT want = FitTarget(h, leaf->rect, m);
        if (W(v) <= W(want) + 1 && H(v) <= H(want) + 1) { gFitSeen.erase(h); continue; }
        // ...e se, pedido outra vez, continua exatamente igual
        auto seen = gFitSeen.find(h);
        if (seen == gFitSeen.end() || seen->second.cx != W(v) || seen->second.cy != H(v)) {
            gFitSeen[h] = SIZE{ W(v), H(v) }; redo.insert(ws); continue;
        }
        gFitSeen.erase(h);
        gMinSz[h] =SIZE{ std::max(need.cx, it != gMinSz.end() ? it->second.cx : 0L), std::max(need.cy, it != gMinSz.end() ? it->second.cy : 0L) };
        Log(L"janela %p não encolhe abaixo de %dx%d: fica dentro do monitor", h, (int)gMinSz[h].cx, (int)gMinSz[h].cy);
        redo.insert(ws);
    }
    for (Ws* ws : redo) Layout(ws, true);
}
static void LayoutAll(bool animate) { for (auto& kv : gWs) Layout(kv.second, animate); }

static void UpdateLocHook(HWND h) {
    DWORD pid = 0; if (h) GetWindowThreadProcessId(h, &pid);
    if (pid == gLocPid && gLocHook) return;
    if (gLocHook) UnhookWinEvent(gLocHook);
    gLocHook = nullptr; gLocPid = pid;
    extern void CALLBACK WinEvt(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD);
    if (pid) gLocHook = SetWinEventHook(EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE, nullptr, WinEvt, pid, 0,
                                        WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
}

// ---------------------------------------------------------------- gestão de janelas
static HWND gLastTiledFocus = nullptr;
static Mon* FocusMon() {
    POINT p; GetCursorPos(&p); return MonOfPoint(p);
}
// ownMonitor: janelas que já existiam (arranque, restaurar) ficam no monitor onde estão;
// janelas novas vão para o monitor com foco (onde está o rato), como no Hyprland
// Sessão anterior (o Mosaico reiniciou, ex.: atualização): em que monitor e área estava cada janela,
// e a ordem no mosaico. Ao sair, as janelas das outras áreas são mostradas (para nada ficar perdido se o
// Mosaico não voltar); ao arrancar voltam para a área delas em vez de irem todas para a área ativa.
struct SessWin { std::wstring mon; int area; int order; };
static std::map<HWND, SessWin> gSess;
// gHome: ver ParkWindows (monitores que desaparecem)
struct Home { std::wstring mon; RECT monRect; GUID desk; int area; int order; Ws* parked; bool floating; RECT rel; };
static std::map<HWND, Home> gHome;
static void AddWindow(HWND h, bool ownMonitor) {
    if (gWins.count(h)) return;
    Win w; w.desk = DeskOf(h); w.floating = ShouldFloat(h);
    auto sv = gSess.find(h);
    Mon* sm = sv != gSess.end() ? MonByName(sv->second.mon) : nullptr;
    if (!w.floating) {
        Mon* m = ownMonitor ? MonOfWindow(h) : FocusMon(); if (!m) m = MonOfWindow(h);
        if (sm) m = sm;
        Ws* ws = sm ? GetWsA(m->name, w.desk, sv->second.area) : GetWs(m->name, w.desk);
        ws->full = nullptr;
        HWND fg = GetForegroundWindow();
        HWND target = (fg != h && FindLeaf(ws->root, fg)) ? fg : ws->last;
        InsertLeaf(ws, h, target);
        w.ws = ws;
        gWins[h] = w;
        Log(L"+ %p %s [%s] mosaico em %s", h, ClassOf(h).c_str(), ExeOf(h).c_str(), m->name.c_str());
        Layout(ws, true);
        SetTimer(gMsgWnd, TIMER_REAPPLY1, 120, nullptr);
        SetTimer(gMsgWnd, TIMER_REAPPLY2, 450, nullptr);
    } else {
        Mon* m = sm ? sm : MonOfWindow(h); if (m) { w.fmon = m->name; w.area = sm ? sv->second.area : AreaOf(m->name); }
        gWins[h] = w;
        Log(L"+ %p %s [%s] a flutuar", h, ClassOf(h).c_str(), ExeOf(h).c_str());
    }
}
static void UnhideWin(HWND h);
static void RemoveWindow(HWND h) {
    gMinSz.erase(h); gFitSeen.erase(h); gHome.erase(h);
    auto it = gWins.find(h); if (it == gWins.end()) return;
    Ws* ws = it->second.ws; gWins.erase(it);
    gHiding.erase(h);
    if (gHidden.count(h)) UnhideWin(h);
    if (Anim* a = FindAnim(h)) gAnims.erase(gAnims.begin() + (a - gAnims.data()));
    gMru.erase(std::remove(gMru.begin(), gMru.end(), h), gMru.end());
    if (gLastTiledFocus == h) gLastTiledFocus = nullptr;
    if (ws) { RemoveLeaf(ws, h); Log(L"- %p", h); Layout(ws, true); }
    if (gBTarget == h) BorderFadeOut();
}
// Rede de segurança da árvore: cada janela só pode ter uma folha, no mosaico a que pertence. Folhas
// órfãs ou repetidas (monitores a aparecer e desaparecer no RDP, eventos fora de ordem) deixavam um
// lugar vazio no ecrã.
static void SanitizeTrees() {
    std::set<HWND> seen;
    for (auto& kv : gWs) {
        Ws* ws = kv.second; std::vector<Node*> ls; Leaves(ws->root, ls);
        bool changed = false;
        for (Node* n : ls) {
            HWND h = n->hwnd; auto it = gWins.find(h);
            if (it == gWins.end() || it->second.ws != ws || seen.count(h)) {
                Log(L"árvore: folha %s de %p removida em %s", it == gWins.end() ? L"órfã" : seen.count(h) ? L"repetida" : L"no sítio errado", h, ws->mon.c_str());
                Node* d = FindLeaf(ws->root, h);
                // remove esta folha concreta (pode haver duas com a mesma janela)
                if (d != n) { HWND tmp = n->hwnd; n->hwnd = (HWND)(intptr_t)-1; RemoveLeaf(ws, (HWND)(intptr_t)-1); (void)tmp; }
                else RemoveLeaf(ws, h);
                if (it != gWins.end() && it->second.ws == ws && !FindLeaf(ws->root, h)) { InsertLeaf(ws, h, ws->last); } // não perder a que pertence cá
                changed = true; continue;
            }
            seen.insert(h);
        }
        if (changed) Layout(ws, true);
    }
}
static void Reconcile() {
    if (gPaused) return;
    std::vector<HWND> gone;
    for (auto& kv : gWins) {
        HWND h = kv.first;
        if (!IsWindow(h) || IsIconic(h) || (!IsWindowVisible(h) && !Cloaked(h) && !gHidden.count(h))) gone.push_back(h);
    }
    for (HWND h : gone) RemoveWindow(h);
    // Janelas em mosaico que ficaram encobertas (cloaked) sem ser pelo Mosaico: ou passaram para outro
    // ambiente do Windows (vão para o mosaico desse ambiente) ou a própria app escondeu-as e ficavam a
    // ocupar um lugar vazio (saem; voltam quando reaparecerem).
    const GUID& cur = CurDesk();
    std::vector<HWND> ghosts;
    for (auto& kv : gWins)
        if (kv.second.ws && IsEqualGUID(kv.second.ws->desk, cur) && !gHidden.count(kv.first) && !gHiding.count(kv.first) && Cloaked(kv.first))
            ghosts.push_back(kv.first);
    for (HWND h : ghosts) {
        GUID d{}; bool known = gVdm && SUCCEEDED(gVdm->GetWindowDesktopId(h, &d)) && !IsEqualGUID(d, GUID_NULL);
        auto it = gWins.find(h); if (it == gWins.end()) continue;
        if (known && !IsEqualGUID(d, cur)) {
            Ws* from = it->second.ws; Ws* to = GetWsA(from->mon, d, from->area);
            RemoveLeaf(from, h); InsertLeaf(to, h, to->last); it->second.ws = to; it->second.desk = d;
            Log(L"%p está noutro ambiente: sai deste mosaico", h);
            Layout(from, true);
        } else {
            Log(L"%p [%s] escondida pela própria app: sai do mosaico", h, ExeOf(h).c_str());
            RemoveWindow(h);
        }
    }
    std::vector<HWND> all;
    EnumWindows([](HWND h, LPARAM p) -> BOOL { ((std::vector<HWND>*)p)->push_back(h); return TRUE; }, (LPARAM)&all);
    // EnumWindows vem de cima para baixo; adiciona de baixo para cima para a janela mais recente ficar por último
    for (auto it = all.rbegin(); it != all.rend(); ++it)
        if (!gWins.count(*it) && Manageable(*it) && !Cloaked(*it)) AddWindow(*it, true);
    SanitizeTrees();
}
static void MoveWsWindows(Ws* from, Ws* to) {
    std::vector<Node*> ls; Leaves(from->root, ls);
    for (Node* n : ls) { HWND h = n->hwnd; RemoveLeaf(from, h); InsertLeaf(to, h, to->last); gWins[h].ws = to; }
}
// Casa de cada janela que saiu de um monitor que desapareceu (RDP desligado, monitor desligado): em que
// monitor, ambiente, área e lugar estava. Enquanto o monitor não volta, a janela fica à vista no principal;
// quando volta (mesmo sítio no ambiente de trabalho, ou o mesmo nome), regressa ao lugar dela. Se entretanto
// foi mudada à mão para outro sítio, a casa é esquecida.
static void ApplyAreas();
static Mon* HomeMon(const Home& hm) {
    for (auto& m : gMons) if (m.name == hm.mon && Eq(m.full, hm.monRect)) return &m;
    for (auto& m : gMons) if (Eq(m.full, hm.monRect)) return &m; // no RDP o nome pode mudar, o sítio não
    for (auto& m : gMons) if (m.name == hm.mon) return &m;
    return nullptr;
}
static void ParkWindows(const std::vector<Mon>& before, Mon* prim) {
    auto oldRect = [&](const std::wstring& n, RECT& r) { for (auto& m : before) if (m.name == n) { r = m.full; return true; } return false; };
    int n = 0;
    for (auto& kv : gWs) {
        Ws* ws = kv.second;
        if (MonByName(ws->mon) || !ws->root) continue;
        RECT mr{}; bool known = oldRect(ws->mon, mr);
        std::vector<Node*> ls; Leaves(ws->root, ls);
        for (Node* nd : ls) if (gHidden.count(nd->hwnd) || gHiding.count(nd->hwnd)) UnhideWin(nd->hwnd); // monitor desligado: tudo à vista
        Ws* to = GetWs(prim->name, ws->desk);
        for (size_t i = 0; i < ls.size(); i++) {
            HWND h = ls[i]->hwnd;
            auto old = gHome.find(h);
            if (old != gHome.end() && old->second.parked == ws) old->second.parked = to; // já estava estacionada: guarda a casa original
            else if (known) { gHome[h] = Home{ ws->mon, mr, ws->desk, ws->area, (int)i, to, false, RECT{} }; n++; }
        }
        MoveWsWindows(ws, to);
    }
    for (auto& kv : gWins) {
        Win& w = kv.second; HWND h = kv.first;
        if (!w.floating || w.fmon.empty() || MonByName(w.fmon) || gHome.count(h)) continue;
        RECT mr{}; if (!oldRect(w.fmon, mr)) continue;
        RECT v = Visual(h); OffsetRect(&v, -mr.left, -mr.top);
        gHome[h] = Home{ w.fmon, mr, w.desk, w.area, -1, nullptr, true, v }; n++;
    }
    if (n) Log(L"monitores: %d janelas guardam o monitor de onde saíram", n);
}
static bool RestoreHomes() {
    std::map<Ws*, std::vector<std::pair<int, HWND>>> back;
    std::vector<HWND> done; int n = 0;
    for (auto& kv : gHome) {
        HWND h = kv.first; Home& hm = kv.second;
        auto wi = gWins.find(h);
        if (!IsWindow(h) || wi == gWins.end()) { done.push_back(h); continue; }
        if (hm.floating != wi->second.floating || (!hm.floating && wi->second.ws != hm.parked)) { done.push_back(h); continue; } // mudada à mão
        Mon* m = HomeMon(hm); if (!m) continue;
        if (m->name != hm.mon && !gArea.count(m->name)) { auto a = gArea.find(hm.mon); if (a != gArea.end()) gArea[m->name] = a->second; }
        if (hm.floating) {
            Win& w = wi->second; w.fmon = m->name; w.area = hm.area;
            RECT r = hm.rel; OffsetRect(&r, m->full.left, m->full.top);
            if (!gHidden.count(h) && !IsZoomed(h)) MoveTo(h, r, false);
        } else back[GetWsA(m->name, hm.desk, hm.area)].push_back({ hm.order, h });
        done.push_back(h); n++;
    }
    for (auto& kv : back) {
        Ws* to = kv.first; auto& v = kv.second;
        std::sort(v.begin(), v.end());
        HWND prev = to->last;
        for (auto& p : v) {
            HWND h = p.second; Win& w = gWins[h];
            if (w.ws) RemoveLeaf(w.ws, h);
            InsertLeaf(to, h, prev); prev = h; w.ws = to;
        }
    }
    for (HWND h : done) gHome.erase(h);
    if (n) Log(L"monitores: %d janelas voltaram ao monitor de onde tinham saído", n);
    return n > 0;
}
static void RefreshMonitors() {
    std::vector<Mon> before = gMons;
    gMons.clear(); EnumDisplayMonitors(nullptr, nullptr, MonEnum, 0);
    // tamanhos mínimos aprendidos valiam para os monitores de antes; e enquanto estes assentam não se aprende nenhum
    gMinSz.clear(); gFitSeen.clear(); gFitQuietUntil = Now() + 3.0;
    Mon* prim = MonPrimary();
    if (prim) ParkWindows(before, prim);
    if (!gHome.empty() && RestoreHomes()) ApplyAreas(); // as que voltaram para uma área que não está ativa escondem-se
    Log(L"monitores: %d", (int)gMons.size());
}

// ---------------------------------------------------------------- foco e navegação
static POINT gHoverPt{ LONG_MIN, LONG_MIN }; static HWND gHoverCand = nullptr; static double gHoverSince = 0; static bool gHoverMoved = false;
// Foco mudado pelo teclado: leva o rato para o centro da janela nova (como o Hyprland), para o
// "foco segue o rato" não o devolver à janela onde o ponteiro tinha ficado.
static bool OnVisibleDesk(HWND h) { return IsWindowVisible(h) && !IsIconic(h) && !Cloaked(h); }
// Por RDP o ponteiro que se vê é o do Mac, que o Windows não consegue mover. Se o Mosaico do Mac
// estiver configurado em [rdp] mac=, envia-lhe por UDP o ponto e os monitores, e é ele que o move.
// Endereço IPv4 do computador que está ligado por RDP a esta sessão (o Mac), ou vazio
static std::wstring RdpClientIp() {
    WTS_CLIENT_ADDRESS* a = nullptr; DWORD n = 0; std::wstring ip;
    if (WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, WTS_CURRENT_SESSION, WTSClientAddress, (LPWSTR*)&a, &n) && a) {
        if (a->AddressFamily == AF_INET) {
            wchar_t b[32]; swprintf_s(b, L"%u.%u.%u.%u", a->Address[2], a->Address[3], a->Address[4], a->Address[5]); ip = b;
        }
        WTSFreeMemory(a);
    }
    return ip;
}
static void MoveCursor(int x, int y) {
    SetCursorPos(x, y);
    if (!GetSystemMetrics(SM_REMOTESESSION)) return;
    // sem [rdp] mac= na configuração, envia para o próprio computador que está ligado por RDP
    std::wstring target = !cfg.rdpMac.empty() ? cfg.rdpMac : RdpClientIp();
    if (target.empty()) return;
    static SOCKET sock = INVALID_SOCKET; static sockaddr_in dst{}; static std::wstring dstFor;
    if (dstFor != target) {
        dstFor = target;
        Log(L"rdp: ponteiro enviado para %s", target.c_str());
        if (sock == INVALID_SOCKET) { WSADATA wd; WSAStartup(MAKEWORD(2, 2), &wd); sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP); }
        std::wstring ip = target; int port = 47811;
        size_t c = ip.rfind(L':'); if (c != std::wstring::npos) { port = _wtoi(ip.c_str() + c + 1); ip = ip.substr(0, c); }
        dst = {}; dst.sin_family = AF_INET; dst.sin_port = htons((u_short)port);
        if (InetPtonW(AF_INET, ip.c_str(), &dst.sin_addr) != 1) { Log(L"rdp: endereço inválido %s", target.c_str()); dst.sin_port = 0; }
    }
    if (sock == INVALID_SOCKET || !dst.sin_port) return;
    char buf[1024]; int n = snprintf(buf, sizeof buf, "MOSAICO CURSOR %d %d ", x, y);
    for (size_t i = 0; i < gMons.size() && n < (int)sizeof buf - 64; i++) {
        const RECT& r = gMons[i].full;
        n += snprintf(buf + n, sizeof buf - n, "%s%ld,%ld,%ld,%ld", i ? ";" : "", r.left, r.top, r.right, r.bottom);
    }
    if (sendto(sock, buf, n, 0, (sockaddr*)&dst, sizeof dst) == SOCKET_ERROR) Log(L"rdp: envio falhou (%d)", WSAGetLastError());
}
// Por RDP o ponteiro é do computador cliente: o SetCursorPos mexe-o só no Windows e, ao primeiro
// movimento do rato, ele volta para onde estava, que é a janela antiga. Por isso, depois de mudar o
// foco pelo teclado, a janela onde o ponteiro estava fica ignorada pelo "foco segue o rato" até o
// ponteiro passar por outra janela (ou se mexer dentro da janela nova).
static HWND gHoverIgnore = nullptr; static POINT gWarpPt{};
static void WarpTo(HWND h) {
    POINT p; GetCursorPos(&p);
    RECT r = FinalRect(h);
    if (!PtInRect(&r, p) && (cfg.warpCursor || cfg.focusFollowsMouse)) {
        HWND old = WindowFromPoint(p); old = old ? GetAncestor(old, GA_ROOT) : nullptr;
        gHoverIgnore = old != h ? old : nullptr;
        p = POINT{ (r.left + r.right) / 2, (r.top + r.bottom) / 2 };
        MoveCursor(p.x, p.y);
        gWarpPt = p;
    }
    gHoverPt = p; gHoverCand = nullptr; gHoverMoved = false;
}
static void FocusWindow(HWND h, bool warp = true) {
    if (!h) return;
    if (IsIconic(h)) ShowWindow(h, SW_RESTORE);
    double t0 = Now();
    HWND fg = GetForegroundWindow();
    // O Windows só deixa mudar o foco a quem recebeu o último input. Um movimento de rato nulo
    // feito por nós conta como input e desbloqueia o SetForegroundWindow logo à primeira.
    INPUT mv = {}; mv.type = INPUT_MOUSE; mv.mi.dwFlags = MOUSEEVENTF_MOVE; SendInput(1, &mv, sizeof(INPUT));
    DWORD fgT = fg ? GetWindowThreadProcessId(fg, nullptr) : 0, me = GetCurrentThreadId();
    bool att = fgT && fgT != me && AttachThreadInput(me, fgT, TRUE);
    BOOL ok = SetForegroundWindow(h); BringWindowToTop(h);
    if (att) AttachThreadInput(me, fgT, FALSE);
    int tries = 1;
    if (!ok || GetForegroundWindow() != h) {
        // plano B: Alt premido liberta o bloqueio; a tecla 0xE8 pelo meio evita abrir o menu da janela
        INPUT in[4] = {}; for (auto& i : in) i.type = INPUT_KEYBOARD;
        in[0].ki.wVk = VK_MENU; in[0].ki.dwFlags = KEYEVENTF_EXTENDEDKEY;
        in[1].ki.wVk = 0xE8; in[2].ki.wVk = 0xE8; in[2].ki.dwFlags = KEYEVENTF_KEYUP;
        in[3].ki.wVk = VK_MENU; in[3].ki.dwFlags = KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP;
        SendInput(2, in, sizeof(INPUT));
        ok = SetForegroundWindow(h); BringWindowToTop(h);
        SendInput(2, in + 2, sizeof(INPUT));
        tries = 2;
    }
    Log(L"focar %p -> %p: %s (tentativas %d, %.1f ms)", fg, h, GetForegroundWindow() == h ? L"ok" : L"FALHOU", tries, (Now() - t0) * 1000);
    // a borda só vai para lá se o foco foi mesmo (uma janela com um diálogo aberto por cima recusa-o)
    HWND now = GetForegroundWindow(); now = now ? GetAncestor(now, GA_ROOT) : nullptr;
    BorderSetTarget(now == h || !now ? h : now);
    if (warp) WarpTo(h);
}
// Depois de mudar de ambiente virtual, quem ativa a janela é o Explorador, e apps como o Teams, o
// Edge ou o Claude ficam com o cursor a piscar mas sem receber o teclado. Passado o deslizar do
// ambiente, o Mosaico volta a ativá-la como deve ser (passando pelo ambiente de trabalho se ela já
// estiver à frente, para a ativação ser completa).
static HWND gDeskFollow = nullptr; // janela levada para outro ambiente (Ctrl+Win+Shift+setas): recebe o foco no fim do deslize
static void FocusAfterDeskSwitch() {
    HWND fg = GetForegroundWindow(); fg = fg ? GetAncestor(fg, GA_ROOT) : nullptr;
    HWND follow = gDeskFollow; gDeskFollow = nullptr;
    HWND target = (follow && IsWindow(follow) && Eligible(follow) && OnVisibleDesk(follow)) ? follow
                : (fg && Eligible(fg) && OnVisibleDesk(fg)) ? fg : nullptr;
    if (!target) for (HWND h : gMru) if (IsWindow(h) && Eligible(h) && OnVisibleDesk(h)) { target = h; break; }
    if (!target) { Log(L"ambiente novo: sem janela para focar"); return; }
    GUITHREADINFO gi{ sizeof gi }; GetGUIThreadInfo(GetWindowThreadProcessId(target, nullptr), &gi);
    Log(L"ambiente novo: focar %p (à frente %p, teclado em %p)", target, fg, gi.hwndFocus);
    if (fg == target) {
        HWND shell = GetShellWindow();
        if (shell) { INPUT mv = {}; mv.type = INPUT_MOUSE; mv.mi.dwFlags = MOUSEEVENTF_MOVE; SendInput(1, &mv, sizeof(INPUT)); SetForegroundWindow(shell); }
    }
    FocusWindow(target, true);
}
static HWND Focused() {
    HWND h = GetForegroundWindow(); if (!h) return nullptr;
    h = GetAncestor(h, GA_ROOT); return Eligible(h) ? h : nullptr;
}

// dir: 0 esq, 1 dir, 2 cima, 3 baixo
static HWND Neighbor(HWND cur, RECT c, int dir, const std::vector<HWND>& cands) {
    HWND best = nullptr; double bestScore = 1e18; int tol = 30;
    for (HWND h : cands) {
        if (h == cur) continue;
        RECT r = FinalRect(h);
        double primary, overlap, perpGap;
        if (dir == 0 || dir == 1) {
            primary = dir == 0 ? c.left - r.right : r.left - c.right;
            if (dir == 0 ? (r.left + r.right) / 2 >= (c.left + c.right) / 2 : (r.left + r.right) / 2 <= (c.left + c.right) / 2) continue;
            overlap = std::min(c.bottom, r.bottom) - std::max(c.top, r.top);
            perpGap = overlap > 0 ? 0 : -overlap;
        } else {
            primary = dir == 2 ? c.top - r.bottom : r.top - c.bottom;
            if (dir == 2 ? (r.top + r.bottom) / 2 >= (c.top + c.bottom) / 2 : (r.top + r.bottom) / 2 <= (c.top + c.bottom) / 2) continue;
            overlap = std::min(c.right, r.right) - std::max(c.left, r.left);
            perpGap = overlap > 0 ? 0 : -overlap;
        }
        if (primary < -tol) continue;
        int mru = (int)(std::find(gMru.begin(), gMru.end(), h) - gMru.begin());
        double score = std::max(0.0, primary) + perpGap * 3 + (overlap > 0 ? 0 : 5000) + mru * 0.01;
        if (score < bestScore) { bestScore = score; best = h; }
    }
    return best;
}
static std::vector<HWND> VisibleEligible() {
    std::vector<HWND> v;
    EnumWindows([](HWND h, LPARAM p) -> BOOL { if (Eligible(h) && !Cloaked(h)) ((std::vector<HWND>*)p)->push_back(h); return TRUE; }, (LPARAM)&v);
    return v;
}
static std::vector<HWND> VisibleTiled() {
    std::vector<HWND> v;
    for (auto& kv : gWins) if (kv.second.ws && OnVisibleDesk(kv.first)) v.push_back(kv.first);
    return v;
}
static Mon* MonInDir(Mon* from, int dir) {
    if (!from) return nullptr;
    Mon* best = nullptr; long bestD = LONG_MAX;
    int fx = (from->full.left + from->full.right) / 2, fy = (from->full.top + from->full.bottom) / 2;
    for (auto& m : gMons) {
        if (&m == from) continue;
        int mx = (m.full.left + m.full.right) / 2, my = (m.full.top + m.full.bottom) / 2;
        bool ok = dir == 0 ? mx < fx : dir == 1 ? mx > fx : dir == 2 ? my < fy : my > fy;
        if (!ok) continue;
        long d = labs(mx - fx) + labs(my - fy);
        if (d < bestD) { bestD = d; best = &m; }
    }
    return best;
}
static Ws* CurWs(Mon* m) { return m ? GetWs(m->name, CurDesk()) : nullptr; }
static void FocusMonitor(Mon* m) {
    if (!m) return;
    Ws* ws = CurWs(m);
    HWND h = (ws->last && IsWindow(ws->last) && OnVisibleDesk(ws->last)) ? ws->last : nullptr;
    if (!h) for (HWND c : gMru) if (OnVisibleDesk(c) && MonOfWindow(c) == m) { h = c; break; }
    if (!h) { auto v = VisibleEligible(); for (HWND c : v) if (MonOfWindow(c) == m) { h = c; break; } }
    if (h) { FocusWindow(h); if (cfg.warpCursor) { RECT r = FinalRect(h); MoveCursor((r.left + r.right) / 2, (r.top + r.bottom) / 2); } }
    else MoveCursor((m->work.left + m->work.right) / 2, (m->work.top + m->work.bottom) / 2);
}
static void ActFocus(int dir) {
    HWND cur = Focused();
    if (!cur) { FocusMonitor(FocusMon()); return; }
    HWND n = Neighbor(cur, FinalRect(cur), dir, VisibleEligible());
    if (n) FocusWindow(n);
    else if (Mon* m = MonInDir(MonOfWindow(cur), dir)) FocusMonitor(m);
}
static void MoveToMon(HWND h, Mon* m) {
    auto it = gWins.find(h); if (it == gWins.end() || !it->second.ws || !m) return;
    Ws* from = it->second.ws, *to = CurWs(m);
    if (from == to) return;
    RemoveLeaf(from, h); InsertLeaf(to, h, to->last); it->second.ws = to; to->last = h;
    Layout(from, true); Layout(to, true);
    FocusWindow(h);
    if (cfg.warpCursor) { RECT r = FinalRect(h); MoveCursor((r.left + r.right) / 2, (r.top + r.bottom) / 2); }
}
static void SwapLeaves(HWND a, HWND b) {
    Ws* wa = gWins[a].ws; Ws* wb = gWins[b].ws;
    Node* na = FindLeaf(wa->root, a); Node* nb = FindLeaf(wb->root, b);
    if (!na || !nb) return;
    na->hwnd = b; nb->hwnd = a; gWins[a].ws = wb; gWins[b].ws = wa;
    if (wa != wb) { if (wa->last == a) wa->last = b; wb->last = a; }
    Layout(wa, true); if (wb != wa) Layout(wb, true);
}
static void ActSwap(int dir) {
    HWND cur = Focused(); if (!cur) return;
    auto it = gWins.find(cur); if (it == gWins.end() || !it->second.ws) return;
    HWND n = Neighbor(cur, FinalRect(cur), dir, VisibleTiled());
    if (n) {
        SwapLeaves(cur, n);
        // o ponteiro vai com a janela; a outra, que agora fica por baixo dele, não pode roubar o foco
        WarpTo(cur); gHoverIgnore = n;
        return;
    }
    if (Mon* m = MonInDir(MonOfWindow(cur), dir)) MoveToMon(cur, m);
}
static Node* AncestorFor(HWND h, bool side, bool* inA) {
    auto it = gWins.find(h); if (it == gWins.end() || !it->second.ws) return nullptr;
    Node* n = FindLeaf(it->second.ws->root, h);
    while (n && n->parent) {
        if (n->parent->side == side) { *inA = n->parent->a == n; return n->parent; }
        n = n->parent;
    }
    return nullptr;
}
static void ActResize(bool grow, bool vertical) {
    HWND cur = Focused(); if (!cur) return;
    bool inA; Node* p = AncestorFor(cur, !vertical, &inA);
    if (!p) p = AncestorFor(cur, vertical, &inA);
    if (!p) return;
    double d = (grow == inA) ? 0.05 : -0.05;
    p->ratio = std::min(0.9, std::max(0.1, p->ratio + d));
    Layout(gWins[cur].ws, true);
}
static void ActToggleSplit() {
    HWND cur = Focused(); if (!cur) return;
    auto it = gWins.find(cur); if (it == gWins.end() || !it->second.ws) return;
    Node* n = FindLeaf(it->second.ws->root, cur);
    if (n && n->parent) { n->parent->side = !n->parent->side; Layout(it->second.ws, true); }
}
static void ActFloat() {
    HWND cur = Focused(); if (!cur) return;
    auto it = gWins.find(cur);
    if (it == gWins.end()) { if (!Manageable(cur)) return; gWins[cur] = Win{ nullptr, true, DeskOf(cur) }; it = gWins.find(cur); }
    Win& w = it->second;
    if (w.ws) {
        Ws* ws = w.ws; RemoveLeaf(ws, cur); w.ws = nullptr; w.floating = true;
        Layout(ws, true);
        Mon* m = MonOfWindow(cur);
        int ww = W(m->work) * 3 / 5, hh = H(m->work) * 2 / 3;
        int x = (m->work.left + m->work.right - ww) / 2, y = (m->work.top + m->work.bottom - hh) / 2;
        MoveTo(cur, RECT{ x, y, x + ww, y + hh }, true);
        SetWindowPos(cur, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    } else {
        Mon* m = MonOfWindow(cur); Ws* ws = CurWs(m);
        w.floating = false; w.ws = ws; InsertLeaf(ws, cur, ws->last); ws->last = cur;
        Layout(ws, true);
    }
}
static void ActFull() {
    HWND cur = Focused(); if (!cur) return;
    auto it = gWins.find(cur); if (it == gWins.end() || !it->second.ws) return;
    Ws* ws = it->second.ws;
    ws->full = ws->full == cur ? nullptr : cur;
    Layout(ws, true);
    BorderSetTarget(cur);
}
// Fechar com o atalho: muitas apps desaparecem logo do ecrã mas só destroem a janela segundos depois
// (a terminar em segundo plano). A borda vigia a janela e sai assim que ela deixa de se ver.
static HWND gCloseWatch; static DWORD gCloseWatchT0;
static bool VisiblyGone(HWND h) {
    if (!IsWindow(h) || !IsWindowVisible(h) || IsIconic(h) || Cloaked(h)) return true;
    BYTE a = 255; DWORD fl = 0;
    if ((GetWindowLongW(h, GWL_EXSTYLE) & WS_EX_LAYERED) && GetLayeredWindowAttributes(h, nullptr, &a, &fl) && (fl & LWA_ALPHA) && a == 0) return true;
    RECT r = Visual(h); if (W(r) <= 1 || H(r) <= 1) return true;
    return MonitorFromRect(&r, MONITOR_DEFAULTTONULL) == nullptr; // atirada para fora dos ecrãs
}
static void WatchClose(HWND h) {
    if (!h || h != gBTarget) return;
    gCloseWatch = h; gCloseWatchT0 = GetTickCount();
    SetTimer(gMsgWnd, TIMER_CLOSEWATCH, 15, nullptr);
}
static void CloseWatchTick() {
    HWND h = gCloseWatch;
    if (!h || h != gBTarget || GetTickCount() - gCloseWatchT0 > 6000) { KillTimer(gMsgWnd, TIMER_CLOSEWATCH); gCloseWatch = nullptr; return; }
    if (VisiblyGone(h)) {
        Log(L"borda: %p fechou-se no ecrã (%d ms)", h, (int)(GetTickCount() - gCloseWatchT0));
        KillTimer(gMsgWnd, TIMER_CLOSEWATCH); gCloseWatch = nullptr;
        BorderFadeOut();
    }
}
static void ActClose() { HWND cur = Focused(); if (cur) { if (cur == gBTarget) BorderHide(); PostMessageW(cur, WM_CLOSE, 0, 0); } } // a borda sai já
static void ActQuit() {
    HWND cur = Focused(); if (!cur) return;
    static DWORD pid; GetWindowThreadProcessId(cur, &pid);
    EnumWindows([](HWND h, LPARAM) -> BOOL {
        DWORD p = 0; GetWindowThreadProcessId(h, &p);
        if (p == pid && IsWindowVisible(h) && GetAncestor(h, GA_ROOT) == h) PostMessageW(h, WM_CLOSE, 0, 0);
        return TRUE; }, 0);
    BorderHide(); // a borda sai já, sem esperar que a app feche
}

// Abrir um programa sem herdar privilégios de administrador (via o Explorador)
static bool ShellExecUnelevated(const std::wstring& file, const std::wstring& args) {
    bool ok = false;
    IShellWindows* psw = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_LOCAL_SERVER, IID_IShellWindows, (void**)&psw))) return false;
    VARIANT ve; VariantInit(&ve); long hw = 0; IDispatch* pd = nullptr;
    if (SUCCEEDED(psw->FindWindowSW(&ve, &ve, SWC_DESKTOP, &hw, SWFO_NEEDDISPATCH, &pd)) && pd) {
        IServiceProvider* psp = nullptr;
        if (SUCCEEDED(pd->QueryInterface(IID_IServiceProvider, (void**)&psp))) {
            IShellBrowser* psb = nullptr;
            if (SUCCEEDED(psp->QueryService(SID_STopLevelBrowser, IID_IShellBrowser, (void**)&psb))) {
                IShellView* psv = nullptr;
                if (SUCCEEDED(psb->QueryActiveShellView(&psv))) {
                    IDispatch* pbg = nullptr;
                    if (SUCCEEDED(psv->GetItemObject(SVGIO_BACKGROUND, IID_IDispatch, (void**)&pbg))) {
                        IShellFolderViewDual* pfv = nullptr;
                        if (SUCCEEDED(pbg->QueryInterface(IID_IShellFolderViewDual, (void**)&pfv))) {
                            IDispatch* papp = nullptr;
                            if (SUCCEEDED(pfv->get_Application(&papp))) {
                                IShellDispatch2* psd = nullptr;
                                if (SUCCEEDED(papp->QueryInterface(IID_IShellDispatch2, (void**)&psd))) {
                                    BSTR bf = SysAllocString(file.c_str());
                                    VARIANT va; VariantInit(&va);
                                    if (!args.empty()) { va.vt = VT_BSTR; va.bstrVal = SysAllocString(args.c_str()); }
                                    VARIANT vs; VariantInit(&vs); vs.vt = VT_I4; vs.lVal = SW_SHOWNORMAL;
                                    ok = SUCCEEDED(psd->ShellExecute(bf, va, ve, ve, vs));
                                    SysFreeString(bf); VariantClear(&va); psd->Release();
                                }
                                papp->Release();
                            }
                            pfv->Release();
                        }
                        pbg->Release();
                    }
                    psv->Release();
                }
                psb->Release();
            }
            psp->Release();
        }
        pd->Release();
    }
    psw->Release();
    return ok;
}
static void Launch(const std::wstring& cmdline) {
    std::wstring file = cmdline, args;
    if (!cmdline.empty() && cmdline[0] == L'"') { size_t e = cmdline.find(L'"', 1); file = cmdline.substr(1, e - 1); if (e + 1 < cmdline.size()) args = cmdline.substr(e + 2); }
    else { size_t s = cmdline.find(L' '); if (s != std::wstring::npos) { file = cmdline.substr(0, s); args = cmdline.substr(s + 1); } }
    AllowSetForegroundWindow(ASFW_ANY);
    if (gElevated && ShellExecUnelevated(file, args)) return;
    if ((INT_PTR)ShellExecuteW(nullptr, L"open", file.c_str(), args.empty() ? nullptr : args.c_str(), nullptr, SW_SHOWNORMAL) <= 32)
        ShellExecuteW(nullptr, L"open", L"cmd.exe", nullptr, nullptr, SW_SHOWNORMAL);
}

// ---------------------------------------------------------------- pausa / bandeja
static HICON gIconPaused;
static bool gUpdChecking = false; // a procurar versões novas (o botão do Sobre roda)
static bool gUpdating = false; static HANDLE gUpdProc = nullptr; static std::wstring gUpdVer; static int gUpdPulse = 0;
// versão nova encontrada e ainda não instalada: ponto cor de laranja no ícone e "Atualizar para…" no menu
static std::string gUpdAvailVer; static std::wstring gUpdAvailPath; static bool gUpdAvailRepo = false;
static HICON gIconBadge = nullptr, gIconSpin = nullptr; static float gSpinAngle = 0;
static HICON MakeIcon(int s, bool paused = false, bool badge = false, float angle = 0);
static void UpdateTray() {
    gNid.uFlags = NIF_TIP | NIF_ICON;
    if (gUpdating) {
        swprintf_s(gNid.szTip, L"Mosaico: a atualizar para %s...", gUpdVer.c_str());
        gNid.hIcon = gIconSpin ? gIconSpin : gIcon; // roda enquanto compila, como no Mac
    } else if (!gUpdAvailVer.empty() && gIconBadge) {
        std::wstring nv(gUpdAvailVer.begin(), gUpdAvailVer.end());
        swprintf_s(gNid.szTip, L"Mosaico: há a versão %s", nv.c_str());
        gNid.hIcon = gIconBadge;
    } else {
        wcscpy_s(gNid.szTip, gPaused ? L"Mosaico (em pausa)" : L"Mosaico");
        gNid.hIcon = gPaused && gIconPaused ? gIconPaused : gIcon;
    }
    Shell_NotifyIconW(NIM_MODIFY, &gNid);
}
static void TrayBalloon(const wchar_t* title, const wchar_t* text, DWORD icon) {
    NOTIFYICONDATAW n = gNid; n.uFlags = NIF_INFO; n.dwInfoFlags = icon;
    wcscpy_s(n.szInfoTitle, title); wcsncpy_s(n.szInfo, text, _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &n);
}
static void UpdateTick() { // enquanto o atualizar.ps1 corre; se terminar e nós ainda estamos vivos (10 s depois), falhou
    static int grace = 0;
    if (!gUpdating) { KillTimer(gMsgWnd, TIMER_UPDATE); return; }
    gUpdPulse++;
    { // ícone a rodar (1 volta por 2 s, como no Mac): o ângulo vem do relógio, não do número de passos,
      // para a rotação ser regular mesmo quando o temporizador do Windows atrasa (a compilação ocupa o PC)
        static double t0 = 0; if (gUpdPulse == 1) t0 = Now();
        gSpinAngle = (float)fmod((Now() - t0) * 180.0, 360.0); HICON old = gIconSpin; // positivo = sentido dos ponteiros do relógio
        gIconSpin = MakeIcon(GetSystemMetrics(SM_CXSMICON), false, false, gSpinAngle); UpdateTray();
        if (old) DestroyIcon(old);
    }
    if (gUpdProc && WaitForSingleObject(gUpdProc, 0) == WAIT_OBJECT_0) {
        DWORD code = 0; GetExitCodeProcess(gUpdProc, &code); CloseHandle(gUpdProc); gUpdProc = nullptr; grace = 0;
        Log(L"atualizações: script terminou (código %lu)", code);
    }
    if (gUpdProc || ++grace < 330) return; // (10 s a 30 ms) em sucesso o script termina-nos antes disto
    grace = 0;
    gUpdating = false; KillTimer(gMsgWnd, TIMER_UPDATE); UpdateTray();
    Log(L"atualizações: falhou, continua a %s", VERSION);
    std::wstring t = L"A atualização para " + gUpdVer + L" não terminou. Continua a versão " + VERSION + L". Vê o registo do atualizar.ps1.";
    TrayBalloon(L"Mosaico", t.c_str(), NIIF_WARNING);
}
static void UnhideAll(); static void ApplyAreas();
static void SetPaused(bool p) {
    gPaused = p; Log(p ? L"pausa" : L"retomado");
    if (p) { gAnims.clear(); BorderHide(); UnhideAll(); }
    else { Reconcile(); ApplyAreas(); LayoutAll(true); BorderSetTarget(Focused()); }
    UpdateTray();
}
static void UnhideAll();
static void Relayout() { // reorganizar tudo do zero (todas as janelas voltam à vista e à área 1)
    UnhideAll(); gArea.clear();
    for (auto& kv : gWs) { std::vector<Node*> ls; Leaves(kv.second->root, ls); for (Node* n : ls) gWins.erase(n->hwnd); }
    for (auto& kv : gWs) delete kv.second; // (nós libertados com o processo; pequena fuga aceitável)
    gWs.clear(); gWins.clear(); gMinSz.clear(); gFitSeen.clear(); Reconcile(); LayoutAll(true);
}

// ---------------------------------------------------------------- teclado
static bool gKeyHeld[256];
static bool gPhys[256]; // estado físico das teclas (sem as que nós injetamos)
// ---------------------------------------------------------------- ambientes de trabalho virtuais
// O Windows não tem API pública para "ir para o ambiente N". Lê-se a lista e o atual do registo
// (é onde o Explorador os guarda) e simula-se Win+Ctrl+setas o número de vezes necessário.
static bool ReadDesktops(std::vector<GUID>& ids, GUID& cur) {
    ids.clear(); cur = GUID{};
    const wchar_t* key = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\VirtualDesktops";
    BYTE buf[16 * 64]; DWORD sz = sizeof buf;
    if (RegGetValueW(HKEY_CURRENT_USER, key, L"VirtualDesktopIDs", RRF_RT_REG_BINARY, nullptr, buf, &sz) != ERROR_SUCCESS) return false;
    for (DWORD i = 0; i + 16 <= sz; i += 16) { GUID g; memcpy(&g, buf + i, 16); ids.push_back(g); }
    sz = sizeof(GUID);
    if (RegGetValueW(HKEY_CURRENT_USER, key, L"CurrentVirtualDesktop", RRF_RT_REG_BINARY, nullptr, &cur, &sz) != ERROR_SUCCESS) {
        DWORD sid = 0; ProcessIdToSessionId(GetCurrentProcessId(), &sid);
        wchar_t k2[256]; swprintf(k2, 256, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\SessionInfo\\%u\\VirtualDesktops", sid);
        sz = sizeof(GUID);
        if (RegGetValueW(HKEY_CURRENT_USER, k2, L"CurrentVirtualDesktop", RRF_RT_REG_BINARY, nullptr, &cur, &sz) != ERROR_SUCCESS) return false;
    }
    return true;
}
// Envia Win+Ctrl+tecla ao Windows, seja qual for o atalho que o utilizador está a premir:
// larga os modificadores que ele tem em baixo, faz a combinação, e volta a pô-los como estavam.
static void SendWinCtrl(WORD key, bool ext, int times) {
    static const WORD mods[] = { VK_LWIN, VK_RWIN, VK_LCONTROL, VK_RCONTROL, VK_LMENU, VK_RMENU, VK_LSHIFT, VK_RSHIFT };
    auto isExt = [](WORD v) { return v == VK_LWIN || v == VK_RWIN || v == VK_RCONTROL || v == VK_RMENU; };
    std::vector<INPUT> in;
    auto add = [&](WORD vk, bool up, bool ex) {
        INPUT i{}; i.type = INPUT_KEYBOARD; i.ki.wVk = vk;
        i.ki.dwFlags = (up ? KEYEVENTF_KEYUP : 0) | (ex ? KEYEVENTF_EXTENDEDKEY : 0); in.push_back(i);
    };
    std::vector<WORD> held;
    for (WORD m : mods) if (GetAsyncKeyState(m) & 0x8000) held.push_back(m);
    for (WORD m : held) add(m, true, isExt(m));
    add(VK_LCONTROL, false, false); add(VK_LWIN, false, true);
    for (int t = 0; t < times; t++) { add(key, false, ext); add(key, true, ext); }
    add(VK_LWIN, true, true); add(VK_LCONTROL, true, false);
    SendInput((UINT)in.size(), in.data(), sizeof(INPUT)); in.clear();
    for (WORD m : held) if (gPhys[m]) add(m, false, isExt(m)); // só repõe as que continuam fisicamente premidas
    add(0xE8, false, false); add(0xE8, true, false);            // impede Iniciar/menu ao largar Win/Alt
    SendInput((UINT)in.size(), in.data(), sizeof(INPUT));
}
// Mover uma janela de OUTRA aplicação para outro ambiente não tem API pública. Usa-se a interface
// interna do Explorador (a mesma que o Win+Tab usa), com o formato do Windows 11 24H2/25H2 (build 26100+).
// Noutros builds a função fica desligada em vez de arriscar.
struct IVDesktop : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE IsViewVisible(IUnknown* view, UINT* out) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetID(GUID* out) = 0;
};
struct IAppViewCollection : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetViews(IUnknown** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetViewsByZOrder(IUnknown** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetViewsByAppUserModelId(PCWSTR id, IUnknown** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetViewForHwnd(HWND h, IUnknown** view) = 0;
};
struct IVDManagerInternal : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetCount(UINT* out) = 0;
    virtual HRESULT STDMETHODCALLTYPE MoveViewToDesktop(IUnknown* view, IVDesktop* d) = 0;
    virtual HRESULT STDMETHODCALLTYPE CanViewMoveDesktops(IUnknown* view, int* out) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetCurrentDesktop(IVDesktop** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDesktops(IUnknown** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetAdjacentDesktop(IVDesktop* from, UINT dir, IVDesktop** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE SwitchDesktop(IVDesktop* d) = 0;
    // os seguintes só estão aqui para chegar ao SwitchDesktopWithAnimation (mesma ordem do Explorador, build 26100+)
    virtual HRESULT STDMETHODCALLTYPE SwitchDesktopAndMoveForegroundView(IVDesktop* d) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateDesktop(IVDesktop** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE MoveDesktop(IVDesktop* d, UINT index) = 0;
    virtual HRESULT STDMETHODCALLTYPE RemoveDesktop(IVDesktop* d, IVDesktop* fallback) = 0;
    virtual HRESULT STDMETHODCALLTYPE FindDesktop(const GUID* id, IVDesktop** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDesktopSwitchIncludeExcludeViews(IVDesktop* d, IUnknown** a, IUnknown** b) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDesktopName(IVDesktop* d, void* name) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDesktopWallpaper(IVDesktop* d, void* path) = 0;
    virtual HRESULT STDMETHODCALLTYPE UpdateWallpaperPathForAllDesktops(void* path) = 0;
    virtual HRESULT STDMETHODCALLTYPE CopyDesktopState(IUnknown* a, IUnknown* b) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateRemoteDesktop(void* name, IVDesktop** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE SwitchRemoteDesktop(IVDesktop* d, int kind) = 0;
    virtual HRESULT STDMETHODCALLTYPE SwitchDesktopWithAnimation(IVDesktop* d) = 0;
};
static const GUID kCLSID_ImmersiveShell = { 0xC2F03A33, 0x21F5, 0x47FA, { 0xB4, 0xBB, 0x15, 0x63, 0x62, 0xA2, 0xF2, 0x39 } };
static const GUID kCLSID_VDMInternal = { 0xC5E0CDCA, 0x7B6E, 0x41B2, { 0x9F, 0xC4, 0xD9, 0x39, 0x75, 0xCC, 0x46, 0x7B } };
static const GUID kIID_VDMInternal = { 0x53F5CA0B, 0x158F, 0x4124, { 0x90, 0x0C, 0x05, 0x71, 0x58, 0x06, 0x0B, 0x27 } };
static const GUID kIID_AppViewCollection = { 0x1841C6D7, 0x4F9D, 0x42C0, { 0xAF, 0x41, 0x87, 0x47, 0x53, 0x8F, 0x10, 0xE5 } };
static int WinBuild() {
    static int build = -1;
    if (build < 0) {
        build = 0; typedef LONG(WINAPI * RtlGetVersionFn)(PRTL_OSVERSIONINFOW);
        auto fn = (RtlGetVersionFn)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
        RTL_OSVERSIONINFOW vi{}; vi.dwOSVersionInfoSize = sizeof vi; if (fn && fn(&vi) == 0) build = vi.dwBuildNumber;
    }
    return build;
}
// which: -1 anterior, -2 seguinte, 0..8 o ambiente com esse número
static void MoveToDesktop(HWND h, int which) {
    static const GUID kIID_VDesktop = { 0x3F07F4BE, 0xB107, 0x441A, { 0xAF, 0x0F, 0x39, 0xD8, 0x25, 0x29, 0x07, 0x2C } };
    bool right = which == -2;
    if (!h) return;
    if (WinBuild() < 26100) { Log(L"mover para ambiente: não suportado no build %d", WinBuild()); return; }
    IServiceProvider* sp = nullptr; IVDManagerInternal* vdm = nullptr; IAppViewCollection* col = nullptr;
    IUnknown* view = nullptr; IVDesktop *cur = nullptr, *dst = nullptr;
    HRESULT hr = CoCreateInstance(kCLSID_ImmersiveShell, nullptr, CLSCTX_LOCAL_SERVER, IID_IServiceProvider, (void**)&sp);
    if (SUCCEEDED(hr)) hr = sp->QueryService(kCLSID_VDMInternal, kIID_VDMInternal, (void**)&vdm);
    if (SUCCEEDED(hr)) hr = sp->QueryService(kIID_AppViewCollection, kIID_AppViewCollection, (void**)&col);
    if (SUCCEEDED(hr)) hr = col->GetViewForHwnd(h, &view);
    if (SUCCEEDED(hr) && view) hr = vdm->GetCurrentDesktop(&cur);
    HRESULT adj = E_FAIL;
    if (SUCCEEDED(hr) && cur && which < 0) adj = vdm->GetAdjacentDesktop(cur, right ? 4 : 3, &dst);
    else if (SUCCEEDED(hr) && cur) {
        IObjectArray* arr = nullptr; UINT cnt = 0;
        adj = vdm->GetDesktops((IUnknown**)&arr);
        if (SUCCEEDED(adj) && arr) adj = arr->GetCount(&cnt);
        if (SUCCEEDED(adj)) adj = (UINT)which < cnt ? arr->GetAt(which, kIID_VDesktop, (void**)&dst) : E_INVALIDARG;
        if (arr) arr->Release();
        if (SUCCEEDED(adj) && dst) { GUID a{}, b{}; cur->GetID(&a); dst->GetID(&b); if (IsEqualGUID(a, b)) adj = E_ABORT; } // já lá está
    }
    if (SUCCEEDED(hr) && SUCCEEDED(adj) && dst) {
        GUID id{}; dst->GetID(&id);
        hr = vdm->MoveViewToDesktop(view, dst);
        Log(L"mover %p para o ambiente %d: 0x%08x", h, which, (unsigned)hr);
        if (SUCCEEDED(hr)) {
            // tira-a já do mosaico deste ambiente e põe-na no do destino
            auto it = gWins.find(h);
            if (it != gWins.end()) {
                it->second.desk = id;
                if (it->second.ws) {
                    Ws* from = it->second.ws; Ws* to = GetWs(from->mon, id);
                    RemoveLeaf(from, h); InsertLeaf(to, h, to->last); it->second.ws = to; to->last = h;
                    Layout(from, true); Layout(to, false);
                }
            }
            if (h == gBTarget) BorderHide();
            // vai com ela: o foco, a borda e o ponteiro vão para a janela quando o deslize do ambiente acabar
            // (a meio do deslize o Windows ainda a tem escondida e o Explorador roubava-lhe o foco)
            if (cfg.followMovedWindow) { vdm->SwitchDesktop(dst); gCurDesk = id; gDeskFollow = h; SetTimer(gMsgWnd, TIMER_DESKFOCUS, 320, nullptr); }
        }
    } else Log(L"mover %p: sem ambiente desse lado (0x%08x / 0x%08x)", h, (unsigned)hr, (unsigned)adj);
    if (dst) dst->Release();
    if (cur) cur->Release();
    if (view) view->Release();
    if (col) col->Release();
    if (vdm) vdm->Release();
    if (sp) sp->Release();
}
// Salta diretamente para o ambiente n (sem passar pelos do meio), pela interface interna.
static bool SwitchToDesktopIndex(int n) {
    if (WinBuild() < 26100) return false;
    static const GUID kIID_VDesktop = { 0x3F07F4BE, 0xB107, 0x441A, { 0xAF, 0x0F, 0x39, 0xD8, 0x25, 0x29, 0x07, 0x2C } };
    IServiceProvider* sp = nullptr; IVDManagerInternal* vdm = nullptr; IObjectArray* arr = nullptr; IVDesktop* d = nullptr;
    HRESULT hr = CoCreateInstance(kCLSID_ImmersiveShell, nullptr, CLSCTX_LOCAL_SERVER, IID_IServiceProvider, (void**)&sp);
    if (SUCCEEDED(hr)) hr = sp->QueryService(kCLSID_VDMInternal, kIID_VDMInternal, (void**)&vdm);
    if (SUCCEEDED(hr)) hr = vdm->GetDesktops((IUnknown**)&arr);
    UINT cnt = 0; if (SUCCEEDED(hr) && arr) hr = arr->GetCount(&cnt);
    if (SUCCEEDED(hr) && (UINT)n < cnt) hr = arr->GetAt(n, kIID_VDesktop, (void**)&d); else if (SUCCEEDED(hr)) hr = E_INVALIDARG;
    if (SUCCEEDED(hr) && d) {
        HRESULT anim = vdm->SwitchDesktopWithAnimation(d); // um só deslizar, sem parar nos do meio
        if (FAILED(anim)) { Log(L"ambientes: sem animação (0x%08x)", (unsigned)anim); hr = vdm->SwitchDesktop(d); }
    }
    Log(L"ambientes: salto direto para %d: 0x%08x", n + 1, (unsigned)hr);
    if (d) d->Release();
    if (arr) arr->Release();
    if (vdm) vdm->Release();
    if (sp) sp->Release();
    return SUCCEEDED(hr);
}
static int gDeskStepTarget = -1, gDeskStepNext = -1;
static void DeskStep() {
    if (gDeskStepTarget < 0) return;
    int i = gDeskStepNext;
    double t0 = Now();
    bool ok = SwitchToDesktopIndex(i);
    Log(L"ambientes: passo para %d (%.1f ms)", i + 1, (Now() - t0) * 1000);
    if (!ok || i == gDeskStepTarget) {
        if (!ok && i != gDeskStepTarget) SwitchToDesktopIndex(gDeskStepTarget);
        gDeskStepTarget = gDeskStepNext = -1; KillTimer(gMsgWnd, TIMER_DESKSTEP);
        SetTimer(gMsgWnd, TIMER_DESKFOCUS, 320, nullptr);
        return;
    }
    gDeskStepNext += gDeskStepTarget > i ? 1 : -1;
    SetTimer(gMsgWnd, TIMER_DESKSTEP, std::max(1, cfg.deskStepMs), nullptr);
}
static void GoToDesktop(int n) {
    std::vector<GUID> ids; GUID cur;
    if (!ReadDesktops(ids, cur) || ids.empty()) {
        // sem lista no registo: só existe um ambiente; Win+2 cria o segundo
        if (n == 1) SendWinCtrl('D', false, 1);
        Log(L"ambientes: registo indisponível"); return;
    }
    int idx = 0; for (size_t i = 0; i < ids.size(); i++) if (IsEqualGUID(ids[i], cur)) idx = (int)i;
    Log(L"ambientes: %d, atual %d, pedido %d", (int)ids.size(), idx + 1, n + 1);
    if (n == idx) return;
    if (n >= (int)ids.size()) {               // ainda não existe: cria um novo no fim (só o seguinte)
        if (n != (int)ids.size()) return;
        SendWinCtrl('D', false, 1);
        return;
    }
    if (abs(n - idx) > 1 && WinBuild() >= 26100) {
        // passa por todos os do meio: um deslizar por ambiente, encadeados de "ambientes_passo_ms" em
        // "ambientes_passo_ms" (cada um começa antes de o anterior assentar, para não haver paragens)
        gDeskStepTarget = n; gDeskStepNext = idx + (n > idx ? 1 : -1);
        DeskStep();
        return;
    }
    if (n > idx) SendWinCtrl(VK_RIGHT, true, n - idx);
    else SendWinCtrl(VK_LEFT, true, idx - n);
}
// ---------------------------------------------------------------- áreas por monitor
// As janelas das áreas que não estão à vista ficam "encobertas" (cloak) pelo próprio Explorador,
// como as de outros ambientes virtuais: continuam na barra de tarefas e no Alt+Tab, e escolhê-las
// lá traz a área delas para a frente. Se o Explorador recusar, usa-se ShowWindow(SW_HIDE).
// As janelas escondidas ficam registadas em ocultas.txt: se o Mosaico falhar ou for morto, o arranque
// seguinte volta a mostrá-las. Ao sair, pausar ou desligar as áreas, aparecem todas.
struct IAppView : IUnknown { // IApplicationView (IInspectable + métodos do Explorador)
    virtual HRESULT STDMETHODCALLTYPE GetIids(ULONG* n, IID** ids) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetRuntimeClassName(void** name) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetTrustLevel(int* level) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetFocus() = 0;
    virtual HRESULT STDMETHODCALLTYPE SwitchTo() = 0;
    virtual HRESULT STDMETHODCALLTYPE TryInvokeBack(void* cb) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetThumbnailWindow(HWND* h) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMonitor(void** mon) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetVisibility(int* v) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetCloak(int type, int flag) = 0;
};
static IAppViewCollection* gViewCol = nullptr;
static IAppViewCollection* ViewCol(bool reset) {
    if (reset && gViewCol) { gViewCol->Release(); gViewCol = nullptr; }
    if (gViewCol) return gViewCol;
    IServiceProvider* sp = nullptr;
    if (SUCCEEDED(CoCreateInstance(kCLSID_ImmersiveShell, nullptr, CLSCTX_LOCAL_SERVER, IID_IServiceProvider, (void**)&sp)) && sp) {
        sp->QueryService(kIID_AppViewCollection, kIID_AppViewCollection, (void**)&gViewCol);
        sp->Release();
    }
    return gViewCol;
}
static bool CloakView(HWND h, bool cloak) {
    if (WinBuild() < 22000) return false;
    for (int attempt = 0; attempt < 2; attempt++) {
        IAppViewCollection* col = ViewCol(attempt > 0); if (!col) return false;
        IUnknown* v = nullptr; HRESULT hr = col->GetViewForHwnd(h, &v);
        if (hr == RPC_E_DISCONNECTED || hr == (HRESULT)0x800706BA || hr == (HRESULT)0x800706BF) continue; // Explorador reiniciou
        if (FAILED(hr) || !v) return false;
        IAppView* av = (IAppView*)v; HWND th = nullptr; bool ok = false;
        // confirma que a interface é a esperada antes de mexer (a janela da vista tem de ser esta)
        if (SUCCEEDED(av->GetThumbnailWindow(&th)) && th == h) ok = SUCCEEDED(av->SetCloak(1, cloak ? 2 : 0));
        v->Release();
        return ok;
    }
    return false;
}
static void SaveSession();
static void SaveHidden() {
    SaveSession(); // (se o Mosaico for terminado à força, a sessão fica guardada na mesma)
    std::wstring f = gDir + L"\\ocultas.txt";
    if (gHidden.empty()) { DeleteFileW(f.c_str()); return; }
    FILE* fp = _wfsopen(f.c_str(), L"w", _SH_DENYNO); if (!fp) return;
    for (auto& kv : gHidden) fwprintf(fp, L"%llx %d\n", (unsigned long long)(uintptr_t)kv.first, kv.second);
    fclose(fp);
}
static void RecoverHidden() { // arranque: o Mosaico anterior não terminou bem e deixou janelas escondidas
    std::wstring f = gDir + L"\\ocultas.txt";
    FILE* fp = _wfsopen(f.c_str(), L"r", _SH_DENYNO); if (!fp) return;
    wchar_t line[64]; int n = 0;
    while (fgetws(line, 64, fp)) {
        wchar_t* e = nullptr; unsigned long long v = wcstoull(line, &e, 16); if (!v || e == line) continue;
        int how = (int)wcstol(e, nullptr, 10);
        HWND h = (HWND)(uintptr_t)v; if (!IsWindow(h)) continue;
        if (how == 1) CloakView(h, false); else ShowWindow(h, SW_SHOWNA);
        n++;
    }
    fclose(fp); DeleteFileW(f.c_str());
    Log(L"áreas: %d janelas recuperadas da sessão anterior", n);
}
static void SaveSession() {
    std::wstring f = gDir + L"\\sessao.txt";
    FILE* fp = _wfsopen(f.c_str(), L"w", _SH_DENYNO); if (!fp) return;
    for (auto& kv : gArea) fwprintf(fp, L"A\t%s\t%d\n", kv.first.c_str(), kv.second);
    for (auto& kv : gWs) {
        std::vector<Node*> ls; Leaves(kv.second->root, ls);
        for (size_t i = 0; i < ls.size(); i++)
            fwprintf(fp, L"W\t%llx\t%s\t%d\t%d\n", (unsigned long long)(uintptr_t)ls[i]->hwnd, kv.second->mon.c_str(), kv.second->area, (int)i);
    }
    for (auto& kv : gWins) if (kv.second.floating && !kv.second.fmon.empty())
        fwprintf(fp, L"W\t%llx\t%s\t%d\t%d\n", (unsigned long long)(uintptr_t)kv.first, kv.second.fmon.c_str(), kv.second.area, -1);
    fclose(fp);
}
static void LoadSession() { // arranque: só uma sessão recente (reinício por atualização), não a de ontem
    std::wstring f = gDir + L"\\sessao.txt";
    WIN32_FILE_ATTRIBUTE_DATA fa{};
    if (!GetFileAttributesExW(f.c_str(), GetFileExInfoStandard, &fa)) return;
    FILETIME now; GetSystemTimeAsFileTime(&now);
    ULONGLONG t0 = ((ULONGLONG)fa.ftLastWriteTime.dwHighDateTime << 32) | fa.ftLastWriteTime.dwLowDateTime;
    ULONGLONG t1 = ((ULONGLONG)now.dwHighDateTime << 32) | now.dwLowDateTime;
    bool recent = t1 > t0 && (t1 - t0) < 15ULL * 60 * 10000000ULL;
    FILE* fp = recent ? _wfsopen(f.c_str(), L"r", _SH_DENYNO) : nullptr;
    int n = 0;
    if (fp) {
        wchar_t line[1024];
        while (fgetws(line, 1024, fp)) {
            std::vector<std::wstring> p; std::wstring cur;
            for (wchar_t* c = line; *c && *c != L'\n' && *c != L'\r'; c++) { if (*c == L'\t') { p.push_back(cur); cur.clear(); } else cur += *c; }
            p.push_back(cur);
            if (p[0] == L"A" && p.size() >= 3) gArea[p[1]] = std::max(1, std::min(9, _wtoi(p[2].c_str())));
            else if (p[0] == L"W" && p.size() >= 5) {
                HWND h = (HWND)(uintptr_t)wcstoull(p[1].c_str(), nullptr, 16);
                if (IsWindow(h)) { gSess[h] = SessWin{ p[2], std::max(1, std::min(9, _wtoi(p[3].c_str()))), _wtoi(p[4].c_str()) }; n++; }
            }
        }
        fclose(fp);
    }
    DeleteFileW(f.c_str());
    if (n) Log(L"áreas: %d janelas da sessão anterior voltam para a área e lugar delas", n);
}
// Depois de as janelas entrarem (Reconcile), refaz cada mosaico pela ordem que tinha antes de reiniciar
static void RestoreSessionOrder() {
    if (gSess.empty()) return;
    for (auto& kv : gWs) {
        Ws* ws = kv.second; std::vector<Node*> ls; Leaves(ws->root, ls);
        bool any = false; for (Node* n : ls) if (gSess.count(n->hwnd)) any = true;
        if (!any || ls.size() < 2) continue;
        std::vector<HWND> hs; for (Node* n : ls) hs.push_back(n->hwnd);
        std::stable_sort(hs.begin(), hs.end(), [](HWND a, HWND b) {
            auto ia = gSess.find(a), ib = gSess.find(b);
            int oa = ia == gSess.end() ? 1 << 20 : ia->second.order, ob = ib == gSess.end() ? 1 << 20 : ib->second.order;
            return oa < ob;
        });
        for (HWND h : hs) RemoveLeaf(ws, h);
        HWND prev = nullptr;
        for (HWND h : hs) { InsertLeaf(ws, h, prev); prev = h; }
    }
    gSess.clear();
}
static void HideWin(HWND h) {
    if (gHidden.count(h) || !IsWindow(h)) return;
    if (h == gBTarget) BorderHide();
    int how = 1;
    gHidden[h] = how; // antes de esconder: os eventos que isto gera já a encontram marcada
    if (!CloakView(h, true) || !Cloaked(h)) { how = 2; gHidden[h] = how; ShowWindow(h, SW_HIDE); Log(L"áreas: %p escondida com ShowWindow (o Explorador recusou)", h); }
    SaveHidden();
}
static void UnhideWin(HWND h) {
    auto it = gHidden.find(h); if (it == gHidden.end()) return;
    int how = it->second; gHidden.erase(it); gHiding.erase(h);
    if (IsWindow(h)) { if (how == 1) CloakView(h, false); else ShowWindow(h, SW_SHOWNA); }
    SaveHidden();
}
static void FinishHide(HWND h, RECT back, RECT m) { // fim do deslizar para fora
    if (!gHiding.count(h)) return;
    gHiding.erase(h);
    HideWin(h);
    if (IsWindow(h)) PlaceRaw(h, back, m, true); // fica no sítio certo, escondida (se o Mosaico falhar, reaparece bem)
}
static void UnhideAll() {
    std::vector<HWND> v; for (auto& kv : gHidden) v.push_back(kv.first);
    for (HWND h : gHiding) if (std::find(v.begin(), v.end(), h) == v.end()) v.push_back(h);
    gHiding.clear();
    for (HWND h : v) { if (Anim* a = FindAnim(h)) a->hideEnd = false; UnhideWin(h); }
    if (!v.empty()) Log(L"áreas: %d janelas mostradas", (int)v.size());
}
static int WinArea(const Win& w) { return w.ws ? w.ws->area : w.area; }
static std::wstring WinMon(HWND h, Win& w) {
    if (w.ws) return w.ws->mon;
    if (!gHidden.count(h) && !gHiding.count(h)) { Mon* m = MonOfWindow(h); if (m) w.fmon = m->name; } // as flutuantes mudam de monitor à vontade
    return w.fmon;
}
// Esconde de uma vez as janelas que não são da área ativa do seu monitor (arranque, fim da pausa).
static void ApplyAreas() {
    if (!cfg.areas || gPaused) return;
    GUID desk = CurDesk();
    std::vector<HWND> hide;
    for (auto& kv : gWins) {
        if (!IsEqualGUID(kv.second.desk, desk)) continue;
        if (WinArea(kv.second) != AreaOf(WinMon(kv.first, kv.second)) && !gHidden.count(kv.first)) hide.push_back(kv.first);
    }
    for (HWND h : hide) HideWin(h);
}
// Indicador da área: ao trocar de área aparece no centro do monitor o número dela e os pontos 1..9
// (a atual acesa com as cores da borda, as que têm janelas marcadas). Não rouba o foco nem o rato.
static std::map<std::wstring, HWND> gOsds; static double gOsdT0 = 0; static bool gOsdOn = false;
static const double kOsdIn = 0.10, kOsdOut = 0.30;
#define kOsdHold (cfg.areaOsdMs / 1000.0)
static bool ThemeDark(const wchar_t* value);
static void OsdRender(HWND wnd, Mon* m, int n, const bool used[10], BYTE alpha) {
    UINT dpi = m->dpi; auto D = [&](int v) { return Scale(v, dpi); };
    int w = D(232), h = D(168), rad = D(18);
    bool dark = ThemeDark(L"SystemUsesLightTheme");
    BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr; void* tbits = nullptr;
    HDC dc = CreateCompatibleDC(nullptr), tdc = CreateCompatibleDC(nullptr);
    HBITMAP bmp = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HBITMAP tbmp = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &tbits, nullptr, 0);
    if (!bmp || !tbmp) { if (bmp) DeleteObject(bmp); if (tbmp) DeleteObject(tbmp); DeleteDC(dc); DeleteDC(tdc); return; }
    HGDIOBJ ob = SelectObject(dc, bmp), otb = SelectObject(tdc, tbmp);
    uint32_t* px = (uint32_t*)bits; uint32_t* tp = (uint32_t*)tbits;
    // texto: branco sobre preto numa máscara, que depois serve de transparência
    memset(tp, 0, (size_t)w * h * 4);
    SetBkMode(tdc, TRANSPARENT); SetTextColor(tdc, RGB(255, 255, 255));
    HFONT big = CreateFontW(-D(76), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI Variable Display");
    HFONT fntSmall = CreateFontW(-D(13), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI Variable Text");
    HGDIOBJ of = SelectObject(tdc, big);
    wchar_t num[4]; swprintf(num, 4, L"%d", n);
    RECT tr{ 0, D(4), w, D(112) }; DrawTextW(tdc, num, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(tdc, fntSmall);
    RECT sr{ 0, D(104), w, D(126) }; DrawTextW(tdc, (L"Área " + std::to_wstring(n)).c_str(), -1, &sr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(tdc, of); DeleteObject(big); DeleteObject(fntSmall);
    GdiFlush();
    int r1 = (cfg.c1 >> 16) & 255, g1 = (cfg.c1 >> 8) & 255, b1 = cfg.c1 & 255, r2 = (cfg.c2 >> 16) & 255, g2 = (cfg.c2 >> 8) & 255, b2 = cfg.c2 & 255;
    float bgR = dark ? 32 : 249, bgG = dark ? 32 : 249, bgB = dark ? 36 : 251, bgA = dark ? 0.86f : 0.90f;
    float txt = dark ? 245 : 28, dim = dark ? 92 : 196, mid = dark ? 150 : 140;
    float dotY = h - D(26), gap = D(17), dotR = D(4), x0 = w / 2.f - gap * 4;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        float fx = x + .5f, fy = y + .5f;
        float a = std::min(1.f, std::max(0.f, .5f - SdRound(fx, fy, w / 2.f, h / 2.f, w / 2.f, h / 2.f, (float)rad))) * bgA;
        float ring = std::min(1.f, std::max(0.f, .5f - fabsf(SdRound(fx, fy, w / 2.f, h / 2.f, w / 2.f - .5f, h / 2.f - .5f, (float)rad - .5f)) + .5f));
        float R = bgR, G = bgG, B = bgB;
        if (ring > 0) { float k = ring * .10f; float e = dark ? 255.f : 0.f; R += (e - R) * k; G += (e - G) * k; B += (e - B) * k; } // fio fino a toda a volta
        // pontos 1..9
        for (int i = 1; i <= 9; i++) {
            float cx = x0 + gap * (i - 1), rr = i == n ? dotR * 1.5f : dotR;
            float d = sqrtf((fx - cx) * (fx - cx) + (fy - dotY) * (fy - dotY)) - rr;
            float c = std::min(1.f, std::max(0.f, .5f - d)); if (c <= 0) continue;
            float cr, cg, cb;
            if (i == n) { float t = (fx - (cx - rr)) / (2 * rr); cr = r1 + (r2 - r1) * t; cg = g1 + (g2 - g1) * t; cb = b1 + (b2 - b1) * t; }
            else { float v = used[i] ? mid : dim; cr = cg = cb = v; }
            R += (cr - R) * c; G += (cg - G) * c; B += (cb - B) * c; a = std::max(a, c);
        }
        float t = (tp[(size_t)y * w + x] & 255) / 255.f; // texto por cima
        if (t > 0) { R += (txt - R) * t; G += (txt - G) * t; B += (txt - B) * t; a = a + (1 - a) * t; }
        px[(size_t)y * w + x] = ((uint32_t)(a * 255) << 24) | ((uint32_t)(R * a) << 16) | ((uint32_t)(G * a) << 8) | (uint32_t)(B * a);
    }
    POINT pt{ (m->work.left + m->work.right - w) / 2, (m->work.top + m->work.bottom - h) / 2 }, src{ 0, 0 }; SIZE sz{ w, h };
    BLENDFUNCTION bf{ AC_SRC_OVER, 0, alpha, AC_SRC_ALPHA };
    UpdateLayeredWindow(wnd, nullptr, &pt, &sz, dc, &src, 0, &bf, ULW_ALPHA);
    SelectObject(dc, ob); SelectObject(tdc, otb); DeleteObject(bmp); DeleteObject(tbmp); DeleteDC(dc); DeleteDC(tdc);
}
// aparece só no monitor que trocou de área (cada monitor tem as suas áreas)
static void OsdShow(Mon* target, int) {
    if (!cfg.areaOsd) return;
    static bool reg = false;
    if (!reg) { WNDCLASSEXW c{ sizeof c }; c.lpfnWndProc = DefWindowProcW; c.hInstance = gInst; c.lpszClassName = L"MosaicoArea"; RegisterClassExW(&c); reg = true; }
    double now = Now(), el = now - gOsdT0;
    bool visible = gOsdOn && el < kOsdIn + kOsdHold + kOsdOut;
    gOsdT0 = visible ? now - kOsdIn : now; // já à vista: troca o conteúdo e recomeça a contagem, sem voltar a aparecer
    GUID desk = CurDesk();
    for (auto it = gOsds.begin(); it != gOsds.end();) { // monitores que desapareceram
        if (!MonByName(it->first)) { DestroyWindow(it->second); it = gOsds.erase(it); } else ++it;
    }
    for (auto& kv : gOsds) if (!target || kv.first != target->name) ShowWindow(kv.second, SW_HIDE);
    for (auto& mm : gMons) {
        if (target && mm.name != target->name) continue;
        HWND& wnd = gOsds[mm.name];
        if (!wnd) {
            wnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST, L"MosaicoArea", L"",
                                  WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, gInst, nullptr);
            BOOL t = TRUE; DwmSetWindowAttribute(wnd, DWMWA_TRANSITIONS_FORCEDISABLED, &t, sizeof t);
            DwmSetWindowAttribute(wnd, DWMWA_EXCLUDED_FROM_PEEK, &t, sizeof t);
        }
        bool used[10] = {};
        for (auto& kv : gWins) if (IsEqualGUID(kv.second.desk, desk) && WinMon(kv.first, kv.second) == mm.name) used[std::min(9, std::max(1, WinArea(kv.second)))] = true;
        OsdRender(wnd, &mm, AreaOf(mm.name), used, visible ? 255 : 0);
        SetWindowPos(wnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }
    gOsdOn = true;
    SetTimer(gMsgWnd, TIMER_OSD, 15, nullptr);
}
static void OsdTick() {
    if (!gOsdOn) { KillTimer(gMsgWnd, TIMER_OSD); return; }
    double el = Now() - gOsdT0, a;
    if (el < kOsdIn) a = el / kOsdIn;
    else if (el < kOsdIn + kOsdHold) a = 1;
    else if (el < kOsdIn + kOsdHold + kOsdOut) a = 1 - EaseOut((el - kOsdIn - kOsdHold) / kOsdOut);
    else { for (auto& kv : gOsds) ShowWindow(kv.second, SW_HIDE); gOsdOn = false; KillTimer(gMsgWnd, TIMER_OSD); return; }
    BLENDFUNCTION bf{ AC_SRC_OVER, 0, (BYTE)lround(255 * std::min(1.0, std::max(0.0, a))), AC_SRC_ALPHA };
    for (auto& kv : gOsds) UpdateLayeredWindow(kv.second, nullptr, nullptr, nullptr, nullptr, nullptr, 0, &bf, ULW_ALPHA);
}
static RECT OffsetR(RECT r, int dy) { return RECT{ r.left, r.top + dy, r.right, r.bottom + dy }; }
static void SwitchArea(Mon* m, int n, HWND focus = nullptr) {
    if (!m || n < 1 || n > 9 || gPaused) return;
    int cur = AreaOf(m->name);
    if (n == cur) { if (focus) FocusWindow(focus, true); return; }
    GUID desk = CurDesk();
    Reconcile(); // apanha janelas que tenham escapado aos eventos
    // o ambiente do Windows guardado pode estar desatualizado: uma janela à vista está no ambiente atual
    for (auto& kv : gWins) if (!gHidden.count(kv.first) && !gHiding.count(kv.first) && OnVisibleDesk(kv.first)) kv.second.desk = desk;
    bool down = n > cur; // área maior vem de baixo, como a página seguinte
    int dy = H(m->full);
    std::vector<HWND> out, in;
    for (auto& kv : gWins) {
        HWND h = kv.first; Win& w = kv.second;
        if (!IsEqualGUID(w.desk, desk) || WinMon(h, w) != m->name) continue;
        int a = WinArea(w);
        if (a == cur && !gHidden.count(h) && !gHiding.count(h)) out.push_back(h);
        else if (a == n && (gHidden.count(h) || gHiding.count(h))) in.push_back(h);
    }
    gArea[m->name] = n;
    OsdShow(m, n); // gArea já tem a área nova
    Log(L"áreas: %s %d -> %d (saem %d, entram %d)", m->name.c_str(), cur, n, (int)out.size(), (int)in.size());
    if (out.empty() && in.empty()) { // diagnóstico: o que o Mosaico sabe das janelas
        Log(L"áreas: %d janelas geridas, ambiente atual %s", (int)gWins.size(), GuidStr(desk).c_str());
        for (auto& kv : gWins) {
            Mon* wm = MonOfWindow(kv.first);
            Log(L"  %p [%s] área %d monitor %s (está em %s) ambiente %s%s%s%s", kv.first, ExeOf(kv.first).c_str(), WinArea(kv.second),
                WinMon(kv.first, kv.second).c_str(), wm ? wm->name.c_str() : L"-", IsEqualGUID(kv.second.desk, desk) ? L"atual" : L"outro",
                kv.second.ws ? L"" : L" flutua", gHidden.count(kv.first) ? L" escondida" : L"", OnVisibleDesk(kv.first) ? L" visível" : L"");
        }
    }
    for (HWND h : out) {
        if (h == gBTarget) BorderHide();
        if (!cfg.anim || IsIconic(h)) { HideWin(h); continue; }
        RECT r = FinalRect(h);
        gHiding.insert(h);
        MoveTo(h, OffsetR(r, down ? -dy : dy), true);
        Anim* a = FindAnim(h);
        if (a) { a->hideEnd = true; a->restore = r; } else { gHiding.erase(h); HideWin(h); }
    }
    for (HWND h : in) {
        if (gHiding.count(h)) { gHiding.erase(h); if (Anim* a = FindAnim(h)) a->hideEnd = false; continue; } // ainda a sair: volta
        RECT r = Visual(h);
        if (cfg.anim) {
            RECT mg = Margins(h), from = OffsetR(r, down ? dy : -dy);
            RECT wr{ from.left - mg.left, from.top - mg.top, from.right + mg.right, from.bottom + mg.bottom };
            SetWindowPos(h, nullptr, wr.left, wr.top, W(wr), H(wr), SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER |
                         (IsHungAppWindow(h) ? SWP_ASYNCWINDOWPOS : 0));
        }
        UnhideWin(h);
        auto it = gWins.find(h);
        if (it != gWins.end() && !it->second.ws) MoveTo(h, r, true); // flutuante: volta ao seu sítio
    }
    Ws* ws = GetWsA(m->name, desk, n);
    Layout(ws, true);
    // foco: a janela pedida, a última usada nesta área, ou outra qualquer dela; área vazia fica sem foco
    HWND f = focus;
    if (!f && ws->last && std::find(in.begin(), in.end(), ws->last) != in.end()) f = ws->last;
    if (!f) for (HWND h : gMru) if (std::find(in.begin(), in.end(), h) != in.end()) { f = h; break; }
    if (!f && !in.empty()) f = in.front();
    if (f) FocusWindow(f, true);
    else {
        BorderHide(); gBTarget = nullptr;
        MoveCursor((m->work.left + m->work.right) / 2, (m->work.top + m->work.bottom) / 2);
        gHoverPt = POINT{ (m->work.left + m->work.right) / 2, (m->work.top + m->work.bottom) / 2 }; gHoverCand = nullptr; gHoverMoved = false;
        // o teclado não pode ficar numa janela escondida
        HWND fg = GetForegroundWindow(); fg = fg ? GetAncestor(fg, GA_ROOT) : nullptr;
        if (fg && std::find(out.begin(), out.end(), fg) != out.end()) {
            INPUT mv = {}; mv.type = INPUT_MOUSE; mv.mi.dwFlags = MOUSEEVENTF_MOVE; SendInput(1, &mv, sizeof(INPUT));
            if (HWND shell = GetShellWindow()) SetForegroundWindow(shell);
        }
    }
}
static Mon* ActiveMon() { // o monitor da janela com foco; sem ela, o do rato
    HWND f = Focused(); Mon* m = f ? MonOfWindow(f) : nullptr;
    return m ? m : FocusMon();
}
static void MoveWinToArea(HWND h, int n) {
    if (!h || n < 1 || n > 9 || gPaused) return;
    auto it = gWins.find(h); if (it == gWins.end()) return;
    Win& w = it->second;
    Mon* m = MonByName(WinMon(h, w)); if (!m) m = MonOfWindow(h); if (!m) return;
    int cur = WinArea(w); if (cur == n) return;
    if (w.ws) {
        Ws* from = w.ws; Ws* to = GetWsA(from->mon, from->desk, n);
        RemoveLeaf(from, h); InsertLeaf(to, h, to->last); w.ws = to; to->last = h;
        Layout(from, true);
    } else { w.area = n; w.fmon = m->name; }
    Log(L"áreas: %p da área %d para a %d", h, cur, n);
    if (cfg.followMovedWindow) { SwitchArea(m, n, h); return; }
    // fica-se: a janela desliza para fora e o foco passa para outra da área atual
    if (h == gBTarget) BorderHide();
    RECT r = FinalRect(h);
    if (cfg.anim) {
        gHiding.insert(h);
        MoveTo(h, OffsetR(r, n > cur ? -H(m->full) : H(m->full)), true);
        if (Anim* a = FindAnim(h)) { a->hideEnd = true; a->restore = r; } else { gHiding.erase(h); HideWin(h); }
    } else HideWin(h);
    Ws* ws = GetWsA(m->name, w.desk, cur);
    HWND f = (ws->last && ws->last != h && IsWindow(ws->last)) ? ws->last : nullptr;
    if (!f) { std::vector<Node*> ls; Leaves(ws->root, ls); if (!ls.empty()) f = ls.front()->hwnd; }
    if (f) FocusWindow(f, true);
}
static int FirstEmptyArea(Mon* m) {
    GUID desk = CurDesk(); bool used[10] = {};
    for (auto& kv : gWins) if (IsEqualGUID(kv.second.desk, desk) && WinMon(kv.first, kv.second) == m->name) used[std::min(9, std::max(1, WinArea(kv.second)))] = true;
    for (int i = 1; i <= 9; i++) if (!used[i] && i != AreaOf(m->name)) return i;
    return 0;
}
// Uma janela escondida apareceu sozinha ou ganhou o foco (barra de tarefas, Alt+Tab, notificação):
// traz a área dela para a frente. Se só reapareceu (o Windows ao mudar de ambiente), volta a esconder.
static void OnForeground(HWND h);
static std::set<HWND> gRevealed;
static void CheckRevealed() {
    std::set<HWND> v; v.swap(gRevealed);
    HWND fg = GetForegroundWindow(); fg = fg ? GetAncestor(fg, GA_ROOT) : nullptr;
    for (HWND h : v) {
        if (!gHidden.count(h) || !IsWindow(h)) continue;
        auto it = gWins.find(h); if (it == gWins.end()) { UnhideWin(h); continue; }
        Win& w = it->second;
        Mon* m = MonByName(WinMon(h, w));
        if (h == fg && m) { Log(L"áreas: %p pediu foco, mostrar área %d", h, WinArea(w)); SwitchArea(m, WinArea(w), h); OnForeground(h); }
        else { int how = gHidden[h]; if (how == 1) CloakView(h, true); else ShowWindow(h, SW_HIDE); }
    }
}
static LONG WINAPI CrashFilter(EXCEPTION_POINTERS*) { // falha grave: pelo menos não deixar janelas escondidas
    static bool once = false;
    if (!once) { once = true; Log(L"falha grave: a mostrar as janelas escondidas"); for (auto& kv : gHidden) { if (kv.second == 1) CloakView(kv.first, false); else ShowWindow(kv.first, SW_SHOWNA); } }
    return EXCEPTION_CONTINUE_SEARCH;
}
static void NoteRevealed(HWND h) { gRevealed.insert(h); SetTimer(gMsgWnd, TIMER_REVEAL, 60, nullptr); }
static void ReloadConfig() { // ligar/desligar as áreas reorganiza tudo a partir da área 1
    bool was = cfg.areas;
    LoadConfig();
    if (was != cfg.areas) { Log(L"áreas por monitor: %d", (int)cfg.areas); Relayout(); }
}
static bool Repeatable(Action a) {
    return a == A_FOCUS_L || a == A_FOCUS_R || a == A_FOCUS_U || a == A_FOCUS_D || a == A_SHRINK || a == A_GROW ||
           a == A_SHRINK_V || a == A_GROW_V || a == A_SWAP_L || a == A_SWAP_R || a == A_SWAP_U || a == A_SWAP_D ||
           a == A_DESK_PREV || a == A_DESK_NEXT;
}
static void SendMaskKey() { // impede o menu Iniciar de abrir quando se larga a tecla Win
    INPUT in[2] = {}; in[0].type = in[1].type = INPUT_KEYBOARD;
    in[0].ki.wVk = in[1].ki.wVk = 0xE8; in[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, in, sizeof(INPUT));
}
static HWND gCaptureWnd = nullptr;
static const UINT WM_APP_CAPTURED = WM_APP + 10;
static bool IsModifierVk(DWORD vk) {
    return vk == VK_LWIN || vk == VK_RWIN || vk == VK_SHIFT || vk == VK_LSHIFT || vk == VK_RSHIFT || vk == VK_CONTROL ||
           vk == VK_LCONTROL || vk == VK_RCONTROL || vk == VK_MENU || vk == VK_LMENU || vk == VK_RMENU;
}
static UINT CurrentMods() {
    UINT m = 0;
    if ((GetAsyncKeyState(VK_LWIN) | GetAsyncKeyState(VK_RWIN)) & 0x8000) m |= M_WIN;
    if (GetAsyncKeyState(VK_CONTROL) & 0x8000) m |= M_CTRL;
    if (GetAsyncKeyState(VK_MENU) & 0x8000) m |= M_ALT;
    if (GetAsyncKeyState(VK_SHIFT) & 0x8000) m |= M_SHIFT;
    return m;
}
static Action FindBind(UINT vk, UINT mods) {
    for (auto& b : gBinds) if (b.vk == vk && b.mods == mods) return (Action)b.action;
    return A_NONE;
}
static LRESULT CALLBACK KbProc(int code, WPARAM wp, LPARAM lp) {
    if (code != HC_ACTION) return CallNextHookEx(gKbHook, code, wp, lp);
    auto* k = (KBDLLHOOKSTRUCT*)lp;
    if (k->flags & LLKHF_INJECTED) return CallNextHookEx(gKbHook, code, wp, lp);
    DWORD vk = k->vkCode; if (vk > 255) return CallNextHookEx(gKbHook, code, wp, lp);
    bool down = wp == WM_KEYDOWN || wp == WM_SYSKEYDOWN;
    gPhys[vk] = down;
    if (!down && gKeyHeld[vk]) { gKeyHeld[vk] = false; return 1; } // engole o "largar" de uma tecla nossa
    if (!down) return CallNextHookEx(gKbHook, code, wp, lp);
    if (IsModifierVk(vk)) return CallNextHookEx(gKbHook, code, wp, lp);
    UINT mods = CurrentMods();
    if (gCaptureWnd) { // a janela de configurações está à espera de um atalho novo
        gKeyHeld[vk] = true;
        if (mods & (M_WIN | M_ALT)) SendMaskKey();
        PostMessageW(gCaptureWnd, WM_APP_CAPTURED, vk, mods);
        return 1;
    }
    if (!mods) return CallNextHookEx(gKbHook, code, wp, lp);
    Action a = FindBind(vk, mods);
    if (a == A_NONE && vk == VK_ADD) a = FindBind(VK_OEM_PLUS, mods);
    if (a == A_NONE && vk == VK_SUBTRACT) a = FindBind(VK_OEM_MINUS, mods);
    if (a == A_NONE && (mods & M_WIN) && (mods & (mods - 1))) // só com Win: Ctrl+Alt é o AltGr do teclado PT (@, €, {...})
        Log(L"tecla sem atalho: %s", ComboText(mods, vk, false).c_str()); // ajuda a ver o que chega pelo RDP
    if (a == A_NONE || (gPaused && a != A_PAUSE)) return CallNextHookEx(gKbHook, code, wp, lp);
    bool repeat = gKeyHeld[vk];
    gKeyHeld[vk] = true;
    if (!repeat && (mods & (M_WIN | M_ALT))) SendMaskKey(); // evita abrir o Iniciar / o menu da janela ao largar Win ou Alt
    if (!repeat || Repeatable(a)) PostMessageW(gMsgWnd, WM_APP_ACTION, a, (LPARAM)k->time);
    return 1;
}
// O Windows desliga em silêncio um hook de teclado que demore a responder (LowLevelHooksTimeout) e
// não avisa ninguém. Por isso o hook vive numa thread só dele, que não faz mais nada (o KbProc só
// decide e envia uma mensagem), e é religado de 30 em 30 s e quando o ecrã muda (reconexão do RDP):
// o novo entra antes de o antigo sair, por isso nenhuma tecla se perde.
static DWORD gKbThreadId = 0;
static const UINT WM_KB_REHOOK = WM_APP + 30;
static void KbInstall(bool log) {
    HHOOK n = SetWindowsHookExW(WH_KEYBOARD_LL, KbProc, gInst, 0);
    if (!n) { Log(L"teclado: não consegui ligar o hook (%u)", GetLastError()); return; }
    if (gKbHook) UnhookWindowsHookEx(gKbHook);
    gKbHook = n;
    if (log) Log(L"teclado religado");
}
static DWORD WINAPI KbThread(LPVOID ev) {
    MSG m; PeekMessageW(&m, nullptr, 0, 0, PM_NOREMOVE); // cria a fila antes de avisar que está pronta
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    KbInstall(false);
    SetEvent((HANDLE)ev);
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (m.message == WM_KB_REHOOK) KbInstall(m.wParam != 0);
    }
    if (gKbHook) UnhookWindowsHookEx(gKbHook);
    gKbHook = nullptr;
    return 0;
}
static void StartKbThread() {
    HANDLE ev = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    HANDLE t = CreateThread(nullptr, 0, KbThread, ev, 0, &gKbThreadId);
    if (t) { WaitForSingleObject(ev, 2000); CloseHandle(t); }
    CloseHandle(ev);
}
static void RehookKeyboard(bool log) { if (gKbThreadId) PostThreadMessageW(gKbThreadId, WM_KB_REHOOK, log, 0); }
static void LauncherToggle();
static void DoAction(Action a) {
    switch (a) {
    case A_FOCUS_L: ActFocus(0); break; case A_FOCUS_R: ActFocus(1); break;
    case A_FOCUS_U: ActFocus(2); break; case A_FOCUS_D: ActFocus(3); break;
    case A_SWAP_L: ActSwap(0); break; case A_SWAP_R: ActSwap(1); break;
    case A_SWAP_U: ActSwap(2); break; case A_SWAP_D: ActSwap(3); break;
    case A_MINIMIZE: { // só a janela ativa
        HWND f = Focused(); if (!f) break;
        Ws* ws = nullptr; auto it = gWins.find(f); if (it != gWins.end()) ws = it->second.ws;
        PostMessageW(f, WM_SYSCOMMAND, SC_MINIMIZE, 0);
        HWND next = nullptr; // o foco passa para a janela mais recente que fica à vista no mesmo monitor
        Mon* m = MonOfWindow(f);
        for (HWND h : gMru) if (h != f && IsWindow(h) && Eligible(h) && OnVisibleDesk(h) && MonOfWindow(h) == m) { next = h; break; }
        (void)ws;
        if (next) FocusWindow(next, true);
        break;
    }
    case A_CLOSE: ActClose(); break; case A_QUIT: ActQuit(); break;
    case A_FLOAT: ActFloat(); break; case A_FULL: ActFull(); break;
    case A_TOGGLE_SPLIT: ActToggleSplit(); break;
    case A_SHRINK: ActResize(false, false); break; case A_GROW: ActResize(true, false); break;
    case A_SHRINK_V: ActResize(false, true); break; case A_GROW_V: ActResize(true, true); break;
    case A_TERMINAL: Launch(cfg.terminal); break;
    case A_LAUNCHER: LauncherToggle(); break;
    case A_MON_L: FocusMonitor(MonInDir(MonOfWindow(Focused() ? Focused() : GetForegroundWindow()), 0)); break;
    case A_MON_R: FocusMonitor(MonInDir(MonOfWindow(Focused() ? Focused() : GetForegroundWindow()), 1)); break;
    case A_PAUSE: SetPaused(!gPaused); break;
    case A_DESK_PREV: if (cfg.areas) { Mon* m = ActiveMon(); if (m) SwitchArea(m, std::max(1, AreaOf(m->name) - 1)); break; }
        SendWinCtrl(VK_LEFT, true, 1); SetTimer(gMsgWnd, TIMER_DESKFOCUS, 320, nullptr); break;
    case A_DESK_NEXT: if (cfg.areas) { Mon* m = ActiveMon(); if (m) SwitchArea(m, std::min(9, AreaOf(m->name) + 1)); break; }
        SendWinCtrl(VK_RIGHT, true, 1); SetTimer(gMsgWnd, TIMER_DESKFOCUS, 320, nullptr); break;
    case A_DESK_NEW: if (cfg.areas) { Mon* m = ActiveMon(); int n = m ? FirstEmptyArea(m) : 0; if (n) SwitchArea(m, n); break; }
        SendWinCtrl('D', false, 1); break;
    case A_MOVE_DESK_PREV: case A_MOVE_DESK_NEXT: {
        HWND f = Focused(); bool next = a == A_MOVE_DESK_NEXT;
        if (cfg.areas) { auto it = f ? gWins.find(f) : gWins.end(); if (it != gWins.end()) MoveWinToArea(f, std::min(9, std::max(1, WinArea(it->second) + (next ? 1 : -1)))); }
        else MoveToDesktop(f, next ? -2 : -1);
        break;
    }
    default:
        if (a >= A_DESK_1 && a <= A_DESK_9) {
            if (cfg.areas) SwitchArea(ActiveMon(), a - A_DESK_1 + 1);
            else { GoToDesktop(a - A_DESK_1); SetTimer(gMsgWnd, TIMER_DESKFOCUS, 320, nullptr); }
        } else if (a >= A_MOVE_1 && a <= A_MOVE_9) {
            if (cfg.areas) MoveWinToArea(Focused(), a - A_MOVE_1 + 1);
            else MoveToDesktop(Focused(), a - A_MOVE_1);
        }
        break;
    }
}

// ---------------------------------------------------------------- eventos de janelas
static void LauncherHide();
// As janelas a flutuar ficam sempre por cima das que estão em mosaico, como no Hyprland: quando uma
// janela em mosaico ganha o foco (rato, clique, teclado), as flutuantes desse monitor voltam para cima.
static void RaiseFloats(HWND tiled) {
    Mon* m = MonOfWindow(tiled); if (!m) return;
    std::vector<HWND> fl;
    for (auto it = gMru.rbegin(); it != gMru.rend(); ++it) { // da menos para a mais recente: a última fica no topo
        auto w = gWins.find(*it);
        if (w == gWins.end() || w->second.ws || gHidden.count(*it) || gHiding.count(*it) || !OnVisibleDesk(*it) || MonOfWindow(*it) != m) continue;
        fl.push_back(*it);
    }
    for (auto& kv : gWins) // flutuantes que nunca tiveram foco
        if (!kv.second.ws && std::find(fl.begin(), fl.end(), kv.first) == fl.end() && !gHidden.count(kv.first) && OnVisibleDesk(kv.first) && MonOfWindow(kv.first) == m)
            fl.insert(fl.begin(), kv.first);
    for (HWND f : fl) SetWindowPos(f, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_ASYNCWINDOWPOS);
}
static void OnForeground(HWND h) {
    h = h ? GetAncestor(h, GA_ROOT) : nullptr;
    if (gLauncherWnd && h != gLauncherWnd && IsWindowVisible(gLauncherWnd)) LauncherHide();
    if (!h || IsOwn(h)) return;
    BorderSetTarget(h); // primeiro a borda: é o que se vê
    // Algumas apps (ex.: as webapps instaladas pelo Edge/Chrome) ativam primeiro uma janela auxiliar
    // e só depois a janela a sério, sem novo aviso: confirma daqui a pouco quem ficou à frente
    if (!BorderWanted(h)) SetTimer(gMsgWnd, TIMER_FGRETRY, 150, nullptr);
    UpdateLocHook(h);
    if (Eligible(h)) {
        gDeskHint = h;
        gMru.erase(std::remove(gMru.begin(), gMru.end(), h), gMru.end()); gMru.push_front(h);
        if (gMru.size() > 64) gMru.pop_back();
        auto it = gWins.find(h);
        if (it != gWins.end() && it->second.ws) { it->second.ws->last = h; gLastTiledFocus = h; RaiseFloats(h); }
    }
}
static void OnMoveSizeEnd(HWND h) {
    auto it = gWins.find(h); gDragging = nullptr;
    if (it == gWins.end() || !it->second.ws || gPaused) return;
    Ws* ws = it->second.ws;
    RECT now = Visual(h), was = gDragStart;
    bool resized = abs(W(now) - W(was)) > 2 || abs(H(now) - H(was)) > 2;
    if (resized) {
        ComputeWs(ws);
        Mon* m = MonByName(ws->mon); int g = GapFor(m);
        Node* n = FindLeaf(ws->root, h);
        auto adjust = [&](bool side, bool movedA /*borda do lado de dentro do filho a*/, int edge) {
            for (Node* c = n; c && c->parent; c = c->parent) {
                Node* p = c->parent;
                if (p->side != side || (p->a == c) != movedA) continue;
                double span = (side ? W(p->rect) : H(p->rect)) - g; if (span <= 0) return;
                double start = side ? p->rect.left : p->rect.top;
                double r = movedA ? (edge - start) / span : (edge - g - start) / span;
                p->ratio = std::min(0.9, std::max(0.1, r)); return;
            }
        };
        if (abs(now.right - was.right) > 2) adjust(true, true, now.right);
        if (abs(now.left - was.left) > 2) adjust(true, false, now.left);
        if (abs(now.bottom - was.bottom) > 2) adjust(false, true, now.bottom);
        if (abs(now.top - was.top) > 2) adjust(false, false, now.top);
        Layout(ws, true);
        return;
    }
    // arrasto: largar por cima de outra janela troca-as; noutro monitor muda de monitor
    POINT p; GetCursorPos(&p);
    for (HWND o : VisibleTiled()) {
        if (o == h) continue;
        RECT r = FinalRect(o);
        if (PtInRect(&r, p)) { SwapLeaves(h, o); return; }
    }
    Mon* m = MonOfPoint(p);
    if (m && m->name != ws->mon) { MoveToMon(h, m); return; }
    Layout(ws, true);
}
// Diagnóstico: quando uma janela minimiza, regista onde estava o ponteiro, o que está por baixo dele,
// que botões do rato estão premidos e qual é a janela ativa. Serve para descobrir quem pede o minimizar.
static void LogMinimize(HWND h) {
    POINT p; GetCursorPos(&p);
    HWND under = WindowFromPoint(p), root = under ? GetAncestor(under, GA_ROOT) : nullptr, fg = GetForegroundWindow();
    wchar_t t[128] = {}; GetWindowTextW(h, t, 128);
    Log(L"minimizar %p \"%s\" [%s] | rato %d,%d em %s (%s) [%s] | botões E%d D%d | ativa %p [%s]", h, t, ExeOf(h).c_str(), p.x, p.y,
        under ? ClassOf(under).c_str() : L"-", root ? ClassOf(root).c_str() : L"-", root ? ExeOf(root).c_str() : L"-",
        (GetAsyncKeyState(VK_LBUTTON) & 0x8000) ? 1 : 0, (GetAsyncKeyState(VK_RBUTTON) & 0x8000) ? 1 : 0, fg, fg ? ExeOf(fg).c_str() : L"-");
}
void CALLBACK WinEvt(HWINEVENTHOOK, DWORD ev, HWND h, LONG idObj, LONG idChild, DWORD, DWORD evTime) {
    if (idObj != OBJID_WINDOW || idChild != CHILDID_SELF || !h || IsOwn(h)) return;
    if (ev == EVENT_SYSTEM_FOREGROUND) Log(L"evento foco %p (chegou com %d ms de atraso)", h, (int)(GetTickCount() - evTime));
    switch (ev) {
    case EVENT_OBJECT_LOCATIONCHANGE:
        if (h == gBTarget) BorderFollow();
        return;
    case EVENT_SYSTEM_FOREGROUND: {
        HWND r = GetAncestor(h, GA_ROOT);
        if (r && gHidden.count(r)) { NoteRevealed(r); return; } // escolhida na barra de tarefas ou no Alt+Tab
        OnForeground(h); return;
    }
    case EVENT_OBJECT_CLOAKED:
        if (h == gBTarget) BorderHide();
        return;
    case EVENT_OBJECT_UNCLOAKED: {
        if (gHidden.count(h)) { NoteRevealed(h); return; }
        auto it = gWins.find(h);
        if (it != gWins.end()) { // pode ter sido movida para outro ambiente de trabalho virtual
            GUID d = DeskOf(h);
            if (it->second.ws && !IsEqualGUID(d, it->second.desk)) {
                Ws* from = it->second.ws; Ws* to = GetWs(from->mon, d);
                RemoveLeaf(from, h); InsertLeaf(to, h, to->last); it->second.ws = to;
                Layout(from, false); Layout(to, false);
            }
            it->second.desk = d;
            if (h == GetForegroundWindow()) BorderSetTarget(h);
            return;
        }
        if (!gPaused && Manageable(h)) AddWindow(h, false);
        return;
    }
    case EVENT_OBJECT_SHOW: case EVENT_SYSTEM_MINIMIZEEND:
        if (gHidden.count(h)) { NoteRevealed(h); return; }
        if (!gPaused && !gWins.count(h) && Manageable(h) && !Cloaked(h)) AddWindow(h, ev == EVENT_SYSTEM_MINIMIZEEND);
        return;
    case EVENT_OBJECT_DESTROY: RemoveWindow(h); return;
    case EVENT_OBJECT_HIDE: case EVENT_SYSTEM_MINIMIZESTART:
        if (ev == EVENT_SYSTEM_MINIMIZESTART) LogMinimize(h);
        if (gWins.count(h)) SetTimer(gMsgWnd, TIMER_RECONCILE, 30, nullptr); // confirma daqui a pouco
        // minimizada, ou escondida de facto (muitas apps escondem-se antes de fechar). Algumas apps mandam o
        // aviso "escondida" da janela principal quando escondem só uma parte dela: essas continuam visíveis.
        if (h == gBTarget && (ev == EVENT_SYSTEM_MINIMIZESTART || !IsWindowVisible(h) || Cloaked(h))) {
            Log(L"borda: %p %s, a borda sai", h, ev == EVENT_SYSTEM_MINIMIZESTART ? L"minimizada" : L"escondida");
            BorderFadeOut();
        }
        return;
    case EVENT_SYSTEM_MOVESIZESTART: gDragging = h; gDragStart = Visual(h); return;
    case EVENT_SYSTEM_MOVESIZEEND: OnMoveSizeEnd(h); return;
    }
}

// ---------------------------------------------------------------- janela de configurações
// Desenhada pelo próprio Mosaico, como o lançador: barra lateral, cartões, interruptores, deslizadores
// e atalhos em "teclas". Tudo é pintado num bitmap (formas com antialiasing por distância, o mesmo
// método da borda) e o texto com o ClearType do Windows. Segue o tema claro/escuro do Windows.
static HWND gSettings = nullptr;
static void RefreshIcons();
static void CheckUpdates(bool manual);
static std::wstring gUpdMsg; // resultado da última procura (aparece no Sobre, sem janelas por cima)
static int gOpenPage = -1;   // página com que as Configurações abrem (-1 = Geral)
static void StartUpdate(const std::wstring& best, const std::string& bestVer, bool fromRepo, bool ask = true);
static bool AutostartInstalled();
static int SetAutostart(bool on);

// ---------------------------------------------------------------- tema claro / escuro do Windows
// Os menus Win32 não seguem o modo escuro sozinhos. O uxtheme.dll tem funções (sem nome, só por
// número) que o Explorador usa: 135 SetPreferredAppMode, 136 FlushMenuThemes. Se não existirem,
// o menu fica claro, sem erro.
static bool ThemeDark(const wchar_t* value) { // value: AppsUseLightTheme ou SystemUsesLightTheme
    DWORD v = 1, n = sizeof v;
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", value, RRF_RT_REG_DWORD, nullptr, &v, &n);
    return v == 0;
}
static void UxCall(int ord, intptr_t a = 0, intptr_t b = 0) {
    static HMODULE ux = LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!ux) return;
    auto f = (intptr_t(WINAPI*)(intptr_t, intptr_t))GetProcAddress(ux, MAKEINTRESOURCEA(ord));
    if (f) f(a, b);
}
static void MenuTheme() { // o menu da bandeja segue o tema do sistema (barra de tarefas)
    UxCall(135, ThemeDark(L"SystemUsesLightTheme") ? 2 /*ForceDark*/ : 3 /*ForceLight*/);
    UxCall(136);
}

struct SetState { Config c; std::vector<std::pair<UINT, UINT>> binds; int capturing = -1; };
static SetState* gSS = nullptr;
static COLORREF ToCR(COLORREF rgb) { return RGB((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255); }
static COLORREF FromCR(COLORREF cr) { return ((COLORREF)GetRValue(cr) << 16) | ((COLORREF)GetGValue(cr) << 8) | GetBValue(cr); }
static void IniWrite(const wchar_t* sec, const wchar_t* key, const std::wstring& v) { WritePrivateProfileStringW(sec, key, v.c_str(), gIni.c_str()); }
static std::wstring Hex(COLORREF c) { wchar_t b[8]; swprintf(b, 8, L"%06x", (unsigned)c & 0xffffff); return b; }
static void SaveSettings() {
    Config& c = gSS->c; const wchar_t* g = L"geral";
    IniWrite(g, L"gaps", std::to_wstring(c.gap)); IniWrite(g, L"animacoes", c.anim ? L"1" : L"0");
    IniWrite(g, L"duracao_ms", std::to_wstring(c.animMs)); IniWrite(g, L"borda", c.borderOn ? L"1" : L"0");
    IniWrite(g, L"borda_px", std::to_wstring(c.border)); IniWrite(g, L"borda_ms", std::to_wstring(c.borderMs));
    IniWrite(g, L"cor1", Hex(c.c1)); IniWrite(g, L"cor2", Hex(c.c2)); IniWrite(g, L"opacidade_borda", std::to_wstring(c.borderAlpha));
    IniWrite(g, L"animacao_borda", c.borderStyle == 1 ? L"fade" : c.borderStyle == 2 ? L"nenhuma" : L"deslize");
    IniWrite(g, L"mover_rato", c.warpCursor ? L"1" : L"0"); IniWrite(g, L"foco_segue_rato", c.focusFollowsMouse ? L"1" : L"0");
    IniWrite(g, L"seguir_janela_movida", c.followMovedWindow ? L"1" : L"0"); IniWrite(g, L"atualizar_sozinho", c.autoUpdate ? L"1" : L"0");
    IniWrite(g, L"terminal", c.terminal);
    for (int i = 0; i < kNumBinds; i++) IniWrite(L"atalhos", gBinds[i].key, ComboText(gSS->binds[i].first, gSS->binds[i].second, false));
    IniWrite(g, L"areas_por_monitor", c.areas ? L"1" : L"0"); IniWrite(g, L"indicador_area", c.areaOsd ? L"1" : L"0");
    ReloadConfig(); RefreshIcons();
    gBCur = RECT{}; LayoutAll(true); BorderSetTarget(Focused());
    Log(L"configuração guardada");
}
static bool SettingsDirty() {
    const Config &a = gSS->c, &b = cfg;
    if (a.gap != b.gap || a.border != b.border || a.animMs != b.animMs || a.borderMs != b.borderMs || a.anim != b.anim ||
        a.borderOn != b.borderOn || a.warpCursor != b.warpCursor || a.focusFollowsMouse != b.focusFollowsMouse ||
        a.followMovedWindow != b.followMovedWindow || a.areas != b.areas || a.areaOsd != b.areaOsd || a.c1 != b.c1 || a.c2 != b.c2 || a.borderAlpha != b.borderAlpha || a.terminal != b.terminal || a.borderStyle != b.borderStyle || a.autoUpdate != b.autoUpdate)
        return true;
    for (int i = 0; i < kNumBinds; i++) if (gSS->binds[i].first != gBinds[i].mods || gSS->binds[i].second != gBinds[i].vk) return true;
    return false;
}

// ---- cores (0xRRGGBB)
struct Pal { bool dark; uint32_t bg, navHot, navSel, card, cardHot, stroke, text, sub, dim, ctrl, ctrlHot, ctrlStroke, input, rail, key, keyEdge, desk, win; };
static Pal gP;
static void LoadPal() {
    gP.dark = ThemeDark(L"AppsUseLightTheme");
    if (gP.dark) {
        gP.bg = 0x202020; gP.navHot = 0x2a2a2a; gP.navSel = 0x2d2d2d; gP.card = 0x2b2b2b; gP.cardHot = 0x323232; gP.stroke = 0x1c1c1c;
        gP.text = 0xffffff; gP.sub = 0xc8c8c8; gP.dim = 0x8c8c8c; gP.ctrl = 0x373737; gP.ctrlHot = 0x3d3d3d; gP.ctrlStroke = 0x454545;
        gP.input = 0x1f1f1f; gP.rail = 0x5a5a5a; gP.key = 0x3a3a3a; gP.keyEdge = 0x262626; gP.desk = 0x171717; gP.win = 0x2c2c2c;
    } else {
        gP.bg = 0xf3f3f3; gP.navHot = 0xeaeaea; gP.navSel = 0xe5e5e5; gP.card = 0xfbfbfb; gP.cardHot = 0xf6f6f6; gP.stroke = 0xe5e5e5;
        gP.text = 0x1b1b1b; gP.sub = 0x5d5d5d; gP.dim = 0x8f8f8f; gP.ctrl = 0xfefefe; gP.ctrlHot = 0xf5f5f5; gP.ctrlStroke = 0xd0d0d0;
        gP.input = 0xffffff; gP.rail = 0xc2c2c2; gP.key = 0xffffff; gP.keyEdge = 0xcfcfcf; gP.desk = 0xdde2ea; gP.win = 0xffffff;
    }
}
static uint32_t Mix(uint32_t a, uint32_t b, float t) {
    t = std::min(1.f, std::max(0.f, t));
    auto ch = [&](int s) { int x = (a >> s) & 255, y = (b >> s) & 255; return (uint32_t)(x + (y - x) * t + .5f) << s; };
    return ch(16) | ch(8) | ch(0);
}
static uint32_t OnAccent() { // texto sobre o gradiente: escuro se as cores forem claras
    auto lum = [](uint32_t c) { return .2126f * ((c >> 16) & 255) + .7152f * ((c >> 8) & 255) + .0722f * (c & 255); };
    return (lum(gSS->c.c1) + lum(gSS->c.c2)) / 2 > 140 ? 0x101010 : 0xffffff;
}

// ---- tela: bitmap de 32 bits onde se pintam as formas e o texto
static HDC gCv; static HBITMAP gCvBmp, gCvOld; static uint32_t* gCvPx; static int gCvW, gCvH; static RECT gClip;
static UINT gSDpi = 96;
static int D(float v) { return (int)lroundf(v * gSDpi / 96.f); }
static float DF(float v) { return v * gSDpi / 96.f; }
static void CvEnsure(int w, int h) {
    if (gCvBmp && w == gCvW && h == gCvH) return;
    if (!gCv) gCv = CreateCompatibleDC(nullptr);
    if (gCvBmp) { SelectObject(gCv, gCvOld); DeleteObject(gCvBmp); }
    BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = std::max(1, w); bi.bmiHeader.biHeight = -std::max(1, h);
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    gCvBmp = CreateDIBSection(gCv, &bi, DIB_RGB_COLORS, (void**)&gCvPx, nullptr, 0);
    gCvOld = (HBITMAP)SelectObject(gCv, gCvBmp); gCvW = std::max(1, w); gCvH = std::max(1, h);
}
static void SetClip(RECT r) {
    gClip = r; HRGN rg = CreateRectRgnIndirect(&r); SelectClipRgn(gCv, rg); DeleteObject(rg);
}
struct Grad { float x, y, len; uint32_t a, b; };
// retângulo arredondado (r = raio); ring > 0 desenha só o contorno com essa espessura
static void RR(float x, float y, float w, float h, float r, uint32_t c, float alpha = 1.f, float ring = 0, const Grad* g = nullptr) {
    if (w <= 0 || h <= 0 || alpha <= 0) return;
    GdiFlush();
    float hx = w / 2, hy = h / 2, cx = x + hx, cy = y + hy; r = std::min(r, std::min(hx, hy));
    int x0 = std::max((int)gClip.left, (int)floorf(x)), x1 = std::min((int)gClip.right, (int)ceilf(x + w));
    int y0 = std::max((int)gClip.top, (int)floorf(y)), y1 = std::min((int)gClip.bottom, (int)ceilf(y + h));
    float ri = std::max(0.f, r - ring);
    for (int Y = y0; Y < y1; Y++) {
        uint32_t* row = gCvPx + (size_t)Y * gCvW;
        for (int X = x0; X < x1; X++) {
            float px = X + .5f, py = Y + .5f, cov;
            bool inside = (X >= x + 1 && X + 1 <= x + w - 1 && Y >= y + r + 1 && Y + 1 <= y + h - r - 1) ||
                          (X >= x + r + 1 && X + 1 <= x + w - r - 1 && Y >= y + 1 && Y + 1 <= y + h - 1);
            if (inside && ring <= 0) cov = 1;
            else cov = std::min(1.f, std::max(0.f, .5f - SdRound(px, py, cx, cy, hx, hy, r)));
            if (cov <= 0) continue;
            if (ring > 0) {
                cov -= std::min(1.f, std::max(0.f, .5f - SdRound(px, py, cx, cy, hx - ring, hy - ring, ri)));
                if (cov <= 0) continue;
            }
            uint32_t col = g ? Mix(g->a, g->b, ((px - g->x) + (py - g->y)) / g->len) : c;
            float a = cov * alpha;
            row[X] = a >= .999f ? col : Mix(row[X] & 0xffffff, col, a);
        }
    }
}
static Grad AccentGrad(float x, float y, float w, float h) { return Grad{ x, y, std::max(1.f, w + h), gSS->c.c1, gSS->c.c2 }; }

// ---- letras
static HFONT gFTitle, gFHead, gFBody, gFSmall, gFIcon, gFIconBig, gFKey;
static int CALLBACK FontFound(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM p) { *(bool*)p = true; return 0; }
static bool FontExists(const wchar_t* face) {
    LOGFONTW lf{}; lf.lfCharSet = DEFAULT_CHARSET; wcsncpy_s(lf.lfFaceName, face, _TRUNCATE);
    bool found = false; HDC dc = GetDC(nullptr); EnumFontFamiliesExW(dc, &lf, FontFound, (LPARAM)&found, 0); ReleaseDC(nullptr, dc);
    return found;
}
static HFONT MkFont(float px, int weight, std::initializer_list<const wchar_t*> faces) {
    const wchar_t* face = L"Segoe UI";
    for (const wchar_t* f : faces) if (FontExists(f)) { face = f; break; }
    return CreateFontW(-D(px), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, face);
}
static void FreeFonts() { for (HFONT* f : { &gFTitle, &gFHead, &gFBody, &gFSmall, &gFIcon, &gFIconBig, &gFKey }) if (*f) { DeleteObject(*f); *f = nullptr; } }
static void MakeFonts() {
    FreeFonts();
    gFTitle = MkFont(28, FW_NORMAL, { L"Segoe UI Variable Display Semibold", L"Segoe UI Semibold" });
    gFHead = MkFont(14, FW_NORMAL, { L"Segoe UI Variable Text Semibold", L"Segoe UI Semibold" });
    gFBody = MkFont(14, FW_NORMAL, { L"Segoe UI Variable Text", L"Segoe UI" });
    gFSmall = MkFont(12, FW_NORMAL, { L"Segoe UI Variable Small", L"Segoe UI" });
    gFKey = MkFont(12.5f, FW_NORMAL, { L"Segoe UI Variable Text Semibold", L"Segoe UI Semibold" });
    gFIcon = MkFont(16, FW_NORMAL, { L"Segoe Fluent Icons", L"Segoe MDL2 Assets" });
    gFIconBig = MkFont(14, FW_NORMAL, { L"Segoe Fluent Icons", L"Segoe MDL2 Assets" });
}
static void Txt(const std::wstring& s, RECT r, HFONT f, uint32_t col, UINT fmt = DT_LEFT | DT_VCENTER | DT_SINGLELINE) {
    GdiFlush();
    SelectObject(gCv, f); SetTextColor(gCv, ToCR(col)); SetBkMode(gCv, TRANSPARENT);
    DrawTextW(gCv, s.c_str(), (int)s.size(), &r, fmt | DT_NOPREFIX | DT_END_ELLIPSIS);
}
static int TxtW(const std::wstring& s, HFONT f) { SelectObject(gCv, f); SIZE z{}; GetTextExtentPoint32W(gCv, s.c_str(), (int)s.size(), &z); return z.cx; }

// ---- elementos do ecrã (refeitos a cada mudança; servem para pintar e para saber onde se clicou)
enum Kind { K_NAV = 1, K_TOGGLE, K_SLIDER, K_EDIT, K_PRESET, K_SWATCH, K_BIND, K_BINDBTN, K_BUTTON, K_SCROLL, K_SEG, K_RESET,
            K_CARD = 50, K_HEAD, K_LABEL, K_PREVIEW, K_LOGO };
struct Item { int k; RECT r; int id = 0, sub = 0; std::wstring t, d; bool scroll = false; bool off = false; };
static std::vector<Item> gIt;
enum { T_ANIM = 1, T_FFM, T_WARP, T_FOLLOW, T_BORDER, T_AUTO, T_AREAS, T_OSD, T_AUTOUPD };
enum { S_GAP = 1, S_ANIM, S_BPX, S_BMS, S_ALPHA };
enum { B_SAVE = 1, B_CANCEL, B_INI, B_LOG, B_FOLDER, B_RESETALL, B_UPDATE };
static int gPage = 0, gHot = 0, gPress = 0, gFocusUid = 0, gDragUid = 0, gContentH = 0;
static bool gKbFocus = false, gAuto = false, gEditFocus = false;
static float gScroll = 0, gScrollTo = 0;
static RECT gContentClip{};
static std::wstring gStatus;
static HWND gEdit; static HBRUSH gEditBr;
static std::map<int, float> gKnob;
static const UINT_PTR TIMER_UI = 1;
static const wchar_t* kPages[] = { L"Geral", L"Borda", L"Atalhos", L"Sobre" };
static const wchar_t* kPageIcons[] = { L"", L"", L"", L"" };
static const uint32_t kPresets[][2] = { { 0x33ccff, 0x00ff99 }, { 0x89b4fa, 0xcba6f7 }, { 0xff79c6, 0xbd93f9 }, { 0xf38ba8, 0xfab387 },
                                        { 0xa6e3a1, 0x94e2d5 }, { 0xf9e2af, 0xfe640b }, { 0xffffff, 0x9399b2 } };
static const int kNumPresets = sizeof kPresets / sizeof kPresets[0];
static const wchar_t* kBorderStyles[] = { L"Deslize", L"Fade", L"Nenhuma" };

static int Uid(const Item& i) { return i.k < K_CARD ? (i.k << 20) | (i.id << 8) | i.sub : 0; }
static bool* TogRef(int id) {
    Config& c = gSS->c;
    switch (id) { case T_ANIM: return &c.anim; case T_FFM: return &c.focusFollowsMouse; case T_WARP: return &c.warpCursor;
    case T_FOLLOW: return &c.followMovedWindow; case T_AREAS: return &c.areas; case T_OSD: return &c.areaOsd; case T_BORDER: return &c.borderOn; case T_AUTO: return &gAuto; case T_AUTOUPD: return &c.autoUpdate; }
    return nullptr;
}
struct SlDef { int* v; int mn, mx, step; };
static SlDef SlRef(int id) {
    Config& c = gSS->c;
    switch (id) { case S_GAP: return { &c.gap, 0, 40, 1 }; case S_ANIM: return { &c.animMs, 30, 600, 10 };
    case S_BPX: return { &c.border, 1, 10, 1 }; case S_BMS: return { &c.borderMs, 30, 600, 10 }; case S_ALPHA: return { &c.borderAlpha, 40, 255, 5 }; }
    return { nullptr, 0, 1, 1 };
}
// Botão de repor em cada linha: 100+T_x (interruptores), 200+S_x (deslizadores) e os seguintes
enum { R_TERM = 1, R_BSTYLE, R_COLORS };
template <class T> static T& SameField(Config& d, T* inCur) { return *(T*)((char*)&d + ((char*)inCur - (char*)&gSS->c)); }
static bool ResetChanged(int rid) {
    Config d; Config& c = gSS->c;
    if (rid >= 200) { int* v = SlRef(rid - 200).v; return v && *v != SameField(d, v); }
    if (rid >= 100) { bool* b = TogRef(rid - 100); return b && rid - 100 != T_AUTO && *b != SameField(d, b); }
    switch (rid) {
    case R_TERM: return c.terminal != d.terminal;
    case R_BSTYLE: return c.borderStyle != d.borderStyle;
    case R_COLORS: return c.c1 != d.c1 || c.c2 != d.c2;
    }
    return false;
}
static void ResetDo(int rid) {
    Config d; Config& c = gSS->c;
    if (rid >= 200) { if (int* v = SlRef(rid - 200).v) *v = SameField(d, v); return; }
    if (rid >= 100) { if (bool* b = TogRef(rid - 100)) if (rid - 100 != T_AUTO) *b = SameField(d, b); return; }
    switch (rid) {
    case R_TERM: c.terminal = d.terminal; SetWindowTextW(gEdit, c.terminal.c_str()); break;
    case R_BSTYLE: c.borderStyle = d.borderStyle; break;
    case R_COLORS: c.c1 = d.c1; c.c2 = d.c2; break;
    }
}
static std::wstring SlText(int id) {
    SlDef s = SlRef(id); if (!s.v) return L"";
    if (id == S_ALPHA) return std::to_wstring((*s.v * 100 + 127) / 255) + L" %";
    return std::to_wstring(*s.v) + (id == S_ANIM || id == S_BMS ? L" ms" : L" px");
}
static bool BindIsDefault(int i) { UINT m, v; ParseCombo(gBinds[i].def, m, v); return gSS->binds[i].first == m && gSS->binds[i].second == v; }
static int BindGroup(int i) {
    int a = gBinds[i].action;
    if (a == A_DESK_PREV || a == A_DESK_NEXT || a == A_DESK_NEW || a == A_MOVE_DESK_PREV || a == A_MOVE_DESK_NEXT || (a >= A_DESK_1 && a <= A_MOVE_9)) return 2;
    if (a == A_TERMINAL || a == A_LAUNCHER || a == A_PAUSE) return 1;
    return 0;
}

// Janela estreita (ex.: metade de um monitor no mosaico): barra lateral só com ícones e controlos mais curtos,
// para a janela caber no espaço que o mosaico lhe dá (nunca sai do ecrã, nem a borda)
static bool Compact(int W) { return W < D(760); }
static int NavW(int W) { return Compact(W) ? D(60) : D(240); }
static void Build() {
    gIt.clear();
    RECT cr; GetClientRect(gSettings, &cr); int W = cr.right, H = cr.bottom;
    int navW = NavW(W), bar = D(68); bool compact = Compact(W);
    for (int i = 0; i < 4; i++) { Item it{ K_NAV, { D(8), D(80) + i * D(40), navW - D(8), D(80) + i * D(40) + D(36) }, i }; it.t = kPages[i]; gIt.push_back(it); }
    int bw = D(120), bh = D(32), by = H - bar + (bar - bh) / 2;
    // sem botão Guardar: cada alteração aplica-se sozinha (ApplySoon)
    { Item it{ K_BUTTON, { W - D(24) - bw, by, W - D(24), by + bh }, B_CANCEL }; it.t = L"Fechar"; gIt.push_back(it); }

    int x0 = navW + D(12), x1 = W - D(28);
    gContentClip = RECT{ navW, D(76), W, H - bar };
    int top = D(84), y = top - (int)lroundf(gScroll);
    auto push = [&](Item it) { it.scroll = true; gIt.push_back(it); };
    int lastCard = -1;
    auto card = [&](int h, const wchar_t* t, const wchar_t* d) { Item it{ K_CARD, { x0, y, x1, y + h } }; it.t = t ? t : L""; it.d = d ? d : L""; push(it); lastCard = (int)gIt.size() - 1; y += h + D(4); return it.r; };
    auto reserve = [&](int xLeft) { if (lastCard >= 0) gIt[lastCard].sub = xLeft; }; // até onde pode ir o texto do cartão
    bool firstHead = true;
    auto head = [&](const wchar_t* t) { y += firstHead ? 0 : D(22); firstHead = false; Item it{ K_HEAD, { x0 + D(2), y, x1, y + D(22) } }; it.t = t; push(it); y += D(30); };
    // os controlos ficam à esquerda do botão de repor (sempre visível; apagado quando a linha já está na origem)
    auto right = [&](RECT c, int w, int h) { int cy = (c.top + c.bottom) / 2; return RECT{ c.right - D(52) - w, cy - h / 2, c.right - D(52), cy + h / 2 }; };
    auto resetBtn = [&](RECT c, int rid) {
        int bs = D(30), cy = (c.top + c.bottom) / 2;
        Item it{ K_RESET, { c.right - D(14) - bs, cy - bs / 2, c.right - D(14), cy + bs / 2 }, rid }; it.off = !ResetChanged(rid); push(it);
    };
    auto toggle = [&](RECT c, int id, bool off = false) { Item it{ K_TOGGLE, right(c, D(40), D(20)), id }; it.off = off; push(it); reserve(it.r.left - D(124)); if (id != T_AUTO) resetBtn(c, 100 + id); };
    auto slider = [&](RECT c, int id, bool off = false) { Item it{ K_SLIDER, right(c, compact ? D(120) : D(200), D(28)), id }; it.off = off; push(it); reserve(it.r.left - D(104)); resetBtn(c, 200 + id); };
    auto button = [&](RECT c, int id, const wchar_t* t) { Item it{ K_BUTTON, right(c, D(120), D(32)), id }; it.t = t; push(it); reserve(it.r.left - D(16)); };
    int rowD = D(70), row = D(54);
    switch (gPage) {
    case 0: {
        head(L"Janelas");
        slider(card(rowD, L"Espaço entre janelas", L"Margem entre as janelas e à volta do ecrã."), S_GAP);
        toggle(card(rowD, L"Animações das janelas", L"Movimento suave ao abrir, fechar e reorganizar."), T_ANIM);
        slider(card(rowD, L"Duração das animações", L"Mais baixo é mais rápido."), S_ANIM, !gSS->c.anim);
        head(L"Rato e foco");
        toggle(card(rowD, L"Foco segue o rato", L"A janela por baixo do ponteiro fica ativa."), T_FFM);
        toggle(card(rowD, L"Levar o ponteiro com o foco", L"Ao mudar de janela pelo teclado, o ponteiro vai para o centro dela."), T_WARP);
        head(L"Áreas");
        toggle(card(rowD, L"Áreas por monitor", L"Win+1 a 9 troca só o monitor onde estás, como no Hyprland. Desligado usa os ambientes do Windows."), T_AREAS);
        toggle(card(rowD, L"Mostrar a área ao trocar", L"O número da área aparece por instantes no centro do monitor."), T_OSD);
        toggle(card(rowD, L"Ir com a janela movida", L"Ao mover uma janela para outra área ou ambiente, muda também para lá."), T_FOLLOW);
        head(L"Sistema");
        { RECT c = card(rowD, L"Terminal", L"Programa aberto pelo atalho do terminal."); Item it{ K_EDIT, right(c, compact ? D(170) : D(280), D(32)) }; push(it); reserve(it.r.left - D(16)); resetBtn(c, R_TERM); }
        toggle(card(rowD, L"Iniciar com o Windows", L"Arranca como administrador ao entrar na sessão. Pede confirmação."), T_AUTO);
        break;
    }
    case 1: {
        { Item it{ K_PREVIEW, { x0, y, x1, y + D(176) } }; push(it); y += D(176) + D(4); }
        head(L"Borda da janela ativa");
        toggle(card(rowD, L"Mostrar borda", L"Contorno com gradiente na janela que tem o foco."), T_BORDER);
        slider(card(row, L"Espessura", nullptr), S_BPX, !gSS->c.borderOn);
        slider(card(row, L"Opacidade", nullptr), S_ALPHA, !gSS->c.borderOn);
        {
            RECT c = card(rowD, L"Animação", L"Como a borda passa de uma janela para outra.");
            int w = compact ? D(66) : D(86), h = D(30), g = D(4), cy = (c.top + c.bottom) / 2, xr = c.right - D(52);
            resetBtn(c, R_BSTYLE);
            for (int i = 2; i >= 0; i--) {
                Item it{ K_SEG, { xr - w, cy - h / 2, xr, cy + h / 2 }, 1, i }; it.t = kBorderStyles[i]; it.off = !gSS->c.borderOn; push(it); xr -= w + g;
            }
            reserve(xr - D(8));
        }
        slider(card(rowD, L"Duração da animação", L"Tempo da borda a passar de uma janela para outra."), S_BMS, !gSS->c.borderOn || gSS->c.borderStyle == 2);
        head(L"Cores");
        {
            RECT c = card(rowD, L"Conjuntos", L"Gradientes prontos a usar.");
            int s = D(28), g = compact ? D(6) : D(10), cy = (c.top + c.bottom) / 2, xr = c.right - D(52);
            for (int i = kNumPresets - 1; i >= 0; i--) { Item it{ K_PRESET, { xr - s, cy - s / 2, xr, cy + s / 2 }, i }; push(it); xr -= s + g; }
            reserve(xr - D(8));
        }
        {
            RECT c = card(rowD, L"Personalizadas", L"Clica numa cor para a escolher.");
            int w = D(44), h = D(28), cy = (c.top + c.bottom) / 2, xr = c.right - D(52);
            resetBtn(c, R_COLORS);
            Item b{ K_SWATCH, { xr - w, cy - h / 2, xr, cy + h / 2 }, 2 }; push(b); xr -= w + D(34);
            Item a{ K_SWATCH, { xr - w, cy - h / 2, xr, cy + h / 2 }, 1 }; push(a); reserve(xr - w - D(96));
        }
        break;
    }
    case 2: {
        { Item it{ K_LABEL, { x0 + D(2), y, x1, y + D(20) } }; it.t = L"Clica num atalho para o mudar. Tem de incluir Win, Ctrl, Alt ou Shift."; push(it); y += D(26); }
        const wchar_t* groups[] = { L"Janelas", L"Mosaico e aplicações", L"Ambientes de trabalho" };
        firstHead = false;
        for (int gi = 0; gi < 3; gi++) {
            head(groups[gi]);
            for (int i = 0; i < kNumBinds; i++) {
                if (BindGroup(i) != gi) continue;
                int rh = compact ? D(72) : D(48); // estreita: nome em cima, teclas por baixo
                Item it{ K_BIND, { x0, y, x1, y + rh }, i }; it.t = gBinds[i].label; it.sub = compact; push(it);
                int bs = D(32), cy = y + rh / 2;
                Item c{ K_BINDBTN, { x1 - D(10) - bs, cy - bs / 2, x1 - D(10), cy + bs / 2 }, i, 2 }; c.off = !gSS->binds[i].second; push(c);
                Item r{ K_BINDBTN, { x1 - D(14) - 2 * bs, cy - bs / 2, x1 - D(14) - bs, cy + bs / 2 }, i, 1 }; r.off = BindIsDefault(i); push(r);
                y += rh + D(2);
            }
        }
        break;
    }
    case 3: {
        { Item it{ K_LOGO, { x0, y, x1, y + D(104) } }; push(it); y += D(104) + D(4); }
        head(L"Atualizações");
        toggle(card(rowD, L"Atualizar automaticamente", L"Instala as versões novas sozinho, sem perguntar. Desligado: o ícone mostra um ponto quando há uma."), T_AUTOUPD);
        {
            std::wstring nv(gUpdAvailVer.begin(), gUpdAvailVer.end()), v = VERSION;
            std::wstring t, d;
            t = gUpdating ? L"A atualizar para a versão " + gUpdVer : nv.empty() ? L"Versão " + v : L"Há uma versão nova: " + nv;
            d = gUpdating ? L"A compilar... O Mosaico fecha e volta a abrir sozinho quando acabar."
              : !nv.empty() ? L"Tens a " + v + L". O Mosaico fecha, compila e volta a abrir sozinho."
              : !gUpdMsg.empty() ? gUpdMsg : L"Procura no repositório se há uma versão mais recente.";
            button(card(rowD, t.c_str(), d.c_str()), B_UPDATE, nv.empty() ? L"Procurar" : L"Atualizar");
            if (gUpdating || gUpdChecking) { // a trabalhar: o botão mostra um ícone a rodar e não aceita cliques
                gIt.back().off = true; gIt.back().sub = 99;
                SetTimer(gSettings, TIMER_UI, 15, nullptr);
            }
        }
        head(L"Ficheiros");
        button(card(rowD, L"Configuração", gIni.c_str()), B_INI, L"Abrir");
        button(card(rowD, L"Registo (log)", gLog.c_str()), B_LOG, L"Abrir");
        button(card(rowD, L"Pasta do Mosaico", gDir.c_str()), B_FOLDER, L"Abrir pasta");
        head(L"Predefinições");
        button(card(rowD, L"Repor tudo", L"Volta às opções e atalhos de origem."), B_RESETALL, L"Repor");
        break;
    }
    }
    gContentH = y + (int)lroundf(gScroll) - top + D(20);
    int viewH = gContentClip.bottom - top;
    if (gContentH > viewH) {
        float frac = (float)viewH / gContentH, pos = gScroll / std::max(1, gContentH - viewH);
        int th = std::max(D(40), (int)(viewH * frac)), ty = top + (int)((viewH - th) * pos);
        Item it{ K_SCROLL, { W - D(14), ty, W - D(4), ty + th } }; gIt.push_back(it);
    }
    // a caixa de texto do terminal é um controlo verdadeiro do Windows, posto por cima do desenho
    bool shown = false;
    for (auto& it : gIt) if (it.k == K_EDIT) {
        RECT r = it.r;
        if (r.top >= gContentClip.top && r.bottom <= gContentClip.bottom) {
            int eh = D(20), cy = (r.top + r.bottom) / 2 - D(1);
            SetWindowPos(gEdit, nullptr, r.left + D(11), cy - eh / 2, r.right - r.left - D(22), eh, SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
            shown = true;
        }
    }
    if (!shown && IsWindowVisible(gEdit)) { if (GetFocus() == gEdit) SetFocus(gSettings); ShowWindow(gEdit, SW_HIDE); }
}
static Item* FindUid(int uid) { for (auto& i : gIt) if (uid && Uid(i) == uid) return &i; return nullptr; }
static int HitUid(POINT p) {
    for (int i = (int)gIt.size() - 1; i >= 0; i--) {
        Item& it = gIt[i]; if (!Uid(it)) continue;
        if (it.scroll && !PtInRect(&gContentClip, p)) continue;
        RECT r = it.r; if (it.k == K_TOGGLE || it.k == K_SLIDER) InflateRect(&r, D(6), D(8));
        if (PtInRect(&r, p)) return Uid(it);
    }
    return 0;
}

// ---- pintura
static void DrawLogo(float x, float y, float s) {
    float m = s / 16, g = s / 8, ts = (s - 2 * m - g) / 2, th = std::max(1.5f, s / 11), rad = ts * .32f;
    Grad gr{ x, y, 2 * s, gSS->c.c1, gSS->c.c2 };
    for (int i = 0; i < 4; i++) RR(x + m + (i & 1) * (ts + g), y + m + (i >> 1) * (ts + g), ts, ts, rad, 0, 1, th, &gr);
}
static void DrawKeys(int i, int xr, int cy, float alpha) {
    auto& b = gSS->binds[i];
    if (gSS->capturing == i) {
        std::wstring t = L"Prime o novo atalho…  (Esc cancela)";
        RECT r{ xr - TxtW(t, gFBody), cy - D(12), xr, cy + D(12) }; Txt(t, r, gFBody, gP.dark ? gSS->c.c1 : Mix(gSS->c.c1, 0, .35f), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        return;
    }
    if (!b.second) { RECT r{ xr - D(200), cy - D(12), xr, cy + D(12) }; Txt(L"Sem atalho", r, gFBody, gP.dim, DT_RIGHT | DT_VCENTER | DT_SINGLELINE); return; }
    std::vector<std::wstring> keys;
    if (b.first & M_WIN) keys.push_back(L"Win");
    if (b.first & M_CTRL) keys.push_back(L"Ctrl");
    if (b.first & M_ALT) keys.push_back(L"Alt");
    if (b.first & M_SHIFT) keys.push_back(L"Shift");
    keys.push_back(VkDisplay(b.second));
    int x = xr, h = D(26);
    for (int k = (int)keys.size() - 1; k >= 0; k--) {
        int w = std::max(D(28), TxtW(keys[k], gFKey) + D(18));
        x -= w;
        RR((float)x, (float)(cy - h / 2 + D(2)), (float)w, (float)h, DF(5), gP.keyEdge, alpha);
        RR((float)x, (float)(cy - h / 2), (float)w, (float)h, DF(5), gP.key, alpha);
        RR((float)x, (float)(cy - h / 2), (float)w, (float)h, DF(5), gP.keyEdge, alpha, DF(1));
        RECT r{ x, cy - h / 2, x + w, cy + h / 2 }; Txt(keys[k], r, gFKey, alpha < 1 ? gP.dim : gP.text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        x -= D(6);
    }
}
static void DrawPreviewScene(RECT r) {
    float x = (float)r.left, y = (float)r.top, w = (float)(r.right - r.left), h = (float)(r.bottom - r.top);
    RR(x, y, w, h, DF(8), gP.desk);
    Grad wall{ x, y, w + h, gSS->c.c1, gSS->c.c2 };
    RR(x, y, w, h, DF(8), 0, gP.dark ? .10f : .22f, 0, &wall);
    Config& c = gSS->c;
    float pad = DF(14), gap = DF(std::min(c.gap, 40) * .6f);
    float ax = x + pad, ay = y + pad, aw = w - 2 * pad, ah = h - 2 * pad;
    float lw = (aw - gap) / 2;
    struct Wn { float x, y, w, h; bool focus; } wins[3] = {
        { ax, ay, lw, ah, true }, { ax + lw + gap, ay, aw - lw - gap, (ah - gap) / 2, false },
        { ax + lw + gap, ay + (ah - gap) / 2 + gap, aw - lw - gap, (ah - gap) / 2, false } };
    for (auto& wn : wins) {
        RR(wn.x, wn.y, wn.w, wn.h, DF(7), gP.win);
        RR(wn.x, wn.y, wn.w, wn.h, DF(7), gP.dark ? 0x3a3a3a : 0xd8d8d8, 1, DF(1));
        RR(wn.x + DF(10), wn.y + DF(10), std::min(DF(70), wn.w * .4f), DF(6), DF(3), gP.rail, .7f);
        for (int l = 0; l < 4 && wn.y + DF(28) + l * DF(12) + DF(6) < wn.y + wn.h - DF(8); l++)
            RR(wn.x + DF(10), wn.y + DF(28) + l * DF(12), wn.w * (l % 2 ? .45f : .7f) - DF(10), DF(5), DF(2.5f), gP.rail, .35f);
        if (wn.focus && c.borderOn) {
            Grad g{ wn.x, wn.y, wn.w + wn.h, c.c1, c.c2 };
            RR(wn.x, wn.y, wn.w, wn.h, DF(7), 0, c.borderAlpha / 255.f, std::max(1.f, DF((float)c.border)), &g);
        }
    }
}
static void Paint(HDC dc) {
    RECT cr; GetClientRect(gSettings, &cr); int W = cr.right, H = cr.bottom;
    CvEnsure(W, H);
    SetClip(cr);
    { HBRUSH b = CreateSolidBrush(ToCR(gP.bg)); FillRect(gCv, &cr, b); DeleteObject(b); }
    int navW = NavW(W), bar = D(68); bool compact = Compact(W);
    // cabeçalho da barra lateral (estreita: só o logótipo)
    DrawLogo(compact ? (float)(navW - D(22)) / 2 : DF(20), DF(26), DF(22));
    if (!compact) Txt(L"Mosaico", RECT{ D(52), D(22), navW, D(52) }, gFHead, gP.text);
    auto focusRing = [&](const Item& it, float rad) {
        if (gKbFocus && Uid(it) == gFocusUid) {
            RECT r = it.r; InflateRect(&r, D(3), D(3));
            RR((float)r.left, (float)r.top, (float)(r.right - r.left), (float)(r.bottom - r.top), rad + DF(3), gP.text, 1, DF(2));
        }
    };
    auto drawItem = [&](Item& it) {
        int uid = Uid(it); bool hot = uid && uid == gHot, press = hot && uid == gPress;
        float x = (float)it.r.left, y = (float)it.r.top, w = (float)(it.r.right - it.r.left), h = (float)(it.r.bottom - it.r.top);
        switch (it.k) {
        case K_NAV: {
            bool sel = it.id == gPage;
            if (sel || hot) RR(x, y, w, h, DF(5), sel ? gP.navSel : gP.navHot);
            if (sel) { Grad g = AccentGrad(x, y + h / 2 - DF(8), DF(3), DF(16)); RR(x, y + h / 2 - DF(8), DF(3), DF(16), DF(1.5f), 0, 1, 0, &g); }
            if (compact) Txt(kPageIcons[it.id], it.r, gFIcon, gP.text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            else {
                Txt(kPageIcons[it.id], RECT{ it.r.left + D(14), it.r.top, it.r.left + D(40), it.r.bottom }, gFIcon, gP.text);
                Txt(it.t, RECT{ it.r.left + D(46), it.r.top, it.r.right, it.r.bottom }, gFBody, gP.text);
            }
            focusRing(it, DF(5));
            break;
        }
        case K_CARD: case K_LOGO: case K_PREVIEW: {
            RR(x, y, w, h, DF(6), gP.card); RR(x, y, w, h, DF(6), gP.stroke, 1, DF(1));
            if (it.k == K_PREVIEW) { RECT in = it.r; InflateRect(&in, -D(12), -D(12)); DrawPreviewScene(in); break; }
            if (it.k == K_LOGO) {
                DrawLogo(x + DF(24), y + h / 2 - DF(26), DF(52));
                Txt(L"Mosaico", RECT{ it.r.left + D(96), it.r.top + D(18), it.r.right, it.r.top + D(56) }, gFTitle, gP.text);
                Txt(L"Versão " VERSION L"  ·  Janelas em mosaico ao estilo Hyprland, para Windows", RECT{ it.r.left + D(98), it.r.top + D(58), it.r.right - D(16), it.r.top + D(80) }, gFBody, gP.sub);
                break;
            }
            int tr = it.sub ? it.sub : it.r.right - D(330);
            if (it.d.empty()) Txt(it.t, RECT{ it.r.left + D(20), it.r.top, tr, it.r.bottom }, gFBody, gP.text);
            else {
                Txt(it.t, RECT{ it.r.left + D(20), it.r.top + D(14), tr, it.r.top + D(34) }, gFBody, gP.text);
                Txt(it.d, RECT{ it.r.left + D(20), it.r.top + D(35), tr, it.r.top + D(54) }, gFSmall, gP.sub);
            }
            break;
        }
        case K_HEAD: Txt(it.t, it.r, gFHead, gP.text); break;
        case K_LABEL: Txt(it.t, it.r, gFBody, gP.sub); break;
        case K_TOGGLE: {
            bool on = *TogRef(it.id); float a = it.off ? .4f : 1.f;
            auto kn = gKnob.find(uid); float t = kn == gKnob.end() ? (on ? 1.f : 0.f) : kn->second;
            Txt(on ? L"Ligado" : L"Desligado", RECT{ it.r.left - D(110), it.r.top - D(4), it.r.left - D(12), it.r.bottom + D(4) }, gFBody, it.off ? gP.dim : gP.text, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            if (t > 0) { Grad g = AccentGrad(x, y, w, h); RR(x, y, w, h, h / 2, 0, a * t, 0, &g); }
            if (t < 1) { RR(x, y, w, h, h / 2, hot ? gP.ctrlHot : gP.input, a * (1 - t)); RR(x, y, w, h, h / 2, gP.sub, a * (1 - t), DF(1)); }
            float kd = DF(press ? 14 : hot ? 14 : 12), kx = x + DF(4) + t * (w - DF(8) - kd);
            if (press) kx -= t * DF(2);
            RR(kx, y + h / 2 - kd / 2, kd, kd, kd / 2, Mix(gP.sub, OnAccent(), t), a);
            focusRing(it, h / 2);
            break;
        }
        case K_SLIDER: {
            SlDef s = SlRef(it.id); float a = it.off ? .4f : 1.f;
            float f = (float)(*s.v - s.mn) / std::max(1, s.mx - s.mn);
            Txt(SlText(it.id), RECT{ it.r.left - D(90), it.r.top, it.r.left - D(14), it.r.bottom }, gFBody, it.off ? gP.dim : gP.text, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            float rx = x + DF(10), rw = w - DF(20), cy = y + h / 2;
            RR(rx, cy - DF(2), rw, DF(4), DF(2), gP.rail, a);
            Grad g = AccentGrad(rx, cy - DF(2), rw, DF(4));
            RR(rx, cy - DF(2), rw * f, DF(4), DF(2), 0, a, 0, &g);
            float tx = rx + rw * f, td = DF(20);
            RR(tx - td / 2, cy - td / 2, td, td, td / 2, gP.ctrl, a);
            RR(tx - td / 2, cy - td / 2, td, td, td / 2, gP.ctrlStroke, a, DF(1));
            float id = DF(press || uid == gDragUid ? 9 : hot ? 13 : 11);
            RR(tx - id / 2, cy - id / 2, id, id, id / 2, Mix(gSS->c.c1, gSS->c.c2, f), a);
            focusRing(it, DF(6));
            break;
        }
        case K_EDIT: {
            RR(x, y, w, h, DF(4), gP.input); RR(x, y, w, h, DF(4), gP.ctrlStroke, 1, DF(1));
            if (gEditFocus) { Grad g = AccentGrad(x, y + h - DF(2), w, DF(2)); RR(x + DF(1), y + h - DF(2), w - DF(2), DF(2), DF(1), 0, 1, 0, &g); }
            break;
        }
        case K_PRESET: {
            bool sel = gSS->c.c1 == kPresets[it.id][0] && gSS->c.c2 == kPresets[it.id][1];
            Grad g{ x, y, w + h, kPresets[it.id][0], kPresets[it.id][1] };
            float in = hot ? DF(-1) : 0;
            RR(x - in, y - in, w + 2 * in, h + 2 * in, w / 2, 0, 1, 0, &g);
            if (sel) RR(x - DF(4), y - DF(4), w + DF(8), h + DF(8), w / 2 + DF(4), gP.text, 1, DF(2));
            focusRing(it, w / 2 + DF(3));
            break;
        }
        case K_SWATCH: {
            uint32_t c = it.id == 1 ? gSS->c.c1 : gSS->c.c2;
            RR(x, y, w, h, DF(5), c); RR(x, y, w, h, DF(5), hot ? gP.text : gP.ctrlStroke, 1, DF(1));
            Txt(L"#" + Hex(c), RECT{ it.r.left - D(80), it.r.top, it.r.left - D(8), it.r.bottom }, gFSmall, gP.sub, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            focusRing(it, DF(5));
            break;
        }
        case K_BIND: {
            bool cap = gSS->capturing == it.id;
            bool rowHot = hot || ((gHot >> 20) == K_BINDBTN && ((gHot >> 8) & 0xfff) == it.id);
            RR(x, y, w, h, DF(6), rowHot || cap ? gP.cardHot : gP.card); RR(x, y, w, h, DF(6), gP.stroke, 1, DF(1));
            if (cap) { Grad g = AccentGrad(x, y, w, h); RR(x, y, w, h, DF(6), 0, 1, DF(1.5f), &g); }
            if (it.sub) { // janela estreita: nome em cima, teclas por baixo (à esquerda dos botões)
                Txt(it.t, RECT{ it.r.left + D(20), it.r.top + D(8), it.r.right - D(96), it.r.top + D(34) }, gFBody, gP.text);
                DrawKeys(it.id, it.r.right - D(96), it.r.top + D(50), 1.f);
            } else {
                Txt(it.t, RECT{ it.r.left + D(20), it.r.top, it.r.right - D(320), it.r.bottom }, gFBody, gP.text);
                DrawKeys(it.id, it.r.right - D(96), (it.r.top + it.r.bottom) / 2, 1.f);
            }
            focusRing(it, DF(6));
            break;
        }
        case K_RESET: case K_BINDBTN: { // botão com o ícone ao centro (repor / remover atalho)
            if (it.off && (it.k == K_RESET || it.sub == 1)) { // já está no valor de origem: o botão vê-se, apagado e sem reagir
                RR(x, y, w, h, DF(5), gP.bg); RR(x, y, w, h, DF(5), gP.ctrlStroke, .6f, DF(1));
                Txt(L"\ue777", it.r, gFIcon, gP.dim, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                break;
            }
            if (it.off) break;
            // rato por cima: o fundo passa às cores de destaque (como o Guardar de antes); ao carregar escurece
            if (hot) { Grad g = AccentGrad(x, y, w, h); RR(x, y, w, h, DF(5), 0, 1, 0, &g); if (press) RR(x, y, w, h, DF(5), 0x000000, .15f); }
            else { RR(x, y, w, h, DF(5), gP.ctrl); RR(x, y, w, h, DF(5), gP.ctrlStroke, 1, DF(1)); }
            bool remove = it.k == K_BINDBTN && it.sub != 1;
            Txt(remove ? L"\ue711" : L"\ue777", it.r, gFIcon, hot ? OnAccent() : gP.text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            focusRing(it, DF(5));
            break;
        }
        case K_BUTTON: {
            if (it.sub == 99) { // a procurar / a atualizar: 8 pontos em roda, o mais forte a girar (1 volta por segundo)
                RR(x, y, w, h, DF(5), gP.ctrl); RR(x, y, w, h, DF(5), gP.ctrlStroke, 1, DF(1));
                float cx = x + w / 2, cy = y + h / 2, rr = h * .27f, dr = DF(1.9f);
                double ph = fmod(Now(), 1.0) * 8;
                for (int i = 0; i < 8; i++) {
                    float an = i * 3.14159265f / 4 - 3.14159265f / 2;
                    double k = fmod(ph - i + 16, 8.0); // 0 = o ponto da frente; os outros vão apagando atrás dele
                    float a = (float)(1.0 - k / 8.0 * .85);
                    RR(cx + rr * cosf(an) - dr, cy + rr * sinf(an) - dr, 2 * dr, 2 * dr, dr, gP.text, a);
                }
                break;
            }
            bool accent = it.id == B_SAVE && !it.off;
            if (accent) {
                Grad g = AccentGrad(x, y, w, h); RR(x, y, w, h, DF(5), 0, 1, 0, &g);
                if (hot) RR(x, y, w, h, DF(5), press ? 0x000000 : 0xffffff, press ? .12f : .10f);
                Txt(it.t, it.r, gFHead, OnAccent(), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            } else {
                RR(x, y, w, h, DF(5), it.off ? gP.bg : hot ? gP.ctrlHot : gP.ctrl); RR(x, y, w, h, DF(5), gP.ctrlStroke, 1, DF(1));
                Txt(it.t, it.r, gFBody, it.off ? gP.dim : gP.text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }
            focusRing(it, DF(5));
            break;
        }
        case K_SEG: {
            bool sel = gSS->c.borderStyle == it.sub; float a = it.off ? .4f : 1.f;
            if (sel) { Grad g = AccentGrad(x, y, w, h); RR(x, y, w, h, DF(5), 0, a, 0, &g); }
            else { RR(x, y, w, h, DF(5), hot && !it.off ? gP.ctrlHot : gP.ctrl, a); RR(x, y, w, h, DF(5), gP.ctrlStroke, a, DF(1)); }
            Txt(it.t, it.r, sel ? gFHead : gFBody, it.off ? gP.dim : sel ? OnAccent() : gP.text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            focusRing(it, DF(5));
            break;
        }
        case K_SCROLL: RR(x + (hot || gDragUid == uid ? 0 : DF(3)), y, hot || gDragUid == uid ? w : w - DF(6), h, DF(3), gP.dim, .7f); break;
        }
    };
    // conteúdo (com scroll, recortado)
    SetClip(gContentClip);
    for (auto& it : gIt) if (it.scroll) drawItem(it);
    SetClip(cr);
    // título fixo da página, com um esbatido por baixo para o conteúdo passar
    Txt(kPages[gPage], RECT{ navW + D(14), D(20), W - D(28), D(70) }, gFTitle, gP.text);
    for (auto& it : gIt) if (!it.scroll) drawItem(it);
    // barra de baixo
    RR((float)navW, (float)(H - bar), (float)(W - navW), DF(1), 0, gP.dark ? 0x2e2e2e : 0xe0e0e0);
    int cancelL = W; for (auto& it : gIt) if (it.k == K_BUTTON && it.id == B_CANCEL && !it.scroll) cancelL = it.r.left;
    Txt(gStatus, RECT{ navW + D(14), H - bar, cancelL - D(16), H }, gFBody, gP.sub);
    GdiFlush();
    BitBlt(dc, 0, 0, W, H, gCv, 0, 0, SRCCOPY);
}

// ---- ações
static void SetStatus(const std::wstring& t) { gStatus = t; }
static const UINT_PTR TIMER_APPLY = 2;
// Aplica as alterações sozinho, um instante depois da última (um slider a arrastar só aplica quando pára)
static void ApplySoon() { if (gSettings && gSS && SettingsDirty()) SetTimer(gSettings, TIMER_APPLY, 200, nullptr); }
static void Refresh() { if (!gSettings) return; Build(); InvalidateRect(gSettings, nullptr, FALSE); ApplySoon(); }
static bool UiAnimating() {
    if (fabsf(gScroll - gScrollTo) > .5f) return true;
    if (gPage == 3 && (gUpdating || gUpdChecking)) return true; // botão Atualizar a rodar
    for (auto& kv : gKnob) { Item* it = FindUid(kv.first); if (it && fabsf(kv.second - (*TogRef(it->id) ? 1.f : 0.f)) > .001f) return true; }
    return false;
}
static void Kick() { if (UiAnimating()) SetTimer(gSettings, TIMER_UI, 15, nullptr); }
static void StartCapture(int i) {
    gSS->capturing = i; gCaptureWnd = gSettings;
    SetStatus(std::wstring(L"Prime o novo atalho para «") + gBinds[i].label + L"».");
}
static void EndCapture() { gCaptureWnd = nullptr; if (gSS) gSS->capturing = -1; }
static void LoadFromCurrent() {
    gSS->c = cfg; gSS->binds.clear();
    for (auto& b : gBinds) gSS->binds.push_back({ b.mods, b.vk });
    SetWindowTextW(gEdit, gSS->c.terminal.c_str());
}
static void ScrollTo(float v) {
    int viewH = gContentClip.bottom - D(84);
    gScrollTo = std::max(0.f, std::min(v, (float)std::max(0, gContentH - viewH)));
    Kick();
}
static void EnsureVisible(const Item& it) {
    if (!it.scroll) return;
    if (it.r.top < gContentClip.top + D(8)) ScrollTo(gScroll - (gContentClip.top + D(8) - it.r.top));
    else if (it.r.bottom > gContentClip.bottom - D(8)) ScrollTo(gScroll + (it.r.bottom - gContentClip.bottom + D(8)));
}
static void SetSlider(Item& it, int px) {
    SlDef s = SlRef(it.id); if (!s.v || it.off) return;
    float rx = it.r.left + DF(10), rw = (it.r.right - it.r.left) - DF(20);
    float f = std::min(1.f, std::max(0.f, (px - rx) / rw));
    int v = s.mn + (int)lroundf(f * (s.mx - s.mn) / s.step) * s.step;
    *s.v = std::min(s.mx, std::max(s.mn, v));
}
static void PickColor(int which) {
    static COLORREF custom[16];
    COLORREF& target = which == 1 ? gSS->c.c1 : gSS->c.c2;
    CHOOSECOLORW cc{ sizeof cc }; cc.hwndOwner = gSettings; cc.lpCustColors = custom;
    cc.rgbResult = ToCR(target); cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (ChooseColorW(&cc)) target = FromCR(cc.rgbResult);
}
static void Activate(Item it) {
    switch (it.k) {
    case K_NAV: if (gPage != it.id) { gPage = it.id; gScroll = gScrollTo = 0; EndCapture(); SetStatus(L""); } break;
    case K_TOGGLE: {
        if (it.off) break;
        if (it.id == T_AUTO) {
            SetStatus(L"A pedir confirmação ao Windows…"); Refresh(); UpdateWindow(gSettings);
            SetAutostart(!gAuto); bool was = gAuto; gAuto = AutostartInstalled();
            SetStatus(gAuto == was ? L"Não foi alterado." : gAuto ? L"O Mosaico passa a arrancar com o Windows." : L"O Mosaico já não arranca com o Windows.");
        } else { bool* b = TogRef(it.id); *b = !*b; }
        int uid = Uid(it); if (!gKnob.count(uid)) gKnob[uid] = *TogRef(it.id) ? 0.f : 1.f;
        break;
    }
    case K_PRESET: gSS->c.c1 = kPresets[it.id][0]; gSS->c.c2 = kPresets[it.id][1]; break;
    case K_SEG: if (!it.off) gSS->c.borderStyle = it.sub; break;
    case K_RESET: if (!it.off) { ResetDo(it.id); SetStatus(L"Reposto o valor de origem."); } break;
    case K_SWATCH: PickColor(it.id); break;
    case K_BIND:
        if (gSS->capturing == it.id) { EndCapture(); SetStatus(L"Cancelado."); }
        else StartCapture(it.id);
        break;
    case K_BINDBTN:
        if (it.off) break;
        if (it.sub == 1) { UINT m, v; ParseCombo(gBinds[it.id].def, m, v); gSS->binds[it.id] = { m, v }; SetStatus(L"Reposto o atalho de origem."); }
        else { gSS->binds[it.id] = { 0, 0 }; SetStatus(std::wstring(L"«") + gBinds[it.id].label + L"» ficou sem atalho."); }
        EndCapture();
        break;
    case K_BUTTON:
        if (it.sub == 99) break; // a procurar / a atualizar: ignora cliques
        switch (it.id) {
        case B_CANCEL:
            EndCapture(); KillTimer(gSettings, TIMER_APPLY);
            if (SettingsDirty()) SaveSettings(); // o que ainda estava por aplicar fica aplicado
            DestroyWindow(gSettings); return;
        case B_INI: ShellExecuteW(nullptr, L"open", L"notepad.exe", gIni.c_str(), nullptr, SW_SHOWNORMAL); break;
        case B_LOG: ShellExecuteW(nullptr, L"open", L"notepad.exe", gLog.c_str(), nullptr, SW_SHOWNORMAL); break;
        case B_FOLDER: ShellExecuteW(nullptr, L"open", gDir.c_str(), nullptr, nullptr, SW_SHOWNORMAL); break;
        case B_UPDATE:
            if (!gUpdAvailVer.empty()) StartUpdate(gUpdAvailPath, gUpdAvailVer, gUpdAvailRepo, false);
            else { gUpdMsg = L"A procurar no repositório..."; CheckUpdates(true); }
            Build(); // o botão passa logo a rodar
            break;
        case B_RESETALL: {
            Config d; d.floatClasses = cfg.floatClasses; d.floatExes = cfg.floatExes; d.ignoreExes = cfg.ignoreExes; gSS->c = d;
            for (int i = 0; i < kNumBinds; i++) { UINT m, v; ParseCombo(gBinds[i].def, m, v); gSS->binds[i] = { m, v }; }
            SetWindowTextW(gEdit, gSS->c.terminal.c_str());
            SetStatus(L"Tudo reposto.");
            break;
        }
        }
        break;
    }
    Refresh(); Kick();
}
static std::vector<int> FocusOrder() {
    std::vector<int> v;
    for (auto& it : gIt) if (it.k == K_NAV) v.push_back(Uid(it));
    for (auto& it : gIt) if (it.scroll && Uid(it) && it.k != K_SCROLL && !(it.off && (it.k == K_BINDBTN || it.k == K_BUTTON || it.k == K_RESET))) {
        if (it.k == K_EDIT) v.push_back(-1); else v.push_back(Uid(it));
    }
    for (auto& it : gIt) if (!it.scroll && it.k == K_BUTTON) v.push_back(Uid(it));
    return v;
}
static void MoveFocus(bool back) {
    std::vector<int> v = FocusOrder(); if (v.empty()) return;
    int cur = gEditFocus ? -1 : gFocusUid, idx = -1;
    for (size_t i = 0; i < v.size(); i++) if (v[i] == cur) idx = (int)i;
    idx = idx < 0 ? (back ? (int)v.size() - 1 : 0) : (idx + (back ? -1 : 1) + (int)v.size()) % (int)v.size();
    gKbFocus = true;
    if (v[idx] == -1) { gFocusUid = 0; SetFocus(gEdit); SendMessageW(gEdit, EM_SETSEL, 0, -1); }
    else { gFocusUid = v[idx]; if (GetFocus() != gSettings) SetFocus(gSettings); }
    if (Item* it = FindUid(gFocusUid)) EnsureVisible(*it);
    else for (auto& it : gIt) if (it.k == K_EDIT && v[idx] == -1) EnsureVisible(it);
    Refresh();
}
static LRESULT CALLBACK EditSub(HWND h, UINT m, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    if ((m == WM_KEYDOWN && (wp == VK_TAB || wp == VK_ESCAPE || wp == VK_RETURN)) ) { SendMessageW(gSettings, WM_KEYDOWN, wp, lp); return 0; }
    if (m == WM_CHAR && (wp == L'\t' || wp == 27 || wp == L'\r')) return 0;
    return DefSubclassProc(h, m, wp, lp);
}
static void ApplyFrameTheme(HWND h) {
    LoadPal();
    BOOL dark = gP.dark; DwmSetWindowAttribute(h, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof dark);
    COLORREF cap = ToCR(gP.bg), txt = ToCR(gP.text);
    DwmSetWindowAttribute(h, 35 /*DWMWA_CAPTION_COLOR*/, &cap, sizeof cap);
    DwmSetWindowAttribute(h, 36 /*DWMWA_TEXT_COLOR*/, &txt, sizeof txt);
    if (gEditBr) DeleteObject(gEditBr);
    gEditBr = CreateSolidBrush(ToCR(gP.input));
}
static LRESULT CALLBACK SettingsProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        gSettings = h; gSDpi = GetDpiForWindow(h); gPage = gOpenPage >= 0 ? gOpenPage : 0; gOpenPage = -1; gScroll = gScrollTo = 0; gHot = gPress = gFocusUid = gDragUid = 0;
        gKbFocus = false; gEditFocus = false; gStatus.clear(); gKnob.clear();
        MakeFonts(); ApplyFrameTheme(h);
        gEdit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL, 0, 0, 10, 10, h, (HMENU)100, gInst, nullptr);
        SendMessageW(gEdit, WM_SETFONT, (WPARAM)gFBody, FALSE);
        SetWindowSubclass(gEdit, EditSub, 1, 0);
        SetWindowTextW(gEdit, gSS->c.terminal.c_str());
        gAuto = false;
        // o "schtasks /Query" demora: corre à parte, para a janela abrir logo
        CreateThread(nullptr, 0, [](LPVOID) -> DWORD { bool on = AutostartInstalled(); HWND s = gSettings; if (s) PostMessageW(s, WM_APP + 21, on, 0); return 0; }, nullptr, 0, nullptr);
        Build();
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE && gSS && gSS->capturing >= 0) { EndCapture(); SetStatus(L"Cancelado."); Refresh(); }
        // os eventos do Windows ignoram as janelas do próprio Mosaico: avisa-se à mão (borda, ordem de uso)
        if (LOWORD(wp) != WA_INACTIVE) OnForeground(h);
        break;
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); Paint(dc); EndPaint(h, &ps); return 0; }
    case WM_SIZE:
        if (gSettings) { ScrollTo(gScrollTo); gScroll = gScrollTo; Refresh(); }
        if (h == gBTarget) BorderFollow(); // os eventos do Windows ignoram o próprio Mosaico: a borda segue à mão
        return 0;
    case WM_MOVE: if (h == gBTarget) BorderFollow(); break;
    case WM_GETMINMAXINFO: { auto* mm = (MINMAXINFO*)lp; UINT d = GetDpiForWindow(h); mm->ptMinTrackSize = { MulDiv(420, d, 96), MulDiv(360, d, 96) }; return 0; } // pequeno: tem de caber no espaço do mosaico
    case WM_DPICHANGED: {
        gSDpi = HIWORD(wp); MakeFonts(); SendMessageW(gEdit, WM_SETFONT, (WPARAM)gFBody, FALSE);
        RECT* r = (RECT*)lp; SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        Refresh(); return 0;
    }
    case WM_SETTINGCHANGE:
        if (lp && !wcscmp((const wchar_t*)lp, L"ImmersiveColorSet")) { ApplyFrameTheme(h); RedrawWindow(h, nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME | RDW_ALLCHILDREN); Refresh(); }
        return 0;
    case WM_CTLCOLOREDIT: { HDC dc = (HDC)wp; SetTextColor(dc, ToCR(gP.text)); SetBkColor(dc, ToCR(gP.input)); return (LRESULT)gEditBr; }
    case WM_COMMAND:
        if (LOWORD(wp) == 100) {
            if (HIWORD(wp) == EN_CHANGE && gSS) { wchar_t buf[1024]; GetWindowTextW(gEdit, buf, 1024); gSS->c.terminal = buf; Refresh(); }
            else if (HIWORD(wp) == EN_SETFOCUS) { gEditFocus = true; gFocusUid = 0; Refresh(); }
            else if (HIWORD(wp) == EN_KILLFOCUS) { gEditFocus = false; Refresh(); }
        }
        return 0;
    case WM_TIMER:
        if (wp == TIMER_APPLY) {
            KillTimer(h, TIMER_APPLY);
            if (gSS && SettingsDirty() && (!gSS || gSS->capturing < 0)) { SaveSettings(); SetStatus(L"Alterações aplicadas."); Build(); InvalidateRect(h, nullptr, FALSE); }
            return 0;
        }
        if (wp == TIMER_UI) {
            if (fabsf(gScroll - gScrollTo) > .5f) gScroll += (gScrollTo - gScroll) * .35f; else gScroll = gScrollTo;
            for (auto& kv : gKnob) {
                Item* it = FindUid(kv.first); if (!it) continue;
                float tg = *TogRef(it->id) ? 1.f : 0.f, step = 15.f / 130.f;
                kv.second = kv.second < tg ? std::min(tg, kv.second + step) : std::max(tg, kv.second - step);
            }
            if (!UiAnimating()) KillTimer(h, TIMER_UI);
            Refresh();
        }
        return 0;
    case WM_MOUSEMOVE: {
        POINT p{ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        if (gDragUid) {
            Item* it = FindUid(gDragUid);
            if (it && it->k == K_SLIDER) { SetSlider(*it, p.x); Refresh(); }
            else if (it && it->k == K_SCROLL) {
                int viewH = gContentClip.bottom - D(84), th = it->r.bottom - it->r.top;
                static int grab = 0; if (gPress == gDragUid) { grab = p.y - it->r.top; gPress = 0; }
                float pos = (float)(p.y - grab - D(84)) / std::max(1, viewH - th);
                gScroll = gScrollTo = std::max(0.f, std::min(1.f, pos)) * std::max(0, gContentH - viewH); Refresh();
            }
            return 0;
        }
        int hot = HitUid(p);
        if (hot != gHot) { gHot = hot; Refresh(); }
        TRACKMOUSEEVENT tme{ sizeof tme, TME_LEAVE, h, 0 }; TrackMouseEvent(&tme);
        return 0;
    }
    case WM_MOUSELEAVE: if (gHot && !gDragUid) { gHot = 0; Refresh(); } return 0;
    case WM_LBUTTONDOWN: {
        POINT p{ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        gKbFocus = false;
        if (GetFocus() != h) SetFocus(h);
        int uid = HitUid(p); Item* it = FindUid(uid);
        if (gSS->capturing >= 0 && !(it && it->k == K_BIND && it->id == gSS->capturing)) { EndCapture(); SetStatus(L"Cancelado."); }
        gPress = uid; gFocusUid = uid;
        if (it && (it->k == K_SLIDER || it->k == K_SCROLL)) {
            gDragUid = uid; SetCapture(h);
            if (it->k == K_SLIDER) SetSlider(*it, p.x); else gPress = uid;
        } else if (uid) SetCapture(h);
        Refresh();
        return 0;
    }
    case WM_LBUTTONUP: {
        POINT p{ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        if (GetCapture() == h) ReleaseCapture();
        if (gDragUid) { gDragUid = 0; gPress = 0; Refresh(); return 0; }
        int uid = HitUid(p), pr = gPress; gPress = 0;
        if (pr && uid == pr) { if (Item* it = FindUid(uid)) { Item copy = *it; Activate(copy); return 0; } }
        Refresh();
        return 0;
    }
    case WM_MOUSEWHEEL: ScrollTo(gScrollTo - GET_WHEEL_DELTA_WPARAM(wp) / 120.f * D(90)); return 0;
    case WM_KEYDOWN: {
        bool shift = GetKeyState(VK_SHIFT) & 0x8000;
        Item* f = gKbFocus ? FindUid(gFocusUid) : nullptr;
        switch (wp) {
        case VK_TAB: MoveFocus(shift); return 0;
        case VK_ESCAPE: if (gEditFocus) { SetFocus(h); return 0; } PostMessageW(h, WM_CLOSE, 0, 0); return 0;
        case VK_SPACE: case VK_RETURN:
            if (f && f->k != K_SLIDER) { Item copy = *f; Activate(copy); }
            return 0;
        case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN:
            if (f && f->k == K_SLIDER && !f->off) {
                SlDef s = SlRef(f->id); int d = (wp == VK_RIGHT || wp == VK_UP) ? s.step : -s.step;
                *s.v = std::min(s.mx, std::max(s.mn, *s.v + d)); Refresh();
            } else if (f && f->k == K_NAV && (wp == VK_UP || wp == VK_DOWN)) {
                int n = (f->id + (wp == VK_DOWN ? 1 : 3)) % 4; gPage = n; gScroll = gScrollTo = 0; Refresh();
                for (auto& i : gIt) if (i.k == K_NAV && i.id == n) gFocusUid = Uid(i);
                Refresh();
            } else ScrollTo(gScrollTo + (wp == VK_DOWN ? D(60) : wp == VK_UP ? -D(60) : 0));
            return 0;
        case VK_PRIOR: ScrollTo(gScrollTo - (gContentClip.bottom - gContentClip.top) * .8f); return 0;
        case VK_NEXT: ScrollTo(gScrollTo + (gContentClip.bottom - gContentClip.top) * .8f); return 0;
        case VK_HOME: ScrollTo(0); return 0;
        case VK_END: ScrollTo(1e9f); return 0;
        }
        break;
    }
    case WM_APP_CAPTURED: {
        int i = gSS->capturing; UINT vk = (UINT)wp, mods = (UINT)lp;
        EndCapture();
        if (i < 0) break;
        if (vk == VK_ESCAPE && !mods) { SetStatus(L"Cancelado."); Refresh(); break; }
        if (!mods) { SetStatus(L"O atalho tem de ter Win, Ctrl, Alt ou Shift."); Refresh(); break; }
        std::wstring note = L"Atalho alterado.";
        for (int j = 0; j < kNumBinds; j++)
            if (j != i && gSS->binds[j].first == mods && gSS->binds[j].second == vk) {
                gSS->binds[j] = { 0, 0 };
                note = std::wstring(L"Estava em «") + gBinds[j].label + L"», que ficou sem atalho.";
            }
        if (mods == (M_WIN | M_CTRL) && (vk == VK_LEFT || vk == VK_RIGHT || vk == 'D' || vk == VK_F4))
            note += L" Atenção: tapa um atalho do Windows para ambientes virtuais.";
        gSS->binds[i] = { mods, vk };
        SetStatus(note); Refresh();
        break;
    }
    case WM_APP + 21: gAuto = wp != 0; Refresh(); return 0;
    case WM_APP + 22: Refresh(); return 0; // estado das atualizações mudou
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY:
        RemoveWindow(h);
        EndCapture(); KillTimer(h, TIMER_UI); KillTimer(h, TIMER_APPLY);
        gSettings = nullptr; gEdit = nullptr; delete gSS; gSS = nullptr; gIt.clear();
        FreeFonts();
        if (gEditBr) { DeleteObject(gEditBr); gEditBr = nullptr; }
        if (gCvBmp) { SelectObject(gCv, gCvOld); DeleteObject(gCvBmp); gCvBmp = nullptr; }
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
static void OpenSettings();
// Abre as Configurações já numa página (3 = Sobre)
static void OpenSettingsAt(int page) {
    if (gSettings) { gPage = page; gScroll = gScrollTo = 0; EndCapture(); SetStatus(L""); Refresh(); }
    else gOpenPage = page;
    OpenSettings();
}
static void OpenSettings() {
    if (gSettings) { ShowWindow(gSettings, SW_SHOWNORMAL); SetForegroundWindow(gSettings); return; }
    static bool reg = false;
    if (!reg) {
        INITCOMMONCONTROLSEX icc{ sizeof icc, ICC_STANDARD_CLASSES }; InitCommonControlsEx(&icc);
        WNDCLASSEXW wc{ sizeof wc }; wc.lpfnWndProc = SettingsProc; wc.hInstance = gInst; wc.lpszClassName = L"MosaicoSettings";
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.hbrBackground = nullptr; wc.hIcon = gIcon;
        RegisterClassExW(&wc); reg = true;
    }
    gSS = new SetState; gSS->c = cfg;
    for (auto& b : gBinds) gSS->binds.push_back({ b.mods, b.vk });
    POINT p; GetCursorPos(&p); Mon* m = MonOfPoint(p); UINT dpi = m ? m->dpi : 96;
    RECT r{ 0, 0, MulDiv(900, dpi, 96), MulDiv(660, dpi, 96) };
    DWORD st = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
    AdjustWindowRectExForDpi(&r, st, FALSE, 0, dpi);
    int w = W(r), hh = H(r);
    if (m) { w = std::min(w, W(m->work) - 40); hh = std::min(hh, H(m->work) - 40); }
    int x = m ? (m->work.left + m->work.right - w) / 2 : CW_USEDEFAULT, y = m ? (m->work.top + m->work.bottom - hh) / 2 : CW_USEDEFAULT;
    HWND h = CreateWindowExW(0, L"MosaicoSettings", L"Mosaico - Configurações", st, x, y, w, hh, nullptr, nullptr, gInst, nullptr);
    ShowWindow(h, SW_SHOWNORMAL);
    // entra já no mosaico (o Windows não avisa o Mosaico das suas próprias janelas, só a verificação de 2 em 2 s)
    if (!gPaused && !gWins.count(h) && Manageable(h)) AddWindow(h, false);
    FocusWindow(h, true);
}

// ---------------------------------------------------------------- lançador de aplicações (Win+Espaço)
// Lista as aplicações da pasta "Aplicações" do Windows (shell:AppsFolder: programas do menu Iniciar e
// apps da Loja), filtra enquanto se escreve e abre a escolhida. As mais usadas aparecem primeiro.
struct AppEntry { std::wstring name, id, key; HBITMAP icon = nullptr; bool iconTried = false; int uses = 0; };
static std::vector<AppEntry> gApps;
static std::map<std::wstring, int> gAppUses;
static HWND gLauncher = nullptr;
static std::wstring gLQuery;
static std::vector<int> gLResults;
static int gLSel = 0, gLHover = -1;
static double gLT0 = -1, gLShown = 0;
static HFONT gLFontBig = nullptr, gLFont = nullptr;
static UINT gLDpi = 96;
static const int kLRows = 8;

static std::wstring Fold(const std::wstring& s) { // minúsculas e sem acentos
    std::wstring t = Lower(s);
    int n = FoldStringW(MAP_COMPOSITE, t.c_str(), (int)t.size(), nullptr, 0);
    std::wstring d(n, 0); FoldStringW(MAP_COMPOSITE, t.c_str(), (int)t.size(), &d[0], n);
    std::wstring r; for (wchar_t c : d) if (c < 0x300 || c > 0x36F) r += c;
    return r;
}
static std::wstring UsesFile() { return gDir + L"\\lancador.txt"; }
static void LoadUses() {
    gAppUses.clear();
    FILE* f = _wfopen(UsesFile().c_str(), L"r, ccs=UTF-8"); if (!f) return;
    wchar_t line[2048];
    while (fgetws(line, 2048, f)) {
        wchar_t* tab = wcschr(line, L'\t'); if (!tab) continue;
        *tab = 0; std::wstring id = tab + 1; while (!id.empty() && (id.back() == L'\n' || id.back() == L'\r')) id.pop_back();
        gAppUses[id] = _wtoi(line);
    }
    fclose(f);
}
static void SaveUses() {
    FILE* f = _wfopen(UsesFile().c_str(), L"w, ccs=UTF-8"); if (!f) return;
    for (auto& kv : gAppUses) fwprintf(f, L"%d\t%s\n", kv.second, kv.first.c_str());
    fclose(f);
}
static bool EndsWith(const std::wstring& s, const wchar_t* e) { size_t n = wcslen(e); return s.size() >= n && s.compare(s.size() - n, n, e) == 0; }
// Lê a lista de aplicações do Windows (pasta "Aplicações"). Demora 1-3 s na primeira vez, por isso
// corre numa thread à parte logo ao arrancar: o primeiro Ctrl+Espaço já encontra a lista pronta.
static std::vector<AppEntry> ScanApps() {
    std::vector<AppEntry> out;
    IShellItem* folder = nullptr; IEnumShellItems* en = nullptr;
    if (SUCCEEDED(SHGetKnownFolderItem(FOLDERID_AppsFolder, KF_FLAG_DEFAULT, nullptr, IID_IShellItem, (void**)&folder)) &&
        SUCCEEDED(folder->BindToHandler(nullptr, BHID_EnumItems, IID_IEnumShellItems, (void**)&en))) {
        IShellItem* it = nullptr;
        while (en->Next(1, &it, nullptr) == S_OK) {
            LPWSTR n = nullptr, p = nullptr;
            if (SUCCEEDED(it->GetDisplayName(SIGDN_NORMALDISPLAY, &n)) && SUCCEEDED(it->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &p))) {
                AppEntry a; a.name = n; a.id = p; a.key = Fold(a.name);
                std::wstring li = Lower(a.id);
                bool junk = EndsWith(li, L".url") || EndsWith(li, L".chm") || EndsWith(li, L".txt") || EndsWith(li, L".pdf") ||
                            EndsWith(li, L".htm") || EndsWith(li, L".html") || EndsWith(li, L".rtf") || li.find(L"http") == 0 ||
                            a.key.find(L"uninstall") == 0 || a.key.find(L"desinstalar") == 0;
                if (!junk) out.push_back(a);
            }
            if (n) CoTaskMemFree(n);
            if (p) CoTaskMemFree(p);
            it->Release();
        }
    }
    if (en) en->Release();
    if (folder) folder->Release();
    return out;
}
static void ApplyApps(std::vector<AppEntry>&& list, double ms) { // na thread principal: guarda a lista, mantém os ícones já lidos
    std::map<std::wstring, HBITMAP> oldIcons;
    for (auto& a : gApps) if (a.icon) oldIcons[a.id] = a.icon;
    gApps = std::move(list);
    for (auto& a : gApps) {
        auto oi = oldIcons.find(a.id); if (oi != oldIcons.end()) { a.icon = oi->second; a.iconTried = true; oldIcons.erase(oi); }
        auto u = gAppUses.find(a.id); a.uses = u == gAppUses.end() ? 0 : u->second;
    }
    for (auto& kv : oldIcons) DeleteObject(kv.second);
    Log(L"lançador: %d aplicações indexadas em %.0f ms", (int)gApps.size(), ms);
}
static void IndexApps() { double t0 = Now(); auto v = ScanApps(); ApplyApps(std::move(v), (Now() - t0) * 1000); }
static const UINT WM_APP_INDEXED = WM_APP + 50;
static bool gIndexing = false;
static DWORD WINAPI IndexThread(LPVOID) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    double t0 = Now();
    auto* v = new std::vector<AppEntry>(ScanApps());
    CoUninitialize();
    int ms = (int)((Now() - t0) * 1000);
    if (!PostMessageW(gMsgWnd, WM_APP_INDEXED, (WPARAM)ms, (LPARAM)v)) delete v;
    return 0;
}
static void IndexAppsAsync() {
    if (gIndexing) return;
    gIndexing = true;
    HANDLE t = CreateThread(nullptr, 0, IndexThread, nullptr, 0, nullptr);
    if (t) CloseHandle(t); else { gIndexing = false; IndexApps(); }
}
static int AppScore(const AppEntry& a, const std::wstring& q) {
    int bonus = std::min(a.uses, 50) * 6 - (int)a.key.size() / 3;
    if (q.empty()) return a.uses > 0 ? 1000 + bonus : -1;
    const std::wstring& n = a.key;
    size_t pos = n.find(q);
    int s = -1;
    if (pos == 0) s = 1000;
    else if (pos != std::wstring::npos && !iswalnum(n[pos - 1])) s = 850;
    else if (pos != std::wstring::npos) s = 500;
    else {
        std::wstring ini; bool start = true;
        for (wchar_t c : n) { if (start && iswalnum(c)) ini += c; start = !iswalnum(c); }
        if (ini.find(q) == 0) s = 700;
        else { // letras pela ordem, com saltos
            size_t i = 0, gaps = 0, last = 0;
            for (size_t j = 0; j < n.size() && i < q.size(); j++) if (n[j] == q[i]) { if (i && j > last + 1) gaps++; last = j; i++; }
            if (i == q.size()) s = 300 - (int)gaps * 20;
        }
    }
    return s < 0 ? -1 : s + bonus;
}
static void LauncherFilter() {
    std::wstring q = Fold(gLQuery);
    std::vector<std::pair<int, int>> sc;
    for (int i = 0; i < (int)gApps.size(); i++) { int s = AppScore(gApps[i], q); if (s >= 0) sc.push_back({ -s, i }); }
    std::sort(sc.begin(), sc.end());
    gLResults.clear();
    for (auto& p : sc) { if ((int)gLResults.size() >= kLRows) break; gLResults.push_back(p.second); }
    gLSel = 0; gLHover = -1;
}
static int LS(int v) { return MulDiv(v, gLDpi, 96); }
static void LauncherResize() {
    if (!gLauncher) return;
    RECT r; GetWindowRect(gLauncher, &r);
    int rows = (int)gLResults.size();
    int h = LS(16 + 44 + 16) + (rows ? LS(8) + rows * LS(42) : 0);
    SetWindowPos(gLauncher, nullptr, 0, 0, W(r), h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(gLauncher, nullptr, FALSE);
}
static void LauncherHide() {
    if (!gLauncher || !IsWindowVisible(gLauncher)) return;
    ShowWindow(gLauncher, SW_HIDE); gLT0 = -1; KillTimer(gMsgWnd, TIMER_LAUNCHER);
}
static void LauncherLaunch(int row) {
    if (row < 0 || row >= (int)gLResults.size()) return;
    AppEntry& a = gApps[gLResults[row]];
    gAppUses[a.id] = ++a.uses; SaveUses();
    std::wstring target = L"shell:AppsFolder\\" + a.id;
    Log(L"lançador: abrir %s", a.name.c_str());
    ShowWindow(gLauncher, SW_HIDE); gLT0 = -1; KillTimer(gMsgWnd, TIMER_LAUNCHER);
    AllowSetForegroundWindow(ASFW_ANY);
    if (!(gElevated && ShellExecUnelevated(target, L"")))
        ShellExecuteW(nullptr, L"open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
// A lista de aplicações fica guardada; só se volta a ler a cada 10 minutos, com o lançador fechado.
static void LauncherReindex() { if (!gLauncher || !IsWindowVisible(gLauncher)) IndexAppsAsync(); }
static HBITMAP AppIcon(AppEntry& a, int size) {
    if (a.iconTried) return a.icon;
    a.iconTried = true;
    IShellItemImageFactory* f = nullptr;
    std::wstring path = L"shell:AppsFolder\\" + a.id;
    if (SUCCEEDED(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_IShellItemImageFactory, (void**)&f))) {
        SIZE sz{ size, size }; HBITMAP b = nullptr;
        if (SUCCEEDED(f->GetImage(sz, SIIGBF_ICONONLY | SIIGBF_BIGGERSIZEOK, &b))) a.icon = b;
        f->Release();
    }
    return a.icon;
}
static void DrawIconBmp(HDC dc, HBITMAP b, int x, int y, int size) {
    BITMAP bm{}; GetObject(b, sizeof bm, &bm);
    HDC m = CreateCompatibleDC(dc); HGDIOBJ o = SelectObject(m, b);
    BLENDFUNCTION bf{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    if (bm.bmBitsPixel == 32) AlphaBlend(dc, x, y, size, size, m, 0, 0, bm.bmWidth, std::abs(bm.bmHeight), bf);
    else StretchBlt(dc, x, y, size, size, m, 0, 0, bm.bmWidth, std::abs(bm.bmHeight), SRCCOPY);
    SelectObject(m, o); DeleteDC(m);
}
static void LauncherPaint(HWND h) {
    PAINTSTRUCT ps; HDC wdc = BeginPaint(h, &ps);
    RECT rc; GetClientRect(h, &rc);
    HDC dc = CreateCompatibleDC(wdc); HBITMAP bmp = CreateCompatibleBitmap(wdc, W(rc), H(rc)); HGDIOBJ ob = SelectObject(dc, bmp);
    HBRUSH bg = CreateSolidBrush(RGB(0x1c, 0x1c, 0x21)); FillRect(dc, &rc, bg); DeleteObject(bg);
    SetBkMode(dc, TRANSPARENT);
    int pad = LS(16);
    // caixa de pesquisa
    RECT sr{ pad, pad, rc.right - pad, pad + LS(44) };
    HBRUSH sb = CreateSolidBrush(RGB(0x27, 0x27, 0x2e));
    HRGN rr = CreateRoundRectRgn(sr.left, sr.top, sr.right + 1, sr.bottom + 1, LS(10), LS(10)); FillRgn(dc, rr, sb); DeleteObject(rr); DeleteObject(sb);
    // barra de destaque em degradê por baixo da caixa
    COLORREF c1 = ToCR(cfg.c1), c2 = ToCR(cfg.c2);
    TRIVERTEX tv[2] = { { sr.left + LS(10), sr.bottom - LS(2), (COLOR16)(GetRValue(c1) << 8), (COLOR16)(GetGValue(c1) << 8), (COLOR16)(GetBValue(c1) << 8), 0 },
                        { sr.right - LS(10), sr.bottom, (COLOR16)(GetRValue(c2) << 8), (COLOR16)(GetGValue(c2) << 8), (COLOR16)(GetBValue(c2) << 8), 0 } };
    GRADIENT_RECT gr{ 0, 1 }; GradientFill(dc, tv, 2, &gr, 1, GRADIENT_FILL_RECT_H);
    SelectObject(dc, gLFontBig);
    RECT tr{ sr.left + LS(14), sr.top, sr.right - LS(14), sr.bottom - LS(2) };
    if (gLQuery.empty()) { SetTextColor(dc, RGB(0x80, 0x80, 0x8c)); DrawTextW(dc, L"Pesquisar aplicações...", -1, &tr, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX); }
    else { SetTextColor(dc, RGB(0xf0, 0xf0, 0xf4)); DrawTextW(dc, gLQuery.c_str(), -1, &tr, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS); }
    // cursor de texto
    SIZE ext{}; GetTextExtentPoint32W(dc, gLQuery.c_str(), (int)gLQuery.size(), &ext);
    RECT car{ tr.left + (gLQuery.empty() ? 0 : ext.cx) + LS(1), sr.top + LS(11), tr.left + (gLQuery.empty() ? 0 : ext.cx) + LS(3), sr.bottom - LS(13) };
    HBRUSH cb = CreateSolidBrush(c1); FillRect(dc, &car, cb); DeleteObject(cb);
    // resultados
    SelectObject(dc, gLFont);
    int y = sr.bottom + LS(8), isz = LS(26);
    for (int i = 0; i < (int)gLResults.size(); i++) {
        AppEntry& a = gApps[gLResults[i]];
        RECT row{ pad, y, rc.right - pad, y + LS(42) };
        if (i == gLSel || i == gLHover) {
            HBRUSH hb = CreateSolidBrush(i == gLSel ? RGB(0x2e, 0x2e, 0x38) : RGB(0x25, 0x25, 0x2c));
            HRGN r2 = CreateRoundRectRgn(row.left, row.top, row.right + 1, row.bottom + 1, LS(8), LS(8)); FillRgn(dc, r2, hb); DeleteObject(r2); DeleteObject(hb);
            if (i == gLSel) {
                TRIVERTEX v[2] = { { row.left + LS(3), row.top + LS(10), (COLOR16)(GetRValue(c1) << 8), (COLOR16)(GetGValue(c1) << 8), (COLOR16)(GetBValue(c1) << 8), 0 },
                                   { row.left + LS(6), row.bottom - LS(10), (COLOR16)(GetRValue(c2) << 8), (COLOR16)(GetGValue(c2) << 8), (COLOR16)(GetBValue(c2) << 8), 0 } };
                GRADIENT_RECT g2{ 0, 1 }; GradientFill(dc, v, 2, &g2, 1, GRADIENT_FILL_RECT_V);
            }
        }
        if (HBITMAP ic = AppIcon(a, isz)) DrawIconBmp(dc, ic, row.left + LS(14), row.top + (LS(42) - isz) / 2, isz);
        RECT nr{ row.left + LS(14) + isz + LS(12), row.top, row.right - LS(12), row.bottom };
        SetTextColor(dc, i == gLSel ? RGB(0xff, 0xff, 0xff) : RGB(0xd0, 0xd0, 0xd8));
        DrawTextW(dc, a.name.c_str(), -1, &nr, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
        y += LS(42);
    }
    BitBlt(wdc, 0, 0, W(rc), H(rc), dc, 0, 0, SRCCOPY);
    SelectObject(dc, ob); DeleteObject(bmp); DeleteDC(dc);
    EndPaint(h, &ps);
}
static int LauncherRowAt(int y) {
    int top = LS(16 + 44 + 8);
    if (y < top) return -1;
    int r = (y - top) / LS(42);
    return r < (int)gLResults.size() ? r : -1;
}
static void LauncherChanged() { LauncherFilter(); LauncherResize(); }
static LRESULT CALLBACK LauncherProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: LauncherPaint(h); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_ACTIVATE: if (LOWORD(wp) == WA_INACTIVE) LauncherHide(); return 0;
    case WM_KEYDOWN:
        switch (wp) {
        case VK_ESCAPE: LauncherHide(); return 0;
        case VK_RETURN: LauncherLaunch(gLSel); return 0;
        case VK_DOWN: case VK_TAB: if (!gLResults.empty()) gLSel = (gLSel + 1) % (int)gLResults.size(); InvalidateRect(h, nullptr, FALSE); return 0;
        case VK_UP: if (!gLResults.empty()) gLSel = (gLSel + (int)gLResults.size() - 1) % (int)gLResults.size(); InvalidateRect(h, nullptr, FALSE); return 0;
        case VK_BACK:
            if (GetKeyState(VK_CONTROL) & 0x8000) gLQuery.clear();
            else if (!gLQuery.empty()) gLQuery.pop_back();
            LauncherChanged(); return 0;
        case 'V':
            if ((GetKeyState(VK_CONTROL) & 0x8000) && OpenClipboard(h)) {
                if (HANDLE d = GetClipboardData(CF_UNICODETEXT)) { if (auto* t = (const wchar_t*)GlobalLock(d)) { for (const wchar_t* p = t; *p && *p != L'\r' && *p != L'\n'; p++) gLQuery += *p; GlobalUnlock(d); } }
                CloseClipboard(); LauncherChanged();
            }
            return 0;
        }
        break;
    case WM_CHAR:
        if (wp >= 32 && wp != 127) { gLQuery += (wchar_t)wp; LauncherChanged(); }
        return 0;
    case WM_MOUSEMOVE: {
        int r = LauncherRowAt(GET_Y_LPARAM(lp));
        if (r != gLHover) { gLHover = r; InvalidateRect(h, nullptr, FALSE); }
        TRACKMOUSEEVENT tme{ sizeof tme, TME_LEAVE, h, 0 }; TrackMouseEvent(&tme);
        return 0;
    }
    case WM_MOUSELEAVE: gLHover = -1; InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONUP: { int r = LauncherRowAt(GET_Y_LPARAM(lp)); if (r >= 0) LauncherLaunch(r); return 0; }
    }
    return DefWindowProcW(h, msg, wp, lp);
}
static bool LauncherAnimating() { return gLT0 >= 0; }
static void LauncherTick(double now) {
    if (gLT0 < 0 || !gLauncher) return;
    double t = std::min(1.0, (now - gLT0) / 0.11), e = EaseOut(t);
    SetLayeredWindowAttributes(gLauncher, 0, (BYTE)lround(255 * e), LWA_ALPHA);
    if (t >= 1.0) gLT0 = -1;
}
static void ForceForeground(HWND h) {
    INPUT mv = {}; mv.type = INPUT_MOUSE; mv.mi.dwFlags = MOUSEEVENTF_MOVE; SendInput(1, &mv, sizeof(INPUT));
    HWND fg = GetForegroundWindow();
    DWORD fgT = fg ? GetWindowThreadProcessId(fg, nullptr) : 0, me = GetCurrentThreadId();
    bool att = fgT && fgT != me && AttachThreadInput(me, fgT, TRUE);
    SetForegroundWindow(h); SetFocus(h);
    if (att) AttachThreadInput(me, fgT, FALSE);
    if (GetForegroundWindow() != h) { // plano B, como no FocusWindow: Alt (com 0xE8 pelo meio) liberta o bloqueio
        INPUT in[4] = {}; for (auto& i : in) i.type = INPUT_KEYBOARD;
        in[0].ki.wVk = VK_MENU; in[0].ki.dwFlags = KEYEVENTF_EXTENDEDKEY;
        in[1].ki.wVk = 0xE8; in[2].ki.wVk = 0xE8; in[2].ki.dwFlags = KEYEVENTF_KEYUP;
        in[3].ki.wVk = VK_MENU; in[3].ki.dwFlags = KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP;
        SendInput(2, in, sizeof(INPUT)); SetForegroundWindow(h); SetFocus(h); SendInput(2, in + 2, sizeof(INPUT));
    }
}
// O lançador fecha mal deixa de ser a janela ativa: clique fora, Alt+Tab, tecla Win, outro ambiente...
static void LauncherWatch() {
    if (!gLauncher || !IsWindowVisible(gLauncher)) { KillTimer(gMsgWnd, TIMER_LAUNCHER); return; }
    if (GetForegroundWindow() != gLauncher && Now() - gLShown > .2) LauncherHide();
}
static void LauncherToggle() {
    if (gLauncher && IsWindowVisible(gLauncher)) { LauncherHide(); return; }
    if (!gLauncher) {
        WNDCLASSEXW wc{ sizeof wc }; wc.lpfnWndProc = LauncherProc; wc.hInstance = gInst; wc.lpszClassName = L"MosaicoLauncher";
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.style = CS_DROPSHADOW;
        RegisterClassExW(&wc);
        gLauncherWnd = gLauncher = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED, L"MosaicoLauncher", L"Mosaico", WS_POPUP,
                                    0, 0, 100, 100, nullptr, nullptr, gInst, nullptr);
        DWORD round = 2; DwmSetWindowAttribute(gLauncher, DWMWA_WINDOW_CORNER_PREFERENCE_, &round, sizeof round);
        COLORREF bc = ToCR(cfg.c1); DwmSetWindowAttribute(gLauncher, 34 /*DWMWA_BORDER_COLOR*/, &bc, sizeof bc);
        if (gApps.empty() && !gIndexing) IndexApps(); // (normalmente a lista já foi lida ao arrancar)
    }
    Mon* m = FocusMon(); gLDpi = m ? m->dpi : 96;
    if (gLFontBig) DeleteObject(gLFontBig);
    if (gLFont) DeleteObject(gLFont);
    gLFontBig = CreateFontW(-LS(20), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    gLFont = CreateFontW(-LS(15), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    gLQuery.clear(); LauncherFilter();
    int w = LS(640), rows = (int)gLResults.size();
    int hgt = LS(16 + 44 + 16) + (rows ? LS(8) + rows * LS(42) : 0);
    RECT wa = m ? m->work : RECT{ 0, 0, 1920, 1080 };
    int x = (wa.left + wa.right - w) / 2, y = wa.top + H(wa) / 4;
    SetLayeredWindowAttributes(gLauncher, 0, 0, LWA_ALPHA);
    SetWindowPos(gLauncher, HWND_TOPMOST, x, y, w, hgt, SWP_SHOWWINDOW);
    ForceForeground(gLauncher);
    gLT0 = gLShown = Now();
    SetTimer(gMsgWnd, TIMER_LAUNCHER, 60, nullptr);
}

// ---------------------------------------------------------------- ícone
// 4 quadrados arredondados (2x2), só o contorno, com o gradiente da borda; cinzento em pausa
static HICON MakeIcon(int s, bool paused, bool badge, float angle) {
    BITMAPV5HEADER bi{}; bi.bV5Size = sizeof bi; bi.bV5Width = s; bi.bV5Height = -s; bi.bV5Planes = 1; bi.bV5BitCount = 32;
    bi.bV5Compression = BI_BITFIELDS; bi.bV5RedMask = 0xff0000; bi.bV5GreenMask = 0xff00; bi.bV5BlueMask = 0xff; bi.bV5AlphaMask = 0xff000000;
    void* bits; HDC dc = GetDC(nullptr);
    HBITMAP col = CreateDIBSection(dc, (BITMAPINFO*)&bi, DIB_RGB_COLORS, &bits, nullptr, 0); ReleaseDC(nullptr, dc);
    uint32_t* px = (uint32_t*)bits;
    float m = std::max(1.f, roundf(s / 16.f));                 // margem
    float g = std::max(2.f, roundf(s / 8.f));                  // espaço entre quadrados
    float ts = (s - 2 * m - g) / 2;                            // lado de cada quadrado
    float th = std::max(1.5f, s / 11.f);                        // espessura da linha
    float rad = std::max(1.5f, ts * 0.32f);                    // raio dos cantos
    int r1 = (cfg.c1 >> 16) & 255, g1 = (cfg.c1 >> 8) & 255, b1 = cfg.c1 & 255;
    int r2 = (cfg.c2 >> 16) & 255, g2 = (cfg.c2 >> 8) & 255, b2 = cfg.c2 & 255;
    if (paused) { r1 = g1 = b1 = 160; r2 = g2 = b2 = 120; }
    float ca = cosf(angle * 3.14159265f / 180), sa = sinf(angle * 3.14159265f / 180), c0 = s / 2.f;
    float br = s * 0.21f, bx = s - br - .5f, by = br + .5f; // ponto de "versão nova" no canto de cima à direita
    for (int y = 0; y < s; y++) for (int x = 0; x < s; x++) {
        if (badge) {
            float d = sqrtf((x + .5f - bx) * (x + .5f - bx) + (y + .5f - by) * (y + .5f - by));
            float ab = std::min(1.f, std::max(0.f, br + .5f - d));
            if (ab > 0) { px[y * s + x] = ((uint32_t)(ab * 255 + .5f) << 24) | 0xff << 16 | 0x95 << 8 | 0x00; continue; }
            if (d < br + 1.6f) { px[y * s + x] = 0; continue; } // folga transparente à volta do ponto
        }
        // rodar: lê o desenho no ponto rodado à volta do centro
        float qx = x + .5f - c0, qy = y + .5f - c0;
        float fx = c0 + qx * ca + qy * sa, fy = c0 - qx * sa + qy * ca, a = 0;
        for (int i = 0; i < 4; i++) {
            float ox = m + (i & 1) * (ts + g), oy = m + (i >> 1) * (ts + g);
            float hx = ts / 2, cx = ox + hx, cy = oy + hx;
            float co = std::min(1.f, std::max(0.f, .5f - SdRound(fx, fy, cx, cy, hx, hx, rad)));
            float ci = std::min(1.f, std::max(0.f, .5f - SdRound(fx, fy, cx, cy, hx - th, hx - th, std::max(0.f, rad - th))));
            a = std::max(a, co - ci);
        }
        if (a <= 0) { px[y * s + x] = 0; continue; }
        float t = (x + y) / (2.f * (s - 1));
        uint32_t R = (uint32_t)(r1 + (r2 - r1) * t), G = (uint32_t)(g1 + (g2 - g1) * t), B = (uint32_t)(b1 + (b2 - b1) * t);
        px[y * s + x] = ((uint32_t)(a * 255 + .5f) << 24) | R << 16 | G << 8 | B;
    }
    HBITMAP mask = CreateBitmap(s, s, 1, 1, nullptr);
    ICONINFO ii{ TRUE, 0, 0, mask, col }; HICON ic = CreateIconIndirect(&ii);
    DeleteObject(mask); DeleteObject(col); return ic;
}
static void RefreshIcons() { // as cores podem ter mudado
    HICON a = gIcon, b = gIconPaused; int s = GetSystemMetrics(SM_CXSMICON);
    HICON c = gIconBadge;
    gIcon = MakeIcon(s); gIconPaused = MakeIcon(s, true); gIconBadge = MakeIcon(s, false, true); UpdateTray();
    if (c) DestroyIcon(c);
    if (gSettings) { SendMessageW(gSettings, WM_SETICON, ICON_SMALL, (LPARAM)gIcon); SetClassLongPtrW(gSettings, GCLP_HICON, (LONG_PTR)gIcon); }
    if (a) DestroyIcon(a);
    if (b) DestroyIcon(b);
}
static void AddTray() {
    gNid.cbSize = sizeof gNid; gNid.hWnd = gMsgWnd; gNid.uID = 1; gNid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    gNid.uCallbackMessage = WM_APP_TRAY; gNid.hIcon = gIcon; wcscpy_s(gNid.szTip, L"Mosaico");
    Shell_NotifyIconW(NIM_ADD, &gNid);
}
static bool AutostartInstalled() {
    std::wstring out; wchar_t cmd[] = L"schtasks /Query /TN Mosaico";
    STARTUPINFOW si{ sizeof si }; si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE; PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return false;
    WaitForSingleObject(pi.hProcess, 5000); DWORD code = 1; GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread); return code == 0;
}
static int RunHidden(std::wstring cmd) {
    STARTUPINFOW si{ sizeof si }; PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return -1;
    WaitForSingleObject(pi.hProcess, 10000); DWORD code = 1; GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread); return (int)code;
}
static int SetAutostart(bool on) {
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    // A tarefa é criada a partir de um XML porque o "schtasks /Create /SC ONLOGON" não deixa mudar dois valores por
    // omissão que matavam o Mosaico: parar ao fim de 72 horas e parar (ou nem arrancar) com o portátil a bateria.
    // Morto o de administrador, o que se abria a seguir à mão já não o era, e as janelas de programas elevados
    // (PowerShell como administrador) deixavam de ir para o mosaico.
    std::wstring xmlPath = gDir + L"\\tarefa.xml";
    if (on) {
        wchar_t dom[256] = {}, usr[256] = {};
        GetEnvironmentVariableW(L"USERDOMAIN", dom, 256); GetEnvironmentVariableW(L"USERNAME", usr, 256);
        auto esc = [](std::wstring s) { std::wstring o; for (wchar_t c : s) { if (c == L'&') o += L"&amp;"; else if (c == L'<') o += L"&lt;"; else if (c == L'>') o += L"&gt;"; else o += c; } return o; };
        std::wstring who = esc(std::wstring(dom) + L"\\" + usr);
        std::wstring xml =
            L"<?xml version=\"1.0\" encoding=\"UTF-16\"?>\r\n"
            L"<Task version=\"1.2\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">\r\n"
            L"  <Triggers><LogonTrigger><Enabled>true</Enabled><UserId>" + who + L"</UserId><Delay>PT5S</Delay></LogonTrigger></Triggers>\r\n"
            L"  <Principals><Principal id=\"Author\"><UserId>" + who + L"</UserId><LogonType>InteractiveToken</LogonType><RunLevel>HighestAvailable</RunLevel></Principal></Principals>\r\n"
            L"  <Settings>\r\n"
            L"    <MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy>\r\n"
            L"    <DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>\r\n"
            L"    <StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>\r\n"
            L"    <Enabled>true</Enabled>\r\n"
            L"    <ExecutionTimeLimit>PT0S</ExecutionTimeLimit>\r\n"
            L"  </Settings>\r\n"
            L"  <Actions Context=\"Author\"><Exec><Command>" + esc(exe) + L"</Command></Exec></Actions>\r\n"
            L"</Task>\r\n";
        FILE* f = _wfsopen(xmlPath.c_str(), L"wb", _SH_DENYWR);
        if (!f) { Log(L"arranque automático: não consegui escrever %s", xmlPath.c_str()); return -1; }
        fwrite("\xFF\xFE", 1, 2, f); fwrite(xml.data(), sizeof(wchar_t), xml.size(), f); fclose(f);
    }
    std::wstring args = on ? L"/Create /F /TN Mosaico /XML \"" + xmlPath + L"\""
                           : std::wstring(L"/Delete /F /TN Mosaico");
    if (gElevated) return RunHidden(L"schtasks " + args);
    // criar uma tarefa "com privilégios mais elevados" exige administrador: pede o UAC
    SHELLEXECUTEINFOW se{ sizeof se }; se.fMask = SEE_MASK_NOCLOSEPROCESS; se.lpVerb = L"runas"; se.lpFile = L"schtasks.exe";
    se.lpParameters = args.c_str(); se.nShow = SW_HIDE;
    if (!ShellExecuteExW(&se)) { Log(L"arranque automático: UAC recusado"); return -1; }
    DWORD code = 1; if (se.hProcess) { WaitForSingleObject(se.hProcess, 15000); GetExitCodeProcess(se.hProcess, &code); CloseHandle(se.hProcess); }
    Log(L"arranque automático %s: código %u", on ? L"ligado" : L"desligado", code);
    return (int)code;
}
// "Procurar atualizações...": procura em Transferências o mosaico*.cpp mais recente com versão maior
// que a que está a correr e, se houver, corre o atualizar.ps1 da pasta do Mosaico (compila e reinicia).
// Nada vem da Internet: o código chega pelo mesmo caminho de sempre e é compilado aqui.
static std::vector<int> ParseVer(const std::string& v) {
    std::vector<int> r; int cur = 0; bool any = false;
    for (char c : v) { if (c >= '0' && c <= '9') { cur = cur * 10 + (c - '0'); any = true; } else if (c == '.') { r.push_back(cur); cur = 0; } else break; }
    if (any) r.push_back(cur);
    return r;
}
static std::string FileVersion(const std::wstring& path) {
    FILE* f = _wfsopen(path.c_str(), L"rb", _SH_DENYNO); if (!f) return "";
    std::string line, found; char buf[512];
    while (fgets(buf, sizeof buf, f)) {
        const char* k = strstr(buf, "#define VERSION L\"");
        if (k) { k += 18; const char* e = strchr(k, '"'); if (e) found.assign(k, e); break; }
    }
    fclose(f); return found;
}
// O código-fonte publicado no repositório (só texto: quem compila é o próprio PC).
static const wchar_t* UPD_HOST = L"raw.githubusercontent.com";
static const wchar_t* UPD_PATH = L"/bfcavaco/mosaico/main/windows/mosaico.cpp";
static std::wstring RepoCopyPath() {
    wchar_t* la = nullptr; std::wstring d;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &la))) d = la;
    CoTaskMemFree(la);
    d += L"\\Mosaico"; CreateDirectoryW(d.c_str(), nullptr);
    return d + L"\\mosaico-repositorio.cpp";
}
static bool HttpGet(const wchar_t* host, const wchar_t* path, std::string& out) {
    bool ok = false; DWORD status = 0, sz = sizeof status;
    HINTERNET ses = WinHttpOpen(L"Mosaico/" VERSION, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses) ses = WinHttpOpen(L"Mosaico/" VERSION, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses) return false;
    WinHttpSetTimeouts(ses, 10000, 10000, 15000, 30000);
    HINTERNET con = WinHttpConnect(ses, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET req = con ? WinHttpOpenRequest(con, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    if (req && WinHttpSendRequest(req, L"Cache-Control: no-cache\r\n", (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(req, nullptr)
        && WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &sz, WINHTTP_NO_HEADER_INDEX) && status == 200) {
        ok = true; char buf[16384]; DWORD n = 0;
        while (WinHttpReadData(req, buf, sizeof buf, &n) && n) { out.append(buf, n); if (out.size() > 8u << 20) { ok = false; break; } }
    }
    if (req) WinHttpCloseHandle(req);
    if (con) WinHttpCloseHandle(con);
    WinHttpCloseHandle(ses);
    return ok && !out.empty();
}
// Corre numa thread à parte: descarrega o .cpp do repositório e avisa a janela principal.
static DWORD WINAPI UpdFetchThread(LPVOID manual) {
    std::string body; bool ok = HttpGet(UPD_HOST, UPD_PATH, body) && body.find("#define VERSION L\"") != std::string::npos;
    if (ok) {
        std::wstring dst = RepoCopyPath(), tmp = dst + L".tmp";
        FILE* f = _wfsopen(tmp.c_str(), L"wb", _SH_DENYWR);
        ok = f && fwrite(body.data(), 1, body.size(), f) == body.size(); if (f) fclose(f);
        ok = ok && MoveFileExW(tmp.c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING);
    }
    PostMessageW(gMsgWnd, WM_APP_UPDCHECKED, (WPARAM)(manual != nullptr), ok);
    return 0;
}
static std::string gUpdNotified;
static void CheckUpdates(bool manual = true) {
    if (gUpdating || gUpdChecking) return;
    gUpdChecking = true;
    HANDLE t = CreateThread(nullptr, 0, UpdFetchThread, manual ? (LPVOID)1 : nullptr, 0, nullptr);
    if (t) CloseHandle(t); else PostMessageW(gMsgWnd, WM_APP_UPDCHECKED, manual, 0);
}
static void StartUpdate(const std::wstring& best, const std::string& bestVer, bool fromRepo, bool ask);
static void UpdatesChecked(bool manual, bool repoOk) {
    gUpdChecking = false;
    std::string cur8; { char c[32]; WideCharToMultiByte(CP_UTF8, 0, VERSION, -1, c, sizeof c, nullptr, nullptr); cur8 = c; }
    std::wstring best; std::string bestVer; bool fromRepo = false;
    if (repoOk) { std::wstring r = RepoCopyPath(); std::string v = FileVersion(r); if (!v.empty()) { best = r; bestVer = v; fromRepo = true; } }
    Log(L"atualizações: repositório %s (%S)", repoOk ? L"ok" : L"sem ligação", bestVer.c_str());
    // alternativa: um mosaico*.cpp posto à mão nas Transferências
    wchar_t* dl = nullptr; std::wstring dir;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Downloads, 0, nullptr, &dl))) dir = dl;
    CoTaskMemFree(dl);
    WIN32_FIND_DATAW fd; HANDLE fh = FindFirstFileW((dir + L"\\mosaico*.cpp").c_str(), &fd);
    if (fh != INVALID_HANDLE_VALUE) {
        do {
            std::wstring pth = dir + L"\\" + fd.cFileName;
            std::string v = FileVersion(pth); if (v.empty()) continue;
            if (best.empty() || ParseVer(bestVer) < ParseVer(v)) { best = pth; bestVer = v; fromRepo = false; }
        } while (FindNextFileW(fh, &fd));
        FindClose(fh);
    }
    if (best.empty() || !(ParseVer(cur8) < ParseVer(bestVer))) {
        if (!gUpdAvailVer.empty()) { gUpdAvailVer.clear(); UpdateTray(); }
        if (manual) {
            gUpdMsg = repoOk ? L"Tens a versão mais recente." : L"Sem ligação ao repositório. Tenta outra vez daqui a pouco.";
            if (gSettings) PostMessageW(gSettings, WM_APP + 22, 0, 0);
        }
        return;
    }
    bool isNew = gUpdAvailVer != bestVer;
    gUpdAvailVer = bestVer; gUpdAvailPath = best; gUpdAvailRepo = fromRepo; UpdateTray(); // ponto no ícone
    if (gSettings) PostMessageW(gSettings, WM_APP + 22, 0, 0);
    if (!manual) { // verificação automática: instala sozinho só com a opção ligada; senão avisa uma vez por versão
        if (cfg.autoUpdate) { Log(L"atualizações: %S disponível, a instalar sozinho", bestVer.c_str()); StartUpdate(best, bestVer, fromRepo, false); return; }
        (void)isNew;
        if (gUpdNotified == bestVer) return;
        gUpdNotified = bestVer; std::wstring nv(bestVer.begin(), bestVer.end());
        TrayBalloon(L"Mosaico: versão nova", (L"Há a versão " + nv + L" (tens a " + VERSION + L"). Clica aqui para atualizar.").c_str(), NIIF_INFO);
        return;
    }
    // procura manual: o Sobre passa a mostrar o botão Atualizar (é por lá que se atualiza)
    gUpdMsg.clear();
}
static void StartUpdate(const std::wstring& best, const std::string& bestVer, bool fromRepo, bool ask) {
    Log(L"atualizações: nova %S em %s", bestVer.c_str(), best.c_str());
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring ps1 = exe; ps1 = ps1.substr(0, ps1.find_last_of(L"\\/") + 1) + L"atualizar.ps1";
    std::wstring nv(bestVer.begin(), bestVer.end());
    if (GetFileAttributesW(ps1.c_str()) == INVALID_FILE_ATTRIBUTES) {
        gUpdMsg = L"Não encontrei o atualizar.ps1 em " + ps1;
        TrayBalloon(L"Mosaico", gUpdMsg.c_str(), NIIF_WARNING);
        if (gSettings) PostMessageW(gSettings, WM_APP + 22, 0, 0);
        return;
    }
    (void)ask; // já não pergunta: quem chama é sempre um clique em "Atualizar" ou a opção automática
    SaveSession(); // a atualização reinicia o Mosaico: cada janela volta para a sua área
    std::wstring args = L"-NoProfile -ExecutionPolicy Bypass -File \"" + ps1 + L"\" -Fonte \"" + best + L"\"";
    Log(L"atualizações: a correr %s %s", ps1.c_str(), args.c_str());
    SHELLEXECUTEINFOW se{}; se.cbSize = sizeof se; se.fMask = SEE_MASK_NOCLOSEPROCESS; se.lpVerb = L"open";
    se.lpFile = L"powershell.exe"; se.lpParameters = args.c_str(); se.nShow = SW_SHOWMINNOACTIVE;
    if (!ShellExecuteExW(&se)) {
        gUpdMsg = L"Não consegui arrancar o atualizar.ps1.";
        TrayBalloon(L"Mosaico", gUpdMsg.c_str(), NIIF_WARNING);
        if (gSettings) PostMessageW(gSettings, WM_APP + 22, 0, 0);
        return;
    }
    gUpdProc = se.hProcess; gUpdVer = nv; gUpdating = true; gUpdPulse = 0; UpdateTray();
    TrayBalloon(L"Mosaico", (L"A compilar a versão " + nv + L"... O Mosaico reinicia sozinho quando acabar.").c_str(), NIIF_INFO);
    SetTimer(gMsgWnd, TIMER_UPDATE, 30, nullptr);
}
static DWORD gTrayMenuClosed; // quando o menu do ícone fechou (para não reabrir com o clique que o fechou)
static bool CursorOnTrayIcon() {
    NOTIFYICONIDENTIFIER id{ sizeof id }; id.hWnd = gNid.hWnd; id.uID = gNid.uID;
    RECT r; POINT p; return SUCCEEDED(Shell_NotifyIconGetRect(&id, &r)) && GetCursorPos(&p) && PtInRect(&r, p);
}
static void TrayMenu(bool leftClick = false) {
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING | MF_GRAYED, 0, gPaused ? L"Mosaico " VERSION L" (em pausa)" : L"Mosaico " VERSION);
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    if (!gUpdAvailVer.empty() && !gUpdating) {
        std::wstring nv(gUpdAvailVer.begin(), gUpdAvailVer.end());
        AppendMenuW(m, MF_STRING, 12, (L"Atualizar para a versão " + nv + L"...").c_str());
        AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    }
    AppendMenuW(m, MF_STRING | MF_DEFAULT, 10, L"Configurações...");
    AppendMenuW(m, MF_STRING, 1, gPaused ? L"Retomar\tWin+Shift+Espaço" : L"Pausar\tWin+Shift+Espaço");
    AppendMenuW(m, MF_STRING, 2, L"Reorganizar todas as janelas");
    AppendMenuW(m, MF_STRING, 3, L"Abrir configuração");
    AppendMenuW(m, MF_STRING, 4, L"Recarregar configuração");
    AppendMenuW(m, MF_STRING | (AutostartInstalled() ? MF_CHECKED : 0), 5, L"Iniciar com o Windows (como administrador)");
    AppendMenuW(m, MF_STRING, 6, L"Abrir registo (log)");
    AppendMenuW(m, MF_STRING, 11, L"Procurar atualizações...");
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, 9, L"Sair");
    POINT p; GetCursorPos(&p); SetForegroundWindow(gMsgWnd);
    MenuTheme();
    DWORD t0 = GetTickCount();
    int c = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, gMsgWnd, nullptr);
    DestroyMenu(m);
    gTrayMenuClosed = GetTickCount();
    // o menu abre logo ao primeiro clique; um segundo clique rápido no ícone fecha-o e abre as Configurações
    if (!c && leftClick && gTrayMenuClosed - t0 < GetDoubleClickTime() && CursorOnTrayIcon()) c = 10;
    switch (c) {
    case 10: OpenSettings(); break;
    case 11: gUpdMsg = L"A procurar no repositório..."; OpenSettingsAt(3); CheckUpdates(true); break;
    case 12: if (!gUpdAvailVer.empty()) StartUpdate(gUpdAvailPath, gUpdAvailVer, gUpdAvailRepo, false); break;
    case 1: SetPaused(!gPaused); break;
    case 2: Relayout(); break;
    case 3: ShellExecuteW(nullptr, L"open", L"notepad.exe", gIni.c_str(), nullptr, SW_SHOWNORMAL); break;
    case 4: ReloadConfig(); RefreshIcons(); gBCur = RECT{}; LayoutAll(true); BorderSetTarget(Focused()); break;
    case 5: SetAutostart(!AutostartInstalled()); break;
    case 6: ShellExecuteW(nullptr, L"open", L"notepad.exe", gLog.c_str(), nullptr, SW_SHOWNORMAL); break;
    case 9: PostQuitMessage(0); break;
    }
}

// ---------------------------------------------------------------- foco segue o rato
// Verifica o ponteiro 25x por segundo. Só muda o foco quando o rato se MEXEU e parou ~80 ms sobre
// outra janela (assim, janelas a animar por baixo de um rato parado não roubam o foco), sem botões
// premidos, sem menus abertos e só se a janela com foco for uma janela normal (não o menu Iniciar,
// Alt+Tab, etc.).
static void HoverTick() {
    if (!cfg.focusFollowsMouse || gPaused || gDragging) return;
    POINT p; if (!GetCursorPos(&p)) return;
    bool moved = p.x != gHoverPt.x || p.y != gHoverPt.y; gHoverPt = p;
    if (moved) gHoverMoved = true;
    if (GetAsyncKeyState(VK_LBUTTON) & 0x8000 || GetAsyncKeyState(VK_RBUTTON) & 0x8000 || GetAsyncKeyState(VK_MBUTTON) & 0x8000) { gHoverCand = nullptr; return; }
    if (FindWindowW(L"#32768", nullptr)) { gHoverCand = nullptr; return; } // menu aberto
    HWND under = WindowFromPoint(p); under = under ? GetAncestor(under, GA_ROOT) : nullptr;
    HWND fg = GetForegroundWindow(); fg = fg ? GetAncestor(fg, GA_ROOT) : nullptr;
    if (gHoverIgnore) {
        if (under == gHoverIgnore) { gHoverCand = nullptr; return; }
        if (under != fg || p.x != gWarpPt.x || p.y != gWarpPt.y) gHoverIgnore = nullptr; // saiu de lá a sério
    }
    if (under == fg) { gHoverCand = nullptr; gHoverMoved = false; return; } // já tem o foco: esquece movimentos antigos
    // Rato num monitor sem janelas (só o ambiente de trabalho): o foco passa para o ambiente de trabalho desse
    // monitor, para o teclado deixar de ir para a janela do monitor de onde o rato veio
    {
        std::wstring uc = under ? ClassOf(under) : L"";
        HWND shell = GetShellWindow();
        bool desk = !under || under == shell || uc == L"Progman" || uc == L"WorkerW";
        if (desk) {
            Mon* mm = MonOfPoint(p); Mon* fm = fg ? MonOfWindow(fg) : nullptr;
            bool fgIsDesk = fg && (fg == shell || ClassOf(fg) == L"Progman" || ClassOf(fg) == L"WorkerW");
            if (!shell || fgIsDesk || !mm || (fm == mm && fg && Eligible(fg))) { gHoverCand = nullptr; return; }
            if (gHoverCand != shell) { gHoverCand = shell; gHoverSince = Now(); return; }
            if (!gHoverMoved || Now() - gHoverSince < 0.08) return;
            gHoverMoved = false; gHoverCand = nullptr;
            Log(L"foco segue o rato: ambiente de trabalho do monitor %s", mm->name.c_str());
            FocusWindow(shell, false);
            return;
        }
    }
    if (!under || IsOwn(under) || !Eligible(under) || Cloaked(under)) { gHoverCand = nullptr; return; }
    if (!IsWindowEnabled(under)) { gHoverCand = nullptr; return; } // tem um diálogo a pedir atenção: o foco fica no diálogo
    if (fg && !Eligible(fg)) { gHoverCand = nullptr; return; }
    if (fg && GetWindow(fg, GW_OWNER)) { gHoverCand = nullptr; return; } // diálogo aberto: não lhe tira o foco
    if (under != gHoverCand) { gHoverCand = under; gHoverSince = Now(); return; }
    if (!gHoverMoved || Now() - gHoverSince < 0.08) return;
    gHoverMoved = false; gHoverCand = nullptr;
    FocusWindow(under, false);
}

// ---------------------------------------------------------------- janela de mensagens
static LRESULT CALLBACK MsgProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == gTaskbarCreated && gTaskbarCreated) { AddTray(); return 0; }
    switch (msg) {
    case WM_APP_ACTION: Log(L"tecla acao %d (atraso %d ms)", (int)wp, (int)(GetTickCount() - (DWORD)lp)); DoAction((Action)wp); return 0;
    case WM_APP_QUIT: PostQuitMessage(0); return 0;
    case WM_APP_SETTINGS: OpenSettings(); return 0;
    case WM_APP_INDEXED: { // a lista de aplicações acabou de ser lida em segundo plano
        auto* v = (std::vector<AppEntry>*)lp; gIndexing = false;
        ApplyApps(std::move(*v), (double)wp); delete v;
        if (gLauncher && IsWindowVisible(gLauncher)) { LauncherFilter(); LauncherResize(); }
        SetTimer(h, TIMER_ICONWARM, 40, nullptr); // e os ícones das mais usadas, um de cada vez
        return 0;
    }
    case WM_APP_TRAY:
        // clique esquerdo: menu logo (o duplo clique, que abre as Configurações, é tratado pelo próprio menu);
        // os cliques que chegam logo a seguir ao menu fechar são os que o fecharam: não o reabrem
        if (LOWORD(lp) == WM_LBUTTONUP || LOWORD(lp) == WM_LBUTTONDBLCLK) { if (GetTickCount() - gTrayMenuClosed > 250) TrayMenu(true); }
        else if (LOWORD(lp) == WM_RBUTTONUP || LOWORD(lp) == WM_CONTEXTMENU) TrayMenu();
        else if (LOWORD(lp) == NIN_BALLOONUSERCLICK && !gUpdNotified.empty() && !gUpdating) OpenSettingsAt(3); // clicou no aviso de versão nova: o Sobre tem o botão Atualizar
        return 0;
    case WM_TIMER:
        if (wp == TIMER_REAPPLY1 || wp == TIMER_REAPPLY2) { KillTimer(h, wp); if (!gDragging) LayoutAll(true); }
        else if (wp == TIMER_FIT) { KillTimer(h, wp); if (!gDragging) FitCheck(); }
        else if (wp == TIMER_CLOSEWATCH) CloseWatchTick();
        else if (wp == TIMER_ICONWARM) { // ícones do que o Ctrl+Espaço mostra logo ao abrir (as mais usadas)
            std::vector<int> top; for (int i = 0; i < (int)gApps.size(); i++) if (gApps[i].uses > 0 && !gApps[i].iconTried) top.push_back(i);
            std::sort(top.begin(), top.end(), [](int a, int b) { return gApps[a].uses > gApps[b].uses; });
            if (top.empty() || (gLauncher && IsWindowVisible(gLauncher))) { KillTimer(h, wp); return 0; }
            int used = 0; for (auto& a : gApps) if (a.uses > 0 && a.iconTried) used++;
            if (used >= kLRows) { KillTimer(h, wp); return 0; }
            AppIcon(gApps[top[0]], MulDiv(26, GetDpiForSystem(), 96));
        }
        else if (wp == TIMER_FGRETRY) {
            KillTimer(h, wp);
            HWND fg = GetForegroundWindow(); fg = fg ? GetAncestor(fg, GA_ROOT) : nullptr;
            if (fg && !IsOwn(fg) && (fg != gBTarget || !gBVisible) && BorderWanted(fg)) { Log(L"foco confirmado em %p", fg); OnForeground(fg); }
        }
        else if (wp == TIMER_RECONCILE) { KillTimer(h, wp); Reconcile(); }
        else if (wp == TIMER_SAFETY) { if (!gDragging) Reconcile(); }
        else if (wp == TIMER_HOVER) { HoverTick(); if (!gPaused && !gDragging) BorderFollow(); } // rede de segurança: janelas cujo movimento não gera eventos (consolas)
        else if (wp == TIMER_LAUNCHER) LauncherWatch();
        else if (wp == TIMER_REINDEX) LauncherReindex();
        else if (wp == TIMER_DESKSTEP) { KillTimer(h, wp); DeskStep(); }
        else if (wp == TIMER_DESKFOCUS) { KillTimer(h, wp); if (!gPaused) FocusAfterDeskSwitch(); }
        else if (wp == TIMER_KBHOOK) RehookKeyboard(false);
        else if (wp == TIMER_OSD) OsdTick();
        else if (wp == TIMER_DISPLAY) { KillTimer(h, wp); PostMessageW(h, WM_APP_DISPLAY_SETTLED, 0, 0); }
        else if (wp == TIMER_TRAYCLICK) { KillTimer(h, wp); TrayMenu(); }
        else if (wp == TIMER_UPDATE) UpdateTick();
        else if (wp == TIMER_UPDCHECK) { SetTimer(h, TIMER_UPDCHECK, 6 * 3600 * 1000, nullptr); CheckUpdates(false); } // 1 min após arrancar, depois de 6 em 6 h
        else if (wp == TIMER_REVEAL) { KillTimer(h, wp); CheckRevealed(); }
        return 0;
    case WM_DISPLAYCHANGE: case WM_DPICHANGED:
        // no RDP os monitores desaparecem e voltam num segundo: espera que assentem antes de mexer nas janelas
        gFitQuietUntil = Now() + 4.5; // até assentarem (1,5 s) e as janelas se arrumarem, não aprender tamanhos mínimos
        SetTimer(h, TIMER_DISPLAY, 1500, nullptr); return 0;
    case WM_APP_UPDCHECKED: UpdatesChecked(wp != 0, lp != 0); return 0;
    case WM_APP_DISPLAY_SETTLED:
        RehookKeyboard(true);
        RefreshMonitors(); LayoutAll(false); gBCur = RECT{}; BorderSetTarget(Focused()); return 0;
    case WM_SETTINGCHANGE:
        if (wp == SPI_SETWORKAREA) { RefreshMonitors(); LayoutAll(true); }
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static bool IsElevated() {
    HANDLE t; TOKEN_ELEVATION e{}; DWORD n;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) return false;
    bool r = GetTokenInformation(t, TokenElevation, &e, sizeof e, &n) && e.TokenIsElevated;
    CloseHandle(t); return r;
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR cmd, int) {
    gInst = inst;
    std::wstring args = cmd ? cmd : L"";
    wchar_t* ad = nullptr; SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &ad);
    gDir = std::wstring(ad) + L"\\Mosaico"; CoTaskMemFree(ad);
    CreateDirectoryW(gDir.c_str(), nullptr);
    gIni = gDir + L"\\mosaico.ini"; gLog = gDir + L"\\mosaico.log";

    if (args.find(L"--sair") != std::wstring::npos) {
        HWND o = FindWindowW(L"MosaicoMsg", nullptr); if (o) PostMessageW(o, WM_APP_QUIT, 0, 0); return 0;
    }
    if (args.find(L"--instalar") != std::wstring::npos) return SetAutostart(true);
    if (args.find(L"--desinstalar") != std::wstring::npos) return SetAutostart(false);

    bool tookOver = false;
    HANDLE mtx = CreateMutexW(nullptr, TRUE, L"Local\\MosaicoWM");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND o = FindWindowW(L"MosaicoMsg", nullptr);
        // O que já corre não é administrador e este é (ex.: o Windows reabriu o Mosaico ao iniciar sessão antes
        // da tarefa agendada): sem administrador não consegue mexer nas janelas de programas elevados, que ficam
        // a flutuar. O que já corre sai e fica este.
        bool oldElevated = true; // na dúvida, não substituir
        if (o && IsElevated()) {
            DWORD pid = 0; GetWindowThreadProcessId(o, &pid);
            HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid), t = nullptr;
            if (p && OpenProcessToken(p, TOKEN_QUERY, &t)) {
                TOKEN_ELEVATION e{}; DWORD n = 0;
                if (GetTokenInformation(t, TokenElevation, &e, sizeof e, &n)) oldElevated = e.TokenIsElevated != 0;
                CloseHandle(t);
            }
            if (p) CloseHandle(p);
        }
        if (o && !oldElevated) {
            PostMessageW(o, WM_APP_QUIT, 0, 0);
            DWORD w = WaitForSingleObject(mtx, 10000); // fica nosso quando o outro termina
            if (w != WAIT_OBJECT_0 && w != WAIT_ABANDONED) return 0;
            tookOver = true;
        } else {
            // abrir o Mosaico outra vez abre as Configurações do que já está a correr
            if (o) { AllowSetForegroundWindow(ASFW_ANY); PostMessageW(o, WM_APP_SETTINGS, 0, 0); }
            return 0;
        }
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    QueryPerformanceFrequency(&gFreq);
    gLogF = _wfsopen(gLog.c_str(), L"w, ccs=UTF-8", _SH_DENYNO); // partilhado: pode ler-se enquanto corre
    LoadConfig();
    gElevated = IsElevated();
    Log(L"Mosaico %s a iniciar (administrador: %d)", VERSION, (int)gElevated);
    if (tookOver) Log(L"substituiu um Mosaico que corria sem administrador");
    // Tarefas criadas por versões antigas têm o limite de 72 horas e a paragem a bateria: refaz a tarefa (à parte,
    // o schtasks demora). Só como administrador, que é quando não precisa de pedir o UAC.
    if (gElevated) {
        HANDLE th = CreateThread(nullptr, 0, [](LPVOID) -> DWORD {
            if (AutostartInstalled()) Log(L"arranque automático: tarefa refeita sem limite de tempo (código %d)", SetAutostart(true));
            return 0; }, nullptr, 0, nullptr);
        if (th) CloseHandle(th);
    }
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    CoCreateInstance(CLSID_VirtualDesktopManager, nullptr, CLSCTX_ALL, IID_IVirtualDesktopManager, (void**)&gVdm);

    WNDCLASSEXW wc{ sizeof wc }; wc.lpfnWndProc = MsgProc; wc.hInstance = inst; wc.lpszClassName = L"MosaicoMsg";
    RegisterClassExW(&wc);
    gMsgWnd = CreateWindowExW(0, L"MosaicoMsg", APP_NAME, 0, 0, 0, 0, 0, nullptr, nullptr, inst, nullptr);
    // como administrador, deixa chegar o --sair e o --configuracoes vindos de um processo sem administrador
    ChangeWindowMessageFilterEx(gMsgWnd, WM_APP_QUIT, MSGFLT_ALLOW, nullptr);
    ChangeWindowMessageFilterEx(gMsgWnd, WM_APP_SETTINGS, MSGFLT_ALLOW, nullptr);
    WNDCLASSEXW bc{ sizeof bc }; bc.lpfnWndProc = DefWindowProcW; bc.hInstance = inst; bc.lpszClassName = L"MosaicoBorder";
    RegisterClassExW(&bc);
    gBorder = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"MosaicoBorder", L"",
                              WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, inst, nullptr);
    // a borda não deve aparecer em capturas de Alt+Tab nem animar ao mostrar
    BOOL t = TRUE; DwmSetWindowAttribute(gBorder, DWMWA_TRANSITIONS_FORCEDISABLED, &t, sizeof t);
    DwmSetWindowAttribute(gBorder, DWMWA_EXCLUDED_FROM_PEEK, &t, sizeof t);

    gIcon = MakeIcon(GetSystemMetrics(SM_CXSMICON)); gIconPaused = MakeIcon(GetSystemMetrics(SM_CXSMICON), true);
    gIconBadge = MakeIcon(GetSystemMetrics(SM_CXSMICON), false, true);
    gTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    AddTray();
    LoadUses(); IndexAppsAsync(); // lista do lançador (Ctrl+Espaço) lida já em segundo plano

    RefreshMonitors();
    if (HWND fg = GetForegroundWindow()) SetForegroundDesk(fg);
    StartKbThread();
    DWORD fl = WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS;
    gEvHook1 = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, WinEvt, 0, 0, fl);
    gEvHook2 = SetWinEventHook(EVENT_SYSTEM_MOVESIZESTART, EVENT_SYSTEM_MINIMIZEEND, nullptr, WinEvt, 0, 0, fl);
    gEvHook3 = SetWinEventHook(EVENT_OBJECT_DESTROY, EVENT_OBJECT_HIDE, nullptr, WinEvt, 0, 0, fl);
    HWINEVENTHOOK hc = SetWinEventHook(EVENT_OBJECT_CLOAKED, EVENT_OBJECT_UNCLOAKED, nullptr, WinEvt, 0, 0, fl);
    LoadSession();
    RecoverHidden();
    SetUnhandledExceptionFilter(CrashFilter);
    Reconcile();
    if (!gSess.empty()) { RestoreSessionOrder(); ApplyAreas(); LayoutAll(false); }
    OnForeground(GetForegroundWindow());
    SetTimer(gMsgWnd, TIMER_SAFETY, 2000, nullptr);
    SetTimer(gMsgWnd, TIMER_REINDEX, 10 * 60 * 1000, nullptr);
    if (args.find(L"--configuracoes") != std::wstring::npos) OpenSettings();
    SetTimer(gMsgWnd, TIMER_HOVER, 40, nullptr);
    SetTimer(gMsgWnd, TIMER_KBHOOK, 30 * 1000, nullptr);
    SetTimer(gMsgWnd, TIMER_UPDCHECK, 60 * 1000, nullptr);

    // Ciclo principal. Os eventos de janelas (WinEvents) e o hook de teclado chegam como mensagens
    // "enviadas", que são tratadas dentro da espera sem a fazer regressar; por isso espera-se com
    // MsgWaitForMultipleObjectsEx e volta-se sempre a ver se há animação a correr.
    // A animar, cada imagem é marcada por um temporizador de alta resolução à frequência do ecrã
    // (nunca se bloqueia à espera do compositor, para o teclado não sofrer atrasos).
    HANDLE frameTimer = CreateWaitableTimerExW(nullptr, nullptr, 0x00000002 /*HIGH_RESOLUTION*/, TIMER_ALL_ACCESS);
    if (!frameTimer) frameTimer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    int hz = 60;
    { DEVMODEW dm{}; dm.dmSize = sizeof dm;
      if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency > 1) hz = (int)dm.dmDisplayFrequency; }
    hz = std::min(240, std::max(30, hz));
    Log(L"frequência das animações: %d Hz", hz);
    LONGLONG period = 10000000LL / hz; // em unidades de 100 ns
    MSG msg; bool quit = false; double nextFrame = 0;
    while (!quit) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) { quit = true; break; }
            if (gSettings && IsDialogMessageW(gSettings, &msg)) continue;
            TranslateMessage(&msg); DispatchMessageW(&msg);
        }
        if (quit) break;
        if (Animating()) {
            double n = Now();
            if (n >= nextFrame) {
                AnimTick(n); BorderTick(n); LauncherTick(n);
                nextFrame = std::max(nextFrame + 1.0 / hz, n + 0.5 / hz);
            }
            LARGE_INTEGER due; due.QuadPart = -(LONGLONG)std::max(1000.0, (nextFrame - Now()) * 1e7);
            (void)period;
            SetWaitableTimer(frameTimer, &due, 0, nullptr, nullptr, FALSE);
            MsgWaitForMultipleObjectsEx(1, &frameTimer, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        } else {
            nextFrame = 0;
            MsgWaitForMultipleObjectsEx(0, nullptr, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        }
    }
    SaveSession(); // antes de mostrar as janelas das outras áreas: ao voltar, cada uma volta para a sua
    UnhideAll();
    Shell_NotifyIconW(NIM_DELETE, &gNid);
    if (gKbThreadId) PostThreadMessageW(gKbThreadId, WM_QUIT, 0, 0);
    UnhookWinEvent(gEvHook1); UnhookWinEvent(gEvHook2); UnhookWinEvent(gEvHook3); UnhookWinEvent(hc);
    if (gLocHook) UnhookWinEvent(gLocHook);
    Log(L"Mosaico terminado");
    if (gLogF) fclose(gLogF);
    ReleaseMutex(mtx);
    return 0;
}
