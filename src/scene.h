#pragma once
#include "document.h"
#include <memory>
#include <optional>
#include <array>
#include <stdexcept>

struct ScriptError final : std::runtime_error {
    int script, line;
    ScriptError(int id,int row,const char* message)
        : std::runtime_error(message),script(id),line(row) {}
};

struct Vec { float x=0, y=0, z=0; };
struct Corner { size_t vertex=0; Vec color; float u=0, v=0; };
struct Face {
    static bool validBlend(const std::string& mode) {
        return mode=="Opaque" || mode=="Average" || mode=="Add" || mode=="Subtract" || mode=="QuarterAdd";
    }
    int flags=0, count=0;
    std::string kind, material;
    std::array<Corner,4> corners;
    std::string blend="Average";
    int scroll=0;
    bool translucent() const {return (flags&1) && blend!="Opaque";}
};
struct Geometry {
    std::vector<Vec> vertices;
    std::vector<Face> faces;
    std::string serialize() const;
};
inline constexpr int quadLoop[]={0,1,3,2};
Geometry parseGeometry(const std::string& data);

struct Sprite {
    Vec position, tint;
    float scale;
    std::string image, glow;
    // Match both the Lua table and Cut. A destroyed table's address may be reused.
    const void* source;
    int editorIndex=-1;
    bool worldSize=false;
    std::optional<float> depthOffset{};
    double imageTick=0,imageStep=0;
    int cut=0;
    Vec tangent{};
    Vec imageTint{128,128,128};
    float glowScale=1;
    std::string blend="Opaque",glowBlend="Add";
    double frameAt(int tick) const {return imageTick+tick*imageStep;}
};

using Basis=std::array<Vec,3>;
struct CameraView {
    Basis axes;
    Vec eye,translation;
};
struct Camera {
    Vec position;
    float distance=0, pitch=0, yaw=0;
    std::optional<CameraView> view{};
    float verticalSlope=120.f/256,farPlane=65536.f;
};

struct VolumeFrame { Vec center; Basis axes,parent; float scale; };
Basis interpolateBasis(const Basis&,const Basis&,float);
struct Mesh {
    Vec position;
    float scale;
    std::string model,animation;
    int time,cut;
    bool visible;
    bool interpolate=false;
    float poseProgress=0;
    bool looped=true;
    int blendFrom=-1;
    float poseBlend=0;
    Basis axes{};
    int editorIndex=-1;
    struct PartOverride { std::string name; float scale; };
    std::vector<PartOverride> parts{};
    bool drawBehind=false;
    bool doubleSided=false;
    bool receiveShadows=true;
    double imageTick=0,imageStep=1;
    Vec tint{128,128,128},ambient{};
};

struct RibbonPoint { Vec center,left,right; };
enum class QuadLayer { Ground, World, Foreground };
struct DrawQuad {
    std::array<Vec,4> corners;
    Vec screenOrigin{};
    bool screenOffsets=false;
    std::array<Vec,4> uv{};
    bool customUV=false;
    Vec color,endColor;
    std::string image,blend;
    float v0,v1,depthOffset;
    int imageTick;
    QuadLayer layer=QuadLayer::World;
    const void* owner;
    int section;
};
struct Ribbon {
    std::vector<RibbonPoint> points;
    Vec color,tipColor;
    std::string image;
    float pulse,tipSize,depthOffset;
};

struct Control {
    std::string type,text,image,blend;
    Vec position,size,color,endColor;
    float opacity;
    float textAlignment;
    double imageTick=0,imageStep=0;
    float pixelScale=1;
    double frameAt(int tick) const {return imageTick+tick*imageStep;}
};

struct UVState {
    int u=0,v=0;
    double imageTick=0;
};

struct Frame {
    Camera camera;
    Vec clear, target;
    Vec ambient,lightColor,lightDirection;
    float brightness=1;
    bool darkness=false;
    bool cullFaces=false;
    int tick=0, inner=0, outer=0;
    std::vector<Sprite> sprites;
    std::vector<Mesh> meshes;
    std::vector<Ribbon> ribbons;
    std::vector<DrawQuad> quads;
    std::vector<Control> gui;
    std::map<int,UVState> uvOffsets;
    std::vector<Vec> vertexOffsets;
    int cameraCut=0;
};

struct lua_State;
struct SoundEvent {
    std::string file;
    float pitch,left,right;
    const void* owner;
    enum Command { Play, Loop, Update, Stop } command;
    size_t loopStart=0;
    // Inclusive effect channels. Channel 24 is separate from the SPU pool.
    int firstVoice=0,lastVoice=23;
};
class ModelLibrary;
class LevelSession;
struct GuiViewport {
    int width,height;
    bool operator==(GuiViewport other) const {return width==other.width && height==other.height;}
};
class Scene {
    bool editing;
    GuiViewport viewport;
    LevelSession* session;
    std::unique_ptr<lua_State,void(*)(lua_State*)> state;
    std::vector<SoundEvent> sounds;
public:
    std::vector<SoundEvent> takeSounds();
    void discardSounds();
    Scene(const fs::path& runtime,const Document& doc,bool play,const Geometry& geometry,ModelLibrary& models,GuiViewport size,LevelSession* session=nullptr);
    bool resizeGui(GuiViewport size,Frame& output);
    GuiViewport viewportSize() const {return viewport;}
    void step();
    bool leaving() const;
    void finish();
    void key(const char* name, bool down);
    void click(float x,float y);
    Frame snapshot();
    void previewTextures(Frame&,int tick);
    struct Member {
        std::string type;
        std::vector<std::string> parameters;
        int script=0, line=0;
        bool method=false;
        std::map<std::string,Member> fields;
    };
    std::map<std::string,Member> members(int id) const;
    std::map<int,std::vector<Vec>> routes(std::map<int,VolumeFrame>* volumes=nullptr,
                                         const std::map<int,Object>* segments=nullptr,Frame* riders=nullptr);
};
