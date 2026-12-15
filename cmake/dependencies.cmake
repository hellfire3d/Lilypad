find_package(OpenGL REQUIRED)
find_package(SDL2 CONFIG REQUIRED)

include(FetchContent)
FetchContent_Declare(lua
    URL https://www.lua.org/ftp/lua-5.1.5.tar.gz
    URL_HASH SHA256=2640fc56a795f29d28ef15e13c34a47e223960b0240e8cb0a82d9b0738695333)
FetchContent_MakeAvailable(lua)
file(GLOB lua_src "${lua_SOURCE_DIR}/src/*.c")
list(FILTER lua_src EXCLUDE REGEX "/(lua|luac|print)\\.c$")
add_library(lua51 STATIC ${lua_src})
target_include_directories(lua51 PUBLIC "${lua_SOURCE_DIR}/src")

set(stb "${CMAKE_BINARY_DIR}/_deps/stb")
file(MAKE_DIRECTORY "${stb}")
if(NOT EXISTS "${stb}/stb_image.h")
    file(DOWNLOAD
        "https://raw.githubusercontent.com/nothings/stb/21866938dc8288aec83f31bb02e655a0d3847cd7/stb_image.h"
        "${stb}/stb_image.h"
        EXPECTED_HASH SHA256=dfc2aadda6295f67f677587773f25e5bf8c8ad427ed0db7c518525c91e72e020
        TLS_VERIFY ON)
endif()
add_library(png_reader STATIC src/png.c)
target_include_directories(png_reader PUBLIC "${stb}")
