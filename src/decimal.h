#pragma once
#include <charconv>
#include <cmath>
#include <stdexcept>
#include <string>

namespace decimal {
// Shortest round-tripping decimal, including subnormal doubles.
template<class T> std::string number(T value) {
    char buffer[384];
    auto result=std::to_chars(buffer,buffer+sizeof buffer,value,std::chars_format::fixed);
    if (result.ec!=std::errc{}) throw std::runtime_error("Cannot format number.");
    return {buffer,result.ptr};
}

inline std::string property(std::string text) {
    if (text.empty() || text.front()=='"' || text.find_first_of("eE")==text.npos) return text;
    for (auto start=text.find_first_not_of(" \t");start!=text.npos;start=text.find_first_not_of(" \t",start)) {
        auto end=text.find_first_of(" \t",start);
        if (end==text.npos) end=text.size();
        if (text.find_first_of("eE",start)<end) {
            double value;
            auto result=std::from_chars(text.data()+start+(text[start]=='+'),text.data()+end,value,
                                        std::chars_format::scientific);
            if (result.ec==std::errc{} && result.ptr==text.data()+end && std::isfinite(value)) {
                auto plain=number(value);
                text.replace(start,end-start,plain);
                end=start+plain.size();
            }
        }
        start=end;
    }
    return text;
}
}
