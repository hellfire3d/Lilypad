#pragma once
#include "scene.h"

// One mixer per play session. The editor never opens a device in edit mode.
class Audio {
    struct Mixer;
    std::unique_ptr<Mixer> mixer;
    fs::path root;
    std::vector<SoundEvent> waiting;
    bool play(const SoundEvent&);
public:
    explicit Audio(const fs::path& directory);
    ~Audio();
    void playFrame(const std::vector<SoundEvent>&);
    void pause(bool paused);
};
