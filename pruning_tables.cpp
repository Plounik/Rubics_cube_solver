#include "pruning_tables.h"
#include <cstdint>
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
}

bool load_phase_one_pruner_table()
{
    return load("pruning_tables/phase_one_pruner_table.bin", phase_one_table, 1'108'546'560);
}

bool load_phase_two_pruner_tables()
{
    return load("pruning_tables/phase_two_edge_mid.bin", edge_mid_table, 967'680)
        && load("pruning_tables/phase_two_corner_mid.bin", corner_mid_table, 967'680)
        && load("pruning_tables/phase_two_corner_edge.bin", corner_edge_table, 1'625'702'400);
}

int phase_one_distance(size_t index)
{
    return (phase_one_table[index / 2] >> ((index % 2) * 4)) & 15;
}

int phase_two_edge_mid_distance(size_t index)
{
    return edge_mid_table[index];
}

int phase_two_corner_mid_distance(size_t index)
{
    return corner_mid_table[index];
}

int phase_two_corner_edge_distance(size_t index)
{
    return corner_edge_table[index];
}
