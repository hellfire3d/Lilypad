#include "scripting_api.h"

namespace api {
void describePath(Members& members,const QString& type,const Object* instance) {
    const bool segment=type=="SplineSegment" || type=="LineSegment" || type=="ArcSegment";
    const bool runner=type=="MeshEntity" || type=="SpriteBillboard";
    if (!segment && !runner) return;
    auto add=[&](QString key,QString kind,QString help,bool runtime=false){
        if (instance && !runtime && !instance->properties.contains(key.toStdString())) return;
        members[key]={Property,kind+" "+key,help};
    };
    if (runner) {
        if (instance && !instance->properties.contains("Path")) return;
        add("Path","Path","The path this object follows. Segments run in Explorer order.");
        add("Segment","number","Current segment index. The first segment is 0.");
        add("Distance","number","Distance along the current segment in map units.");
        add("Speed","number","Distance advanced per simulation tick. One grid square is 256 map units.");
        add("Backwards","boolean","Travel toward the start and reverse the tangent.");
        add("RunnerActive","boolean","Set to false to pause travel without resetting Distance.");
        add("Repeat","boolean","Wrap to the other end of the path. Without Repeat or OneShot the runner bounces.");
        add("OneShot","boolean","Stop at the first end reached. Takes precedence over Repeat.");
        add("PathOffset","Vector3","Offset added to the sampled position before land projection.");
        add("AlignToPath","boolean","Orient the object along the path tangent.");
        add("ProjectOnLand","boolean","With alignment enabled, project onto the first grid layer during travel.");
        add("PathPosition","Vector3","Sampled position including PathOffset, before projection.",true);
        add("PreviousPathPosition","Vector3","PathPosition before the last simulation step.",true);
        add("PathTangent","Vector3","Direction along the route, reversed when traveling backwards.",true);
        add("PathEvent","string","Nil unless the runner crossed a boundary this tick. Values are HitStart, HitEnd, RepeatedStart, RepeatedEnd, BouncedStart or BouncedEnd.",true);
        add("AtEnd","boolean","True when a one-shot runner has stopped at a boundary.",true);
        add("Turned","boolean","True on a tick when the runner bounced.",true);
        return;
    }
    add("Length","number","Positive travel distance in map units. Editing points leaves Length unchanged so the number of ticks at a given Speed stays the same.");
    add("Start","Vector3","Starting point in world coordinates.");
    if (type=="ArcSegment") {
        add("Center","Vector3","Center of the arc. Start minus Center determines the initial radial direction.");
        add("Radius","number","Positive radius in map units. Moving Start relative to Center updates this distance.");
        add("Normal","Vector3","Axis of the arc. A unit vector has length 4096.");
        add("Pitch","number","Total rise along Normal over the segment.");
        return;
    }
    add("End","Vector3","Final point in world coordinates.");
    if (type!="SplineSegment") return;
    add("Control1","Vector3","Bézier control point on the Start side of an authored curve.");
    add("Control2","Vector3","Bézier control point on the End side of an authored curve.");
    for (auto key:{"Cubic","Quadratic","Linear","Constant"})
        add(key,"Vector3","Original spline matrix row in eight-unit coordinates. Use Edit Path Points to change the curve without replacing its speed table.");
    for (int i=1;i<=4;++i) {
        auto n=QString::number(i);
        add("Threshold"+n,"number","Imported distance boundary for spline interval "+n+". The fourth boundary is preserved as source data.");
        add("Smoothing"+n,"Vector3","Fixed-point coefficients mapping distance to curve parameter in interval "+n+".");
    }
}
}
