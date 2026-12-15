#include "decimal.h"
#include "scene.h"
#include <sstream>
#include <stdexcept>
#include <iomanip>

Geometry parseGeometry(const std::string& data) {
    std::istringstream stream(data);
    Geometry result;
    auto& vertices=result.vertices;
    std::string line;
    while (std::getline(stream,line)) {
        std::istringstream row(line);
        std::string command;
        if (!(row >> command)) continue;
        if (command == "vertex") {
            Vec v;
            if (!(row >> v.x >> v.y >> v.z)) throw std::runtime_error("Malformed vertex");
            vertices.push_back(v);
        } else if (command == "polygon") {
            Face face;
            auto& kind=face.kind;
            if (!(row >> kind >> face.flags >> std::quoted(face.material)) ||
                (kind.back()!='3' && kind.back()!='4')) throw std::runtime_error("Malformed polygon");
            face.count = kind.back()-'0';
            for (int i=0;i<face.count;i++) {
                auto& c = face.corners[i];
                size_t idx;
                unsigned int rgb;
                if (!(row >> idx >> c.u >> c.v >> std::hex >> rgb >> std::dec) || idx>=vertices.size())
                    throw std::runtime_error("Invalid polygon corner");
                c.vertex=idx;
                c.color={float(rgb>>16 & 255),float(rgb>>8 & 255),float(rgb & 255)};
            }
            std::string key;
            while (row>>key) {
                if (key=="blend") {
                    if (!(row>>face.blend) || !Face::validBlend(face.blend))
                        throw std::runtime_error("Unknown face blend mode");
                } else if (key=="scroll") {
                    char marker;
                    if (!(row>>marker>>face.scroll) || marker!='@' || face.scroll<=0)
                        throw std::runtime_error("Invalid UV animation reference");
                } else throw std::runtime_error("Unknown polygon property: "+key);
            }
            result.faces.push_back(std::move(face));
        } else throw std::runtime_error("Unknown geometry command: "+command);
    }
    return result;
}

std::string Geometry::serialize() const {
    std::ostringstream out;
    for (const auto& v:vertices)
        out<<"vertex "<<decimal::number(v.x)<<' '<<decimal::number(v.y)<<' '<<decimal::number(v.z)<<'\n';
    for (const auto& face:faces) {
        out<<"polygon "<<face.kind<<' '<<face.flags<<' ';
        if (face.material.find(' ')==std::string::npos) out<<face.material;
        else out<<std::quoted(face.material);
        for (int i=0;i<face.count;i++) {
            const auto& c=face.corners[i];
            unsigned rgb=(unsigned(c.color.x)<<16)|(unsigned(c.color.y)<<8)|unsigned(c.color.z);
            out<<' '<<c.vertex<<' '<<decimal::number(c.u)<<' '<<decimal::number(c.v)<<' '<<std::hex<<std::setw(6)
               <<std::setfill('0')<<rgb<<std::dec;
        }
        if (face.blend!="Average") out<<" blend "<<face.blend;
        if (face.scroll) out<<" scroll @"<<face.scroll;
        out<<'\n';
    }
    return out.str();
}
