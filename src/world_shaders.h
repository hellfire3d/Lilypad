#pragma once
constexpr char worldVertex[]=R"glsl(#version 120
uniform mat4 lightMatrix;
uniform bool casting;
varying vec3 point;
varying vec4 imageUV;
varying vec4 tint;
varying vec3 shadowPoint;
void main() {
    vec4 view=gl_ModelViewMatrix*gl_Vertex;
    vec4 light=lightMatrix*view;
    point=view.xyz;
    shadowPoint=light.xyz*0.5+0.5;
    tint=gl_Color;
    imageUV=gl_MultiTexCoord0;
    if (casting) {
        gl_Position=light;
        // The regular camera uses PSX affine UVs. Remove its clip W
        // for the orthographic light camera.
        if (abs(imageUV.w)>0.0001) imageUV/=imageUV.w;
    } else gl_Position=ftransform();
}
)glsl";

constexpr char worldFragment[]=R"glsl(#version 120
uniform sampler2D diffuseMap;
uniform sampler2D shadowMap;
uniform bool textured;
uniform vec3 palette[4];
uniform vec3 sun;
uniform int facets;
uniform int shadows;
uniform float reduction;
uniform bool casting;
varying vec3 point;
varying vec4 imageUV;
varying vec4 tint;
varying vec3 shadowPoint;

float shade(float direct) {
    vec3 dx=dFdx(shadowPoint),dy=dFdy(shadowPoint);
    // Horizontal cave lights project a flat floor onto one shadow-map row.
    // A surface receiving no direct light has no direct light to occlude.
    if (shadows==0 || direct<=0.0 || any(greaterThan(abs(shadowPoint-0.5),vec3(0.5)))) return 0.0;
    float slope=1.0-direct;
    float z=shadowPoint.z-(0.00011+0.00045*slope);
    // Compare each tap with the receiving plane at that texel. Comparing
    // the entire kernel to the center causes stripes on steep faces.
    vec3 plane=cross(dx,dy);
    vec2 gradient=abs(plane.z)>1e-12?clamp(-plane.xy/plane.z,vec2(-2.0),vec2(2.0)):vec2(0.0);
    vec2 center=(floor(shadowPoint.xy*2048.0)+0.5)/2048.0;
    z+=dot(gradient,center-shadowPoint.xy);
    if (shadows==1) return step(texture2D(shadowMap,center).r,z);
    float total=0.0;
    for (int y=-2;y<=2;++y) for (int x=-2;x<=2;++x) {
        vec2 offset=vec2(float(x),float(y))/2048.0;
        total+=step(texture2D(shadowMap,center+offset).r,z+dot(gradient,offset));
    }
    return total/25.0;
}

void main() {
    vec4 color=tint;
    if (textured) {
        vec4 texel=texture2DProj(diffuseMap,imageUV);
        if (texel.a==0.0) discard;
        vec3 base=texel.rgb;
        if (reduction>0.0 && !casting) {
            float best=4.0;
            for (int i=0;i<4;++i) {
                vec3 d=texel.rgb-palette[i];
                if (dot(d,d)<best) {best=dot(d,d);base=palette[i];}
            }
        }
        color.rgb*=2.0*mix(texel.rgb,base,reduction);
        color.a*=texel.a;
    }
    if (casting) {gl_FragColor=color;return;}
    vec3 normal=normalize(cross(dFdx(point),dFdy(point)));
    float direct=clamp(dot(normal,sun),0.0,1.0);
    if (facets!=0) {
        vec3 sky=facets==2?vec3(0.56,0.65,0.83):vec3(0.63);
        vec3 light=facets==2?vec3(1.18,1.09,0.94):vec3(1.1);
        color.rgb*=mix(sky,light,direct);
    }
    color.rgb*=mix(vec3(1.0),vec3(0.62,0.69,0.80),direct*shade(direct));
    gl_FragColor=color;
}
)glsl";
