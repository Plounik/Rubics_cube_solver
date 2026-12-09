#pragma once

#include <cstddef>
#include <cstdint>
#include "../phase_two/phase_two_symetries.h"

namespace phase_one_symmetry
{
    using cube_symmetry::symmetry_count;
    using cube_symmetry::face_symmetry;
    using cube_symmetry::corner_symmetry;
    using cube_symmetry::edge_symmetry;

    constexpr int corner_count = 2187;
    constexpr int edge_count = 2048;
    constexpr int middle_count = 495;
    constexpr int edge_middle_count = edge_count * middle_count;
    constexpr int class_count = 64'430;
    constexpr std::size_t entry_count = std::size_t(class_count) * corner_count;
    constexpr std::size_t packed_size = (entry_count + 1) / 2;
    constexpr const char *pruner_filename = "pruning_tables/phase_one_pruner_sym4.bin";

    // Generator format: two bits per corner, one bit per edge for flips or membership.
    uint16_t unpack_corner(int index);
    uint16_t unpack_edge(int index);
    uint16_t unpack_mid(int index);
    int compact_corner(uint16_t pos);
    int compact_edge(uint16_t pos);
    int compact_mid(uint16_t pos);

    constexpr int get_edge_middle_index(int edge, int mid)
    {
        return edge * middle_count + mid;
    }

    void initialize();
    void generate();
    // Call initialize() before looking up or decoding a pruning index.
    std::size_t get_index(int corner, int edge, int mid);
    void decode_index(std::size_t index, int &corner, int &edge, int &mid);
}
