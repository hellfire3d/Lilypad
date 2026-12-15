#pragma once
#include <numbers>
#include <string>
#include <vector>

// Local output for OpenRBX AppDraw/Quadric. Keep the source's vertex and
// index order so hit testing and the visible surfaces share the same mesh.
namespace handles {
namespace Math { inline constexpr float PI=std::numbers::pi_v<float>; }
using String=std::string;
struct Vector3 { float x{},y{},z{}; };
struct ColourValue {float r,g,b,a;};
enum RenderOperation { OT_TRIANGLE_LIST, OT_TRIANGLE_FAN, OT_LINE_STRIP, OT_POINT_LIST };
struct Vertex { Vector3 position,normal; };
struct Section {
    RenderOperation mode;
    std::vector<Vertex> vertices;
    std::vector<unsigned> indices;
};
struct ManualObject {
    std::vector<Section> sections;
    void begin(const String&,RenderOperation mode) {sections.push_back({mode,{},{}});}
    void position(Vector3 p) {sections.back().vertices.push_back({p,{}});}
    void position(float x,float y,float z) {position({x,y,z});}
    void normal(Vector3 n) {sections.back().vertices.back().normal=n;}
    void normal(float x,float y,float z) {normal({x,y,z});}
    void index(unsigned i) {sections.back().indices.push_back(i);}
    // Both tools have a single solid material and no texture coordinates.
    void colour(ColourValue) {}
    void textureCoord(float,float) {}
    void end() {}
};
struct SceneManager {
    ManualObject object;
    ManualObject* createManualObject(const String&) {return &object;}
};
}
