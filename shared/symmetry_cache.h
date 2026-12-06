#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <process.h>
#include <string>

namespace symmetry_cache
{
    inline void hash_bytes(uint64_t &hash, const void *data, std::size_t size)
    {
        const auto *bytes = static_cast<const unsigned char *>(data);
        for (std::size_t i = 0; i < size; ++i)
        {
            hash ^= bytes[i];
            hash *= 1099511628211ULL;
        }
    }

    template <typename... Tables>
    uint64_t checksum(const Tables &...tables)
    {
        uint64_t hash = 14695981039346656037ULL;
        (hash_bytes(hash, &tables, sizeof(tables)), ...);
        return hash;
    }

    template <typename... Tables>
    bool load(const char *filename, Tables &...tables)
    {
        std::ifstream file(filename, std::ios::binary | std::ios::ate);
        uint64_t stored_checksum;
        if (!file || file.tellg() != std::streamoff(sizeof(stored_checksum) + (sizeof(tables) + ...)))
            return false;
        file.seekg(0);
        file.read(reinterpret_cast<char *>(&stored_checksum), sizeof(stored_checksum));
        (file.read(reinterpret_cast<char *>(&tables), sizeof(tables)), ...);
        return file && stored_checksum == checksum(tables...);
    }

    template <typename... Tables>
    void save(const char *filename, const Tables &...tables)
    {
        std::error_code error;
        std::filesystem::create_directories(std::filesystem::path(filename).parent_path(), error);
        const std::string temporary = std::string(filename) + "." + std::to_string(_getpid()) + ".tmp";
        std::ofstream file(temporary, std::ios::binary);
        const uint64_t hash = checksum(tables...);
        file.write(reinterpret_cast<const char *>(&hash), sizeof(hash));
        (file.write(reinterpret_cast<const char *>(&tables), sizeof(tables)), ...);
        file.close();
        if (file)
        {
            std::filesystem::rename(temporary, filename, error);
            if (!error)
                return;
        }
        std::filesystem::remove(temporary, error);
        std::cerr << "Could not save " << filename << '\n';
    }
}
