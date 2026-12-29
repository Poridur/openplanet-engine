/* Tiny screenshot tool to run inside Wine (debug aid) */
#include <windows.h>
#include <stdio.h>
int main(int argc, char **argv) {
    /* winshot.exe out.bmp ["Window title"]: with a title, render that window via PrintWindow */
    HWND win = argc > 2 ? FindWindowA(NULL, argv[2]) : NULL;
    RECT r = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    if (win) GetWindowRect(win, &r);
    int w = r.right - r.left, h = r.bottom - r.top;
    HDC scr = GetDC(NULL), mem = CreateCompatibleDC(scr);
    HBITMAP bmp = CreateCompatibleBitmap(scr, w, h);
    SelectObject(mem, bmp);
    if (win) PrintWindow(win, mem, 0);
    else BitBlt(mem, 0, 0, w, h, scr, 0, 0, SRCCOPY);
    BITMAPINFOHEADER bi = {sizeof(bi), w, h, 1, 24, BI_RGB};
    int stride = (w * 3 + 3) & ~3, size = stride * h;
    char *px = malloc(size);
    GetDIBits(mem, bmp, 0, h, px, (BITMAPINFO *)&bi, DIB_RGB_COLORS);
    BITMAPFILEHEADER bf = {0x4D42, sizeof(bf) + sizeof(bi) + size, 0, 0, sizeof(bf) + sizeof(bi)};
    FILE *f = fopen(argc > 1 ? argv[1] : "shot.bmp", "wb");
    fwrite(&bf, sizeof(bf), 1, f); fwrite(&bi, sizeof(bi), 1, f); fwrite(px, size, 1, f); fclose(f);
    printf("%dx%d\n", w, h);
    return 0;
}
