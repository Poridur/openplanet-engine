/* winkey.exe <hwnd-hex> <ctrl-id> <vk>: send a key press to a dialog control (debug aid) */
#include <windows.h>
#include <stdlib.h>
int main(int argc, char **argv) {
    HWND c = GetDlgItem((HWND)strtoul(argv[1], NULL, 16), atoi(argv[2]));
    UINT vk = strtoul(argv[3], NULL, 0);
    SendMessageA(c, WM_KEYDOWN, vk, 1); SendMessageA(c, WM_KEYUP, vk, 0xC0000001);
    return 0;
}
