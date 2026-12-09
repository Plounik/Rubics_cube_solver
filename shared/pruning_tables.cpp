#include "pruning_tables.h"
#include "../phase_one/phase_one_symetries.h"
#include "../phase_two/phase_two_symetries.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>

using namespace std;

namespace
{
    unique_ptr<uint8_t[]> phase_one_table;
    unique_ptr<uint8_t[]> edge_mid_table;
    unique_ptr<uint8_t[]> corner_mid_table;
    unique_ptr<uint8_t[]> corner_edge_table;

    bool load(const char *filename, unique_ptr<uint8_t[]> &table, size_t size)
    {
        ifstream file(filename, ios::binary | ios::ate);
        if (!file || file.tellg() != streampos(size)) return false;
        table.reset(new uint8_t[size]);
        file.seekg(0);
        return bool(file.read(reinterpret_cast<char *>(table.get()), static_cast<streamsize>(size)));
    }

    int phase_two_distance(const uint8_t *table, size_t index)
    {
        size_t bit = index * 5;
        size_t byte = bit / 8;
        unsigned value = table[byte] | (unsigned(table[byte + 1]) << 8);
        return (value >> (bit % 8)) & 31;
    }
}

bool load_pruning_tables()
{
    const auto &sizes = cube_symmetry::phase_two_table_sizes;
    if (!filesystem::exists("pruning_tables/phase_one_symmetry_v1.bin") ||
        !filesystem::exists("pruning_tables/phase_two_symmetry_v1.bin") ||
        !load(phase_one_symmetry::pruner_filename, phase_one_table, phase_one_symmetry::packed_size) ||
        !load("pruning_tables/phase_two_edge_mid_sym5.bin", edge_mid_table, phase_two_packed_size(sizes[0])) ||
        !load("pruning_tables/phase_two_corner_mid_sym5.bin", corner_mid_table, phase_two_packed_size(sizes[1])) ||
        !load("pruning_tables/phase_two_corner_edge_sym5.bin", corner_edge_table, phase_two_packed_size(sizes[2])))
        return false;

    phase_one_symmetry::initialize();
    cube_symmetry::initialize();
    return true;
}

int phase_one_distance(size_t index)
{
    return (phase_one_table[index / 2] >> ((index % 2) * 4)) & 15;
}

int phase_two_edge_mid_distance(size_t index) { return phase_two_distance(edge_mid_table.get(), index); }
int phase_two_corner_mid_distance(size_t index) { return phase_two_distance(corner_mid_table.get(), index); }
int phase_two_corner_edge_distance(size_t index) { return phase_two_distance(corner_edge_table.get(), index); }
