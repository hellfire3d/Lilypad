#pragma once
#include <filesystem>

// Map links are relative to the scene. Maps share the project asset folders.
inline std::filesystem::path contentRoot(const std::filesystem::path& scene) {
    namespace fs = std::filesystem;
    auto dir=scene.parent_path();
    if (dir.filename()=="maps") {
        auto root=dir.parent_path();
        if (fs::is_regular_file(root/"project.json") || fs::is_directory(root/"vram"))
            return root;
    }
    return dir;
}
