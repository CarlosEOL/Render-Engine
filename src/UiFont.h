#pragma once
#include <windows.h>

namespace Gdiplus { class Font; }

namespace UiFont {
// Call before resource dialogs are created so Windows can measure dialog units.
void Register();
HFONT Native(int height,int weight=FW_NORMAL,DWORD quality=CLEARTYPE_QUALITY);
bool DrawingReady();
Gdiplus::Font Face(float pixels,bool bold=false);
}
