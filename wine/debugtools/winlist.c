/* winlist.exe: list visible top-level windows and their child control texts (debug aid under Wine) */
#include <windows.h>
#include <stdio.h>
static BOOL CALLBACK child(HWND h, LPARAM l) {
    char t[512], c[128]; GetWindowTextA(h, t, 512); GetClassNameA(h, c, 128);
    if (IsWindowVisible(h)) printf("    <%s> id=%d [%s]\n", c, GetDlgCtrlID(h), t);
    return TRUE;
}
static BOOL CALLBACK top(HWND h, LPARAM l) {
    char t[256], c[256]; RECT r;
    if (!IsWindowVisible(h)) return TRUE;
    GetWindowTextA(h, t, 256); GetClassNameA(h, c, 256); GetWindowRect(h, &r);
    printf("%p [%s] <%s> %ldx%ld\n", h, t, c, r.right - r.left, r.bottom - r.top);
    EnumChildWindows(h, child, 0);
    return TRUE;
}
int main() { EnumWindows(top, 0); return 0; }
