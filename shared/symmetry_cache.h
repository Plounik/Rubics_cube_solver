#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>

namespace symmetry_cache
{
    template <typename... Tables>
    void load(const char *filename, Tables &...tables)
    {
        std::ifstream file(filename, std::ios::binary);
        file.seekg(sizeof(uint64_t));
        (file.read(reinterpret_cast<char *>(&tables), sizeof(tables)), ...);
    }

    template <typename... Tables>
    void save(const char *filename, const Tables &...tables)
    {
        std::filesystem::create_directories(std::filesystem::path(filename).parent_path());
        std::ofstream file(filename, std::ios::binary);
        const uint64_t header = 0;
        file.write(reinterpret_cast<const char *>(&header), sizeof(header));
        (file.write(reinterpret_cast<const char *>(&tables), sizeof(tables)), ...);
    }
}
