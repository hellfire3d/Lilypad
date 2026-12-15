#include "material_palette.h"
#include <algorithm>
#include <vector>

namespace {
float distance2(Vec a,Vec b) {
    float r=a.x-b.x,g=a.y-b.y,bv=a.z-b.z;
    return r*r+g*g+bv*bv;
}
struct Cluster {
    Vec total{};
    float weight=0;
    void add(Vec v,float w) {
        total.x+=v.x*w;
        total.y+=v.y*w;
        total.z+=v.z*w;
        weight+=w;
    }
    Vec mean() const {return {total.x/weight,total.y/weight,total.z/weight};}
};
}

MaterialPalette materialPalette(const unsigned char* pixels,size_t count) {
    // Bin colours before clustering so large replacement PNGs cost one
    // linear scan. Transparent padding contributes nothing to the palette.
    std::vector<Cluster> bins(4096);
    for (size_t i=0;i<count;++i) {
        auto p=pixels+4*i;
        if (!p[3]) continue;
        auto index=((p[0]>>4)<<8)|((p[1]>>4)<<4)|(p[2]>>4);
        bins[index].add({p[0]/255.f,p[1]/255.f,p[2]/255.f},p[3]/255.f);
    }
    bins.erase(std::remove_if(bins.begin(),bins.end(),[](auto b){return !b.weight;}),bins.end());
    if (bins.empty()) return {};
    auto dominant=std::max_element(bins.begin(),bins.end(),[](auto a,auto b){return a.weight<b.weight;});
    MaterialPalette colors{dominant->mean()};
    int n=1;
    while (n<4) {
        // Seed a new colour only when it is distinct from the existing ones.
        float farthest=0.25f*0.25f;
        for (auto& bin:bins) {
            auto c=bin.mean();
            float d=distance2(c,colors[0]);
            for (int j=1;j<n;++j) d=std::min(d,distance2(c,colors[j]));
            if (d>farthest) {farthest=d; colors[n]=c;}
        }
        if (farthest<=0.25f*0.25f) break;
        ++n;
    }
    for (int pass=0;pass<5;++pass) {
        Cluster groups[4]{};
        for (auto& bin:bins) {
            auto c=bin.mean();
            int k=0;
            for (int j=1;j<n;++j)
                if (distance2(c,colors[j])<distance2(c,colors[k])) k=j;
            groups[k].add(c,bin.weight);
        }
        for (int j=0;j<n;++j) if (groups[j].weight) colors[j]=groups[j].mean();
    }
    std::fill(colors.begin()+n,colors.end(),colors[0]);
    return colors;
}
