#include "pruning_tables.h"
#include "../phase_one/phase_one_symetries.h"
#include "../phase_two/phase_two_symetries.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>

using namespace std;

namespace
{
    unique_ptr<uint8_t[]> phase_one_table;
    unique_ptr<uint8_t[]> edge_mid_table;
    unique_ptr<uint8_t[]> corner_mid_table;
    unique_ptr<uint8_t[]> corner_edge_table;
    bool phase_two_is_reduced = false;
    bool phase_two_is_packed = false;

    bool load(const char *filename, unique_ptr<uint8_t[]> &table, size_t size)
    {
        if (table)
            return true;
        ifstream file(filename, ios::binary | ios::ate);
        if (!file || file.tellg() != streampos(size))
        {
            cout << "Missing or incorrect-size " << filename << '\n';
            return false;
        }
        // The file fills every byte, so there is no initial fill with 0 or 255.
        unique_ptr<uint8_t[]> loaded(new uint8_t[size]);
        file.seekg(0);
        file.read(reinterpret_cast<char *>(loaded.get()), static_cast<streamsize>(size));
        if (!file)
        {
            cout << "Reading " << filename << " failed\n";
            return false;
        }
        table = move(loaded);
        return true;
    }

    bool load_phase_two_set(const char *edge_mid, const char *corner_mid, const char *corner_edge,
                            const array<size_t, 3> &sizes)
    {
        unique_ptr<uint8_t[]> edge_mid_data, corner_mid_data, corner_edge_data;
        if (!load(edge_mid, edge_mid_data, sizes[0]) ||
            !load(corner_mid, corner_mid_data, sizes[1]) ||
            !load(corner_edge, corner_edge_data, sizes[2]))
            return false;

        edge_mid_table = move(edge_mid_data);
        corner_mid_table = move(corner_mid_data);
        corner_edge_table = move(corner_edge_data);
        return true;
    }

    int phase_two_distance(const uint8_t *table, size_t index)
    {
        if (!phase_two_is_packed)
            return table[index];
        size_t bit = index * 5;
        size_t byte = bit / 8;
        unsigned value = table[byte] | (unsigned(table[byte + 1]) << 8);
        return (value >> (bit % 8)) & 31;
    }
}

bool load_phase_one_pruner_table()
{
    if (!load(phase_one_symmetry::pruner_filename, phase_one_table, phase_one_symmetry::packed_size))
    {
        cout << "Run the solver with --generate-phase-one to build the reduced table.\n";
        return false;
    }
    if (!phase_one_symmetry::initialize())
    {
        cout << "Could not initialize phase-one symmetry indexes\n";
        return false;
    }
    return true;
}

bool load_phase_two_pruner_tables()
{
    if (edge_mid_table && corner_mid_table && corner_edge_table)
        return true;

    const auto &sizes = cube_symmetry::phase_two_table_sizes;
    constexpr const char *packed_edge_mid = "pruning_tables/phase_two_edge_mid_sym5.bin";
    constexpr const char *packed_corner_mid = "pruning_tables/phase_two_corner_mid_sym5.bin";
    constexpr const char *packed_corner_edge = "pruning_tables/phase_two_corner_edge_sym5.bin";
    if (filesystem::exists(packed_edge_mid) && filesystem::exists(packed_corner_mid) &&
        filesystem::exists(packed_corner_edge) &&
        load_phase_two_set(packed_edge_mid, packed_corner_mid, packed_corner_edge,
                           {phase_two_packed_size(sizes[0]), phase_two_packed_size(sizes[1]),
                            phase_two_packed_size(sizes[2])}))
    {
        phase_two_is_packed = true;
        phase_two_is_reduced = true;
        cube_symmetry::initialize();
        return true;
    }

    constexpr const char *reduced_edge_mid = "pruning_tables/phase_two_edge_mid_sym.bin";
    constexpr const char *reduced_corner_mid = "pruning_tables/phase_two_corner_mid_sym.bin";
    constexpr const char *reduced_corner_edge = "pruning_tables/phase_two_corner_edge_sym.bin";
    if (filesystem::exists(reduced_edge_mid) && filesystem::exists(reduced_corner_mid) &&
        filesystem::exists(reduced_corner_edge) &&
        load_phase_two_set(reduced_edge_mid, reduced_corner_mid, reduced_corner_edge, sizes))
    {
        phase_two_is_reduced = true;
        cube_symmetry::initialize();
        return true;
    }

    return load_phase_two_set("pruning_tables/phase_two_edge_mid.bin",
                              "pruning_tables/phase_two_corner_mid.bin",
                              "pruning_tables/phase_two_corner_edge.bin",
                              {967'680, 967'680, 1'625'702'400});
}

bool phase_two_tables_use_symmetry()
{
    return phase_two_is_reduced;
}

int phase_one_distance(size_t index)
{
    return (phase_one_table[index / 2] >> ((index % 2) * 4)) & 15;
}

int phase_two_edge_mid_distance(size_t index)
{
    return phase_two_distance(edge_mid_table.get(), index);
}

int phase_two_corner_mid_distance(size_t index)
{
    return phase_two_distance(corner_mid_table.get(), index);
}

int phase_two_corner_edge_distance(size_t index)
{
    return phase_two_distance(corner_edge_table.get(), index);
}
