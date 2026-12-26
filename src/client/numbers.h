// One whole number from a data file, or a message that says what is wrong with it.
#pragma once
#include "sim/data.h"
#include <stdexcept>

namespace rf {
inline i32 iniNumber(const Ini& ini, const std::string& file, const char* section, const char* key, i32 lo, i32 hi) {
    for (const auto& [name, keys] : ini) if (name == section) if (const auto it = keys.find(key); it != keys.end()) {
        size_t used = 0; long v = 0;
        try { v = std::stol(it->second, &used); } catch (const std::exception&) { used = 0; }
        if (!used || used != it->second.size() || v < lo || v > hi) throw std::runtime_error(file + ": [" + section + "] " + key + " must be a number from " + std::to_string(lo) + " to " + std::to_string(hi));
        return static_cast<i32>(v);
    }
    throw std::runtime_error(file + ": [" + section + "] " + key + " is missing");
}
} // namespace rf
