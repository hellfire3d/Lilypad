#pragma once
#include "scene.h"
#include "audio.h"
#include <chrono>

// Both hosts use the same clock. Lua only sees whole ticks, never render time.
class Playback {
public:
    using Clock = std::chrono::steady_clock;
    Playback(const fs::path& runtime,const Document& doc,const Geometry& geometry,ModelLibrary& models,GuiViewport size,int initialTicks=0,LevelSession* session=nullptr);
    void resizeGui(GuiViewport size);
    const Frame& advance(Clock::time_point now=Clock::now());
    void key(const char* name, bool down);
    void click(float x,float y,float width,float height);
    void pause(bool value);
    bool paused() const { return frozen; }
    void stepOnce();
    void finish() { scene.finish(); }
    const Scene& currentScene() const { return scene; }

private:
    Scene scene;
    Audio audio;
    Frame previous, current, view;
    Clock::time_point last;
    std::chrono::nanoseconds phase{};
    bool frozen=false;
    void interpolate();
    void refresh();
};
