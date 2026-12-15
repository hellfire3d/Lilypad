#include "audio.h"
#include <SDL_audio.h>
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {
struct Sample {
    int rate,channels;
    size_t frames;
    std::unique_ptr<Uint8,decltype(&SDL_FreeWAV)> data{nullptr,SDL_FreeWAV};
    explicit Sample(const fs::path& file) {
        SDL_AudioSpec spec{};
        Uint8* raw=nullptr;
        Uint32 bytes=0;
        if (!SDL_LoadWAV(file.u8string().c_str(),&spec,&raw,&bytes))
            throw std::runtime_error(SDL_GetError());
        data.reset(raw);
        if ((spec.channels!=1 && spec.channels!=2) || spec.format!=AUDIO_S16LSB ||
            spec.freq<1 || !bytes || bytes%(2*spec.channels))
            throw std::runtime_error("Sound requires a 16-bit mono or stereo WAV");
        rate=spec.freq;
        channels=spec.channels;
        frames=bytes/(2*channels);
    }
    float value(size_t frame,int channel) const {
        if (frame>=frames) return 0;
        auto p=data.get()+2*(frame*channels+(channels==1?0:channel));
        return Sint16(p[0]|(p[1]<<8))/32768.f;
    }
};
struct Voice {
    const Sample* source=nullptr;
    double position=0,step=0;
    float left=0,right=0;
    const void* owner=nullptr;
    bool loop=false;
    size_t loopStart=0;
};
}

struct Audio::Mixer {
    SDL_AudioDeviceID device=0;
    std::map<std::string,Sample> cache;
    std::array<Voice,25> voices{};
    Mixer() {
        SDL_SetMainReady();
        if (SDL_InitSubSystem(SDL_INIT_AUDIO)!=0) return;
        SDL_AudioSpec format{};
        format.freq=44100;
        format.channels=2;
        format.format=AUDIO_F32SYS;
        format.samples=512;
        format.callback=render;
        format.userdata=this;
        device=SDL_OpenAudioDevice(nullptr,0,&format,nullptr,0);
        if (!device) SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
    ~Mixer() {
        if (!device) return;
        SDL_CloseAudioDevice(device);
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
    static void SDLCALL render(void* userdata,Uint8* bytes,int length) {
        auto& self=*static_cast<Mixer*>(userdata);
        auto* out=reinterpret_cast<float*>(bytes);
        int count=length/int(sizeof(float));
        std::fill_n(out,count,0.f);
        for (auto& voice:self.voices) {
            if (!voice.source) continue;
            const auto& pcm=*voice.source;
            for (int i=0;i<count;i+=2) {
                if (voice.position>=pcm.frames) {
                    if (!voice.loop) {voice.source=nullptr;break;}
                    voice.position=voice.loopStart+std::fmod(voice.position-voice.loopStart,
                                                           double(pcm.frames-voice.loopStart));
                }
                size_t j=size_t(voice.position);
                size_t next=voice.loop && j+1==pcm.frames?voice.loopStart:j+1;
                auto sample=[&](int channel) {
                    float a=pcm.value(j,channel),b=pcm.value(next,channel);
                    return a+(b-a)*float(voice.position-j);
                };
                out[i]+=sample(0)*voice.left;
                out[i+1]+=sample(1)*voice.right;
                voice.position+=voice.step;
            }
        }
        for (int i=0;i<count;++i) out[i]=std::clamp(out[i],-1.f,1.f);
    }
};

Audio::Audio(const fs::path& directory):root(fs::weakly_canonical(directory/"sounds")) {}
Audio::~Audio()=default;
void Audio::pause(bool paused) {
    if (mixer && mixer->device) SDL_PauseAudioDevice(mixer->device,paused);
}
void Audio::playFrame(const std::vector<SoundEvent>& events) {
    // MRSNDUpdateMovingSounds tries again while a source is in range.
    // Keep a denied loop even when its pitch and volume stay constant.
    for (const auto& event:events) {
        if (event.command!=SoundEvent::Play) {
            auto it=std::find_if(waiting.begin(),waiting.end(),[&](const SoundEvent& prior) {
                return prior.owner==event.owner;
            });
            if (it!=waiting.end()) {
                if (event.command==SoundEvent::Stop) waiting.erase(it);
                else { *it=event; continue; }
            }
        }
        if (!play(event) && event.command!=SoundEvent::Play) waiting.push_back(event);
    }
    waiting.erase(std::remove_if(waiting.begin(),waiting.end(),[this](const SoundEvent& pending) {
        return play(pending);
    }),waiting.end());
}

bool Audio::play(const SoundEvent& event) {
    if (event.command==SoundEvent::Stop) {
        if (!mixer || !mixer->device) return true;
        SDL_LockAudioDevice(mixer->device);
        for (auto& voice:mixer->voices) if (voice.owner==event.owner) voice={};
        SDL_UnlockAudioDevice(mixer->device);
        return true;
    }
    if (!mixer) mixer=std::make_unique<Mixer>();
    if (!mixer->device) return true;
    auto it=mixer->cache.find(event.file);
    if (it==mixer->cache.end()) {
        auto name=fs::u8path(event.file);
        auto file=fs::weakly_canonical(root/name);
        auto rel=file.lexically_relative(root);
        if (name.has_root_path() || name.extension()!=".wav" || rel.empty() || *rel.begin()=="..")
            throw std::runtime_error("Choose a WAV inside sounds");
        it=mixer->cache.try_emplace(event.file,file).first;
    }
    const auto& sample=it->second;
    if (event.loopStart>=sample.frames) throw std::runtime_error("LoopStart exceeds WAV length: "+event.file);
    double step=sample.rate*std::exp2(event.pitch/12.)/44100.;
    if (!std::isfinite(step) || step<=0 || !std::isfinite(event.left) || !std::isfinite(event.right))
        throw std::runtime_error("Invalid sound pitch or volume");
    SDL_LockAudioDevice(mixer->device);
    bool loop=event.command!=SoundEvent::Play;
    // The independent music stream replaces its previous track, even when
    // the old track's Stop arrives later in the same simulation tick.
    Voice* slot=nullptr;
    if (event.firstVoice==24) slot=&mixer->voices[24];
    for (int i=event.firstVoice;i<=event.lastVoice;++i) {
        auto& voice=mixer->voices[i];
        if (loop && voice.loop && voice.owner==event.owner && voice.source) {slot=&voice;break;}
        if (!slot && !voice.source) slot=&voice;
    }
    if (slot) {
        double position=event.command==SoundEvent::Update && slot->source==&sample &&
                        slot->owner==event.owner?slot->position:0;
        *slot={&sample,position,step,event.left,event.right,event.owner,loop,event.loopStart};
    }
    SDL_UnlockAudioDevice(mixer->device);
    pause(false);
    return slot!=nullptr;
}
