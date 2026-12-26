#pragma once
#include <windows.h>

// Each control paints its full client area. Commit only the finished image, with
// the destination DC retaining its clip region (notably for the pen and HDR).
template<class Draw>
inline void paintBuffered(HDC target,const RECT &area,Draw draw,COLORREF glass=CLR_INVALID) {
    const int width=area.right-area.left, height=area.bottom-area.top;
    if (width<=0 || height<=0) return;
    HDC buffer=CreateCompatibleDC(target);
    // GDI normally leaves alpha undefined. On an extended DWM frame this
    // makes even solid fills additive, especially over a bright desktop.
    void *bits=nullptr;
    HBITMAP image=nullptr;
    if (buffer && glass!=CLR_INVALID) {
        BITMAPINFO info{};
        info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth=width;
        info.bmiHeader.biHeight=-height;
        info.bmiHeader.biPlanes=1;
        info.bmiHeader.biBitCount=32;
        info.bmiHeader.biCompression=BI_RGB;
        image=CreateDIBSection(target,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    } else if (buffer) image=CreateCompatibleBitmap(target,width,height);
    HGDIOBJ original=image ? SelectObject(buffer,image) : nullptr;
    if (original && original!=HGDI_ERROR) {
        SetViewportOrgEx(buffer,-area.left,-area.top,nullptr);
        draw(buffer);
        if (bits) {
            GdiFlush();
            // Let 35% of the Windows acrylic show through the background.
            // Text, tiles, switches and the footer stay fully opaque.
            constexpr DWORD alpha=(255*65+50)/100;
            const DWORD rgb=RGB(GetBValue(glass),GetGValue(glass),GetRValue(glass));
            auto premultiply=[](DWORD c){return (c*alpha+127)/255;};
            const DWORD tint=(alpha<<24) | RGB(premultiply(GetBValue(glass)),
                premultiply(GetGValue(glass)),premultiply(GetRValue(glass)));
            auto pixel=static_cast<DWORD*>(bits);
            for (auto end=pixel+size_t(width)*height;pixel!=end;++pixel)
                *pixel=(*pixel&0xFFFFFF)==rgb ? tint : *pixel|0xFF000000;
        }
        BitBlt(target,area.left,area.top,width,height,buffer,area.left,area.top,SRCCOPY);
        SelectObject(buffer,original);
    } else draw(target);
    if (image) DeleteObject(image);
    if (buffer) DeleteDC(buffer);
}
