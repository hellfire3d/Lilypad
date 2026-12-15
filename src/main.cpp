#include "renderer.h"
#include "content_root.h"
#include "playback.h"
#include "level_session.h"
#include <windows.h>
#include <shellapi.h>
#include <SDL.h>
#include <SDL_opengl.h>
#include <iostream>
#include <algorithm>
#include <stdexcept>

namespace {
struct Window {
    SDL_Window* window=nullptr;
    SDL_GLContext context=nullptr;
    void open(bool hidden,const std::string& title) {
        SDL_SetMainReady();
        if (SDL_Init(SDL_INIT_VIDEO)) throw std::runtime_error(SDL_GetError());
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,1);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
        SDL_DisplayMode display{};
        SDL_GetDesktopDisplayMode(0,&display);
        window=SDL_CreateWindow(title.c_str(),SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
              hidden?960:display.w*3/4,hidden?540:display.h*3/4,
              SDL_WINDOW_OPENGL|SDL_WINDOW_RESIZABLE|SDL_WINDOW_ALLOW_HIGHDPI|(hidden?SDL_WINDOW_HIDDEN:0));
        if (!window || !(context=SDL_GL_CreateContext(window))) throw std::runtime_error(SDL_GetError());
        if (SDL_GL_SetSwapInterval(0)!=0)
            std::cerr << "Could not disable VSync. " << SDL_GetError() << '\n';
    }
    GuiViewport viewport() const {
        GuiViewport size;
        SDL_GL_GetDrawableSize(window,&size.width,&size.height);
        return size;
    }
    ~Window() {
        if (context) SDL_GL_DeleteContext(context);
        if (window) SDL_DestroyWindow(window);
        SDL_Quit();
    }
};

void capture(const char* file,int w,int h) {
    SDL_Surface* img=SDL_CreateRGBSurfaceWithFormat(0,w,h,24,SDL_PIXELFORMAT_RGB24);
    if (!img) throw std::runtime_error(SDL_GetError());
    glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,img->pixels);
    auto pixels=static_cast<char*>(img->pixels);
    for (int y=0;y<h/2;y++) {
        auto row=pixels+y*img->pitch;
        std::swap_ranges(row,row+img->pitch,pixels+(h-1-y)*img->pitch);
    }
    int result=SDL_SaveBMP(img,file);
    SDL_FreeSurface(img);
    if (result) throw std::runtime_error(SDL_GetError());
}
}

int main(int,char**) try {
    int argc=0;

    auto args=CommandLineToArgvW(GetCommandLineW(),&argc);
    char* base=SDL_GetBasePath();
    auto dir=fs::u8path(base);
    SDL_free(base);
    fs::path file=dir/"first.ffs";
    std::string output;
    int ticks=0;
    for (int i=1;i<argc;i++) {
        std::wstring arg(args[i]);
        if (arg==L"--capture" && i+1<argc) output=fs::path(args[++i]).u8string();
        else if (arg==L"--ticks" && i+1<argc) ticks=std::stoi(args[++i]);
        else file=fs::absolute(arg);
    }
    LocalFree(args);
    Window app;
    app.open(!output.empty(),"Lilypad - "+file.filename().u8string());
    auto root=contentRoot(file);
    ModelLibrary models(root);
    Materials materials(root,models);
    fs::path saves;
    if (output.empty()) {
        if (char* path=SDL_GetPrefPath("Lilypad","Player")) {
            saves=fs::u8path(path);
            SDL_free(path);
        } else std::cerr<<"Progress is temporary. "<<SDL_GetError()<<'\n';
    }
    LevelSession session(file.parent_path(),saves);
    bool full=false;
    for (;;) {
        auto doc=Document::read(file);
        auto geometry=parseGeometry(doc.geometry);
        Playback playback(dir/"runtime",doc,geometry,models,app.viewport(),ticks,&session);
        if (!output.empty()) playback.pause(true);
        while (session.next.empty()) {
            SDL_Event e;
            while (session.next.empty() && SDL_PollEvent(&e)) {
                if (e.type==SDL_QUIT) return 0;
                if (e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_SIZE_CHANGED)
                    playback.resizeGui(app.viewport());
                if (e.type==SDL_MOUSEBUTTONUP && e.button.button==SDL_BUTTON_LEFT) {
                    int width,height;
                    SDL_GetWindowSize(app.window,&width,&height);
                    playback.click(e.button.x,e.button.y,width,height);
                }
                if ((e.type==SDL_KEYDOWN || e.type==SDL_KEYUP) && !e.key.repeat) {
                    auto key=e.key.keysym.sym;
                    bool down=e.type==SDL_KEYDOWN;
                    if (down && key==SDLK_ESCAPE) return 0;
                    if (down && key==SDLK_p) playback.pause(!playback.paused());
                    if (down && key==SDLK_PERIOD && playback.paused()) playback.stepOnce();
                    if (down && key==SDLK_F11) SDL_SetWindowFullscreen(app.window,(full=!full)?SDL_WINDOW_FULLSCREEN_DESKTOP:0);
                    playback.key(SDL_GetKeyName(key),down);
                }
            }
            auto [w,h]=app.viewport();
            playback.resizeGui({w,h});
            const Frame& frame=playback.advance();
            if (output.empty() && (SDL_GetWindowFlags(app.window)&SDL_WINDOW_MINIMIZED)) {
                SDL_Delay(30);
                continue;
            }
            render(materials,geometry,frame,w,h);
            if (!output.empty()) {
                capture(output.c_str(),w,h);
                break;
            }
            SDL_GL_SwapWindow(app.window);
            if (playback.paused()) SDL_Delay(16);
        }
        if (session.next.empty()) return 0;
        playback.finish();
        file=session.next;
        session.next.clear();
        ticks=0;
        SDL_SetWindowTitle(app.window,("Lilypad - "+file.filename().u8string()).c_str());
    }
} catch (const std::exception& ex) {
    std::cerr << ex.what() << '\n';
    return 1;
}
