/* wintree.exe <hwnd-hex> <ctrl-id>: print tree view items (debug aid) */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
static void walk(HWND t, HTREEITEM it, int d) {
    for (; it; it = TreeView_GetNextSibling(t, it)) {
        char buf[256]; TVITEMA tv = {TVIF_TEXT, it}; tv.pszText = buf; tv.cchTextMax = 256;
        SendMessageA(t, TVM_GETITEMA, 0, (LPARAM)&tv);
        printf("%*s%p %s\n", d * 2, "", it, buf);
        walk(t, TreeView_GetChild(t, it), d + 1);
    }
}
int main(int argc, char **argv) {
    HWND t = GetDlgItem((HWND)strtoul(argv[1], NULL, 16), atoi(argv[2]));
    walk(t, TreeView_GetRoot(t), 0);
    HTREEITEM sel = TreeView_GetSelection(t); printf("selected %p\n", sel);
    return 0;
}
