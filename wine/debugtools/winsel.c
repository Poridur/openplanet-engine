/* winsel.exe <hwnd-hex> <ctrl-id> <item-hex>: select a tree view item (debug aid) */
#include <windows.h>
#include <commctrl.h>
#include <stdlib.h>
int main(int argc, char **argv) {
    HWND t = GetDlgItem((HWND)strtoul(argv[1], NULL, 16), atoi(argv[2]));
    return !SendMessageA(t, TVM_SELECTITEM, TVGN_CARET, (LPARAM)strtoul(argv[3], NULL, 16));
}
