#pragma once
#include <cstddef>

constexpr std::size_t phase_two_packed_size(std::size_t entries)
{
    // One extra byte lets a lookup always read two bytes.
    return (entries * 5 + 7) / 8 + 1;
}

bool load_phase_one_pruner_table();
bool load_phase_two_pruner_tables();
bool phase_two_tables_use_symmetry();
int phase_one_distance(std::size_t index);
int phase_two_edge_mid_distance(std::size_t index);
int phase_two_corner_mid_distance(std::size_t index);
int phase_two_corner_edge_distance(std::size_t index);
