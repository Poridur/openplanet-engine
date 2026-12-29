/* winclick.exe <hwnd-hex> <ctrl-id>: click a dialog button (debug aid under Wine) */
#include <windows.h>
#include <stdlib.h>
int main(int argc, char **argv) {
    HWND dlg = (HWND)strtoul(argv[1], NULL, 16);
    PostMessageA(dlg, WM_COMMAND, MAKEWPARAM(atoi(argv[2]), BN_CLICKED), (LPARAM)GetDlgItem(dlg, atoi(argv[2])));
    return 0;
}
