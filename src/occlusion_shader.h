#pragma once

// GLSL 1.20 for the existing compatibility context. Reconstruct view space
// from the active frustum so the sampling radius stays in level units.
constexpr char occlusionShader[]=R"glsl(#version 120
uniform sampler2D depthMap;
uniform vec2 pixel;
uniform vec4 projection;

vec3 positionAt(vec2 uv) {
    float z=texture2D(depthMap,uv).r*2.0-1.0;
    float depth=projection.w/(z+projection.z);
    return vec3((uv*2.0-1.0)*projection.xy,-1.0)*depth;
}

// At silhouettes take the derivative on the same surface as this pixel.
vec3 slope(vec2 uv,vec3 center,vec2 stepUV) {
    vec3 a=positionAt(uv+stepUV)-center;
    vec3 b=center-positionAt(uv-stepUV);
    return abs(a.z)<abs(b.z) ? a : b;
}

void main() {
    vec2 uv=gl_FragCoord.xy*pixel;
    vec3 p=positionAt(uv);
    if (p.z < -65000.0) {
        gl_FragColor=vec4(0.0,65000.0,0.0,1.0);
        return;
    }
    vec3 n=cross(slope(uv,p,vec2(pixel.x,0.0)),slope(uv,p,vec2(0.0,pixel.y)));
    n*=inversesqrt(max(dot(n,n),0.000001));

    // Keep the neighborhood local to a contact at every strength. One
    // map tile is 256 units. Distant silhouettes cannot shade the floor.
    const float radius=96.0;
    float noise=fract(52.982*fract(dot(gl_FragCoord.xy,vec2(0.06711056,0.00583715))));
    float angle=noise*0.78539816;
    vec2 dir=vec2(cos(angle),sin(angle));
    vec2 extent=radius/(-2.0*p.z*projection.xy*pixel);
    float occlusion=0.0;
    for (int i=0;i<8;++i) {
        float horizon=0.0,previous=0.0;
        vec2 lastOffset=vec2(0.0);
        float jitter=fract(noise*7.0+float(i)*0.618034);
        for (int j=0;j<8;++j) {
            float t=(float(j)+0.35+0.65*jitter)/8.0;
            vec2 offset=floor(dir*(1.0+t*t*extent)+0.5);
            if (all(equal(offset,lastOffset))) continue;
            lastOffset=offset;
            vec2 sampleUV=uv+offset*pixel;
            if (any(lessThan(sampleUV,vec2(0.0))) || any(greaterThan(sampleUV,vec2(1.0)))) break;
            vec3 delta=positionAt(sampleUV)-p;
            float d2=dot(delta,delta);
            float falloff=max(0.0,1.0-d2/(radius*radius));
            // Ignore shallow terrain folds and sub-pixel depth changes.
            float elevation=(dot(n,delta)-2.0)*inversesqrt(max(d2,0.01));
            float blockage=smoothstep(0.32,0.92,elevation)*falloff*falloff;
            // A single depth hit on thin foliage or a silhouette is
            // insufficient evidence for a solid occluder.
            horizon=max(horizon,min(previous,blockage));
            previous=blockage;
        }
        occlusion+=horizon;
        dir=mat2(0.70710678,0.70710678,-0.70710678,0.70710678)*dir;
    }
    gl_FragColor=vec4(occlusion/8.0,-p.z,0.0,1.0);
}
)glsl";

// Store occlusion and linear depth together. Reject samples across edges
// using a depth tolerance based on the size of one pixel in world space.
constexpr char resolveShader[]=R"glsl(#version 120
uniform sampler2D visibilityMap;
uniform float strength;
uniform vec2 pixel;
uniform vec4 projection;
void main() {
    vec2 uv=gl_FragCoord.xy*pixel;
    vec2 center=texture2D(visibilityMap,uv).rg;
    if (center.y>64000.0) discard;
    float unit=max(1.0,center.y*2.0*projection.y*pixel.y);
    float sum=0.0,total=0.0;
    for (int y=-2;y<=2;++y) {
        for (int x=-2;x<=2;++x) {
            vec2 offset=vec2(float(x),float(y));
            vec2 sampleValue=texture2D(visibilityMap,uv+offset*pixel).rg;
            float dz=(sampleValue.y-center.y)/unit;
            float weight=exp2(-0.27*dot(offset,offset)-0.12*dz*dz);
            sum+=weight*sampleValue.x;
            total+=weight;
        }
    }
    float visibility=exp2(-strength*1.3*sum/total);
    gl_FragColor=vec4(vec3(max(0.48,visibility)),1.0);
}
)glsl";
