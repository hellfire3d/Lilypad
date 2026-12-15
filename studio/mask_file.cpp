#include "mask_file.h"
#include "png_flags.h"
#include <QSaveFile>
#include <stdexcept>

namespace {
void append32(std::string& s,uint32_t value) {
    for (int shift=24;shift>=0;shift-=8) s.push_back(static_cast<char>(value>>shift));
}

std::string maskChunk(const std::string& bits) {
    std::string chunk;
    append32(chunk,uint32_t(bits.size()));
    chunk+="lpST";
    chunk+=bits;
    // PNG CRC covers only the type and the data, in that order.
    uint32_t crc=0xffffffff;
    for (unsigned char byte:std::string_view(chunk).substr(4)) {
        crc^=byte;
        for (int i=0;i<8;++i) crc=(crc>>1)^((crc&1)?0xedb88320u:0u);
    }
    append32(chunk,~crc);
    return chunk;
}
}

MaskFile::MaskFile(const fs::path& file):path(file),original(readFile(file)) {
    if (!pngChunk(original,"IDAT").data()) throw std::runtime_error("Missing PNG image data.");
    image=QImage::fromData(reinterpret_cast<const uchar*>(original.data()),int(original.size()),"PNG")
              .convertToFormat(QImage::Format_ARGB32);
    if (image.isNull()) throw std::runtime_error("Cannot read PNG.");
    if (image.width()>8192 || image.height()>8192)
        throw std::runtime_error("The renderer supports PNG dimensions up to 8192.");
    size_t size=(size_t(image.width())*image.height()+7)/8;
    bits=pngChunk(original,"lpST");
    if (bits.empty()) bits.assign(size,char(0xff));
    if (bits.size()!=size) throw std::runtime_error("Incorrect blend mask size.");
}

void MaskFile::save() const {
    auto mask=pngChunk(original,"lpST");
    auto at=mask.data()?mask:pngChunk(original,"IDAT");
    auto next=original;
    next.replace(size_t(at.data()-original.data())-8,mask.data()?mask.size()+12:0,maskChunk(bits));
    if (readFile(path)!=original)
        throw std::runtime_error("This PNG changed on disk. Reopen the mask before saving.");
    QSaveFile output(QString::fromStdWString(path.wstring()));
    if (!output.open(QIODevice::WriteOnly) ||
        output.write(next.data(),qint64(next.size()))!=qint64(next.size()) || !output.commit())
        throw std::runtime_error("Could not save the PNG blend mask.");
}
