#include "render_options.h"
#include <windows.h>

RenderOptions RenderOptions::load() {
    // QSettings NativeFormat stores integers as DWORDs. The SDL player
    // reads these same per-user settings without depending on Qt.
    auto read=[](const wchar_t* key,DWORD maximum) {
        DWORD value=0,size=sizeof(value);
        auto status=RegGetValueW(HKEY_CURRENT_USER,LR"(Software\Lilypad\Lilypad Studio\Rendering)",
                                 key,RRF_RT_REG_DWORD,nullptr,&value,&size);
        return status==ERROR_SUCCESS && value<=maximum?int(value):0;
    };
    return {read(L"AmbientOcclusion",3),read(L"FacetedLighting",2),
            read(L"DirectionalShadows",2),read(L"TextureDetail",2),read(L"ModelInterpolation",2)};
}
