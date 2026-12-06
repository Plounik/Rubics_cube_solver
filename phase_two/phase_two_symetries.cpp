#include "phase_two_symetries.h"
#include "../shared/symmetry_cache.h"

#include <limits>
#include <algorithm>
namespace cube_symmetry
{
    // The first row is identity. Rows 1-3 are U-D rotations.
    // The next groups add the existing mirror and front-back half-turn.
    const uint8_t face_symmetry[symmetry_count][6] = {
        {0, 1, 2, 3, 4, 5},
        {0, 2, 4, 3, 5, 1},
        {0, 4, 5, 3, 1, 2},
        {0, 5, 1, 3, 2, 4},
        {0, 1, 5, 3, 4, 2},
        {0, 2, 1, 3, 5, 4},
        {0, 4, 2, 3, 1, 5},
        {0, 5, 4, 3, 2, 1},
        {3, 1, 5, 0, 4, 2},
        {3, 2, 1, 0, 5, 4},
        {3, 4, 2, 0, 1, 5},
        {3, 5, 4, 0, 2, 1},
        {3, 1, 2, 0, 4, 5},
        {3, 2, 4, 0, 5, 1},
        {3, 4, 5, 0, 1, 2},
        {3, 5, 1, 0, 2, 4},
    };

    // Each column is the old corner number. Its value is the new number.
    const uint8_t corner_symmetry[symmetry_count][8] = {
        {0, 1, 2, 3, 4, 5, 6, 7},
        {3, 0, 1, 2, 7, 4, 5, 6},
        {2, 3, 0, 1, 6, 7, 4, 5},
        {1, 2, 3, 0, 5, 6, 7, 4},
        {1, 0, 3, 2, 5, 4, 7, 6},
        {0, 3, 2, 1, 4, 7, 6, 5},
        {3, 2, 1, 0, 7, 6, 5, 4},
        {2, 1, 0, 3, 6, 5, 4, 7},
        {5, 4, 7, 6, 1, 0, 3, 2},
        {4, 7, 6, 5, 0, 3, 2, 1},
        {7, 6, 5, 4, 3, 2, 1, 0},
        {6, 5, 4, 7, 2, 1, 0, 3},
        {4, 5, 6, 7, 0, 1, 2, 3},
        {7, 4, 5, 6, 3, 0, 1, 2},
        {6, 7, 4, 5, 2, 3, 0, 1},
        {5, 6, 7, 4, 1, 2, 3, 0},
    };

    // Each column is the old edge number. Its value is the new number.
    const uint8_t edge_symmetry[symmetry_count][12] = {
        {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11},
        {3, 0, 1, 2, 7, 4, 5, 6, 11, 8, 9, 10},
        {2, 3, 0, 1, 6, 7, 4, 5, 10, 11, 8, 9},
        {1, 2, 3, 0, 5, 6, 7, 4, 9, 10, 11, 8},
        {0, 3, 2, 1, 5, 4, 7, 6, 8, 11, 10, 9},
        {3, 2, 1, 0, 4, 7, 6, 5, 11, 10, 9, 8},
        {2, 1, 0, 3, 7, 6, 5, 4, 10, 9, 8, 11},
        {1, 0, 3, 2, 6, 5, 4, 7, 9, 8, 11, 10},
        {8, 11, 10, 9, 5, 4, 7, 6, 0, 3, 2, 1},
        {11, 10, 9, 8, 4, 7, 6, 5, 3, 2, 1, 0},
        {10, 9, 8, 11, 7, 6, 5, 4, 2, 1, 0, 3},
        {9, 8, 11, 10, 6, 5, 4, 7, 1, 0, 3, 2},
        {8, 9, 10, 11, 4, 5, 6, 7, 0, 1, 2, 3},
        {11, 8, 9, 10, 7, 4, 5, 6, 3, 0, 1, 2},
        {10, 11, 8, 9, 6, 7, 4, 5, 2, 3, 0, 1},
        {9, 10, 11, 8, 5, 6, 7, 4, 1, 2, 3, 0},
    };

    uint64_t unpack(int index, int count)
    {
        int available[8] = {0, 1, 2, 3, 4, 5, 6, 7};
        constexpr int factorial[8] = {1, 1, 2, 6, 24, 120, 720, 5040};
        uint64_t pos = 0;

        for (int i = 0; i < count; ++i)
        {
            int weight = factorial[count - i - 1];
            int selected = index / weight;
            index %= weight;
            pos |= uint64_t(available[selected]) << (3 * i);
            for (int j = selected; j < count - i - 1; ++j)
                available[j] = available[j + 1];
        }
        return pos;
    }

    int pack(uint64_t pos, int count)
    {
        int index = 0;
        for (int i = 0; i < count; ++i)
        {
            index *= count - i;
            for (int j = i + 1; j < count; ++j)
                index += ((pos >> (3 * j)) & 7) < ((pos >> (3 * i)) & 7);
        }
        return index;
    }

    uint64_t expand_corner(uint64_t pos)
    {
        uint64_t expanded = 0;
        for (int i = 0; i < 8; ++i)
        {
            uint64_t piece = (pos >> (3 * i)) & 0b111;
            expanded |= piece << (5 * i);
        }
        return expanded;
    }

    uint64_t compact_corner(uint64_t pos)
    {
        uint64_t compacted = 0;
        for (int i = 0; i < 8; ++i)
        {
            uint64_t piece = (pos >> (5 * i)) & 0b111;
            compacted |= piece << (3 * i);
        }
        return compacted;
    }

    uint64_t expand_edge(uint64_t pos)
    {
        uint64_t expanded = 0;
        for (int i = 0; i < 8; ++i)
        {
            uint64_t piece = (pos >> (3 * i)) & 0b111;
            int slot = i < 4 ? i : i + 4;
            if (piece >= 4)
                piece += 4;
            expanded |= piece << (5 * slot);
        }
        for (int slot = 4; slot < 8; ++slot)
            expanded |= uint64_t(slot) << (5 * slot);
        return expanded;
    }

    uint64_t compact_edge(uint64_t pos)
    {
        uint64_t compacted = 0;
        for (int i = 0; i < 8; ++i)
        {
            int slot = i < 4 ? i : i + 4;
            uint64_t piece = (pos >> (5 * slot)) & 0b1111;
            if (piece >= 8)
                piece -= 4;
            compacted |= piece << (3 * i);
        }
        return compacted;
    }

    bool transform(uint64_t *corner, uint64_t *edge, int symmetry)
    {
        if ((corner == nullptr && edge == nullptr) ||
            (corner != nullptr && corner == edge) ||
            symmetry < 0 || symmetry >= symmetry_count)
            return false;

        uint64_t transformed_corner = 0;
        uint64_t transformed_edge = 0;

        // A quarter rotation exchanges the two side axes used by corner orientation.
        bool swap_corner_axes = face_symmetry[symmetry][1] == 2 ||
                                face_symmetry[symmetry][1] == 5;

        if (corner != nullptr)
        {
            for (int slot = 0; slot < 8; ++slot)
            {
                uint64_t piece = (*corner >> (slot * 5)) & 31;
                if (swap_corner_axes)
                {
                    uint64_t low_bit = piece & 8;
                    uint64_t high_bit = piece & 16;
                    piece = (piece & ~uint64_t{24}) | (low_bit << 1) | (high_bit >> 1);
                }
                transformed_corner |= piece << (corner_symmetry[symmetry][slot] * 5);
            }
        }

        if (edge != nullptr)
        {
            for (int slot = 0; slot < 12; ++slot)
            {
                uint64_t piece = (*edge >> (slot * 5)) & 31;
                if (swap_corner_axes && slot >= 4 && slot <= 7)
                    piece ^= 16;
                int piece_number = piece & 0b1111;
                if (swap_corner_axes && piece_number >= 4 && piece_number <= 7)
                    piece ^= 16;
                transformed_edge |= piece << (edge_symmetry[symmetry][slot] * 5);
            }

            uint64_t transformed_edge_copy = transformed_edge;
            for (int edge_iter = 0; edge_iter < 12; ++edge_iter)
            {
                for (int i = 0; i < 12; ++i)
                {
                    uint8_t bits = (transformed_edge_copy >> (5 * i)) & 0b1111;
                    if (bits == edge_iter)
                    {
                        transformed_edge = (transformed_edge & ~(uint64_t{0b1111} << 5 * i)) | (uint64_t{cube_symmetry::edge_symmetry[symmetry][edge_iter]} << (5 * i));
                    }
                }
            }
            *edge = transformed_edge;
        }

        if (corner != nullptr)
        {
            uint64_t transformed_corner_copy = transformed_corner;

            for (int corner_iter = 0; corner_iter < 8; ++corner_iter)
            {
                for (int i = 0; i < 8; ++i)
                {
                    uint8_t bits = (transformed_corner_copy >> (5 * i)) & 0b111;
                    if (bits == corner_iter)
                    {
                        transformed_corner = (transformed_corner & ~(uint64_t{0b0111} << 5 * i)) | (uint64_t{cube_symmetry::corner_symmetry[symmetry][corner_iter]} << (5 * i));
                    }
                }
            }
            *corner = transformed_corner;
        }
        return true;
    }

    bool build_symmetry_maps()
    {
        return true;
    }

    bool add_symmetry_class(int coordinate, const int transformed[symmetry_count],
                            std::vector<uint16_t> &class_id, std::vector<uint8_t> &symmetry,
                            std::size_t &class_count)
    {
        if (transformed[0] != coordinate)
            return false;

        int representative = coordinate;
        int selected = 0;
        for (int s = 1; s < symmetry_count; ++s)
        {
            int value = transformed[s];
            if (value < 0 || std::size_t(value) >= class_id.size())
                return false;
            if (value < representative)
            {
                representative = value;
                selected = s;
            }
        }

        if (representative == coordinate)
        {
            if (class_count > std::numeric_limits<uint16_t>::max())
                return false;
            class_id[coordinate] = uint16_t(class_count++);
        }
        else
            class_id[coordinate] = class_id[representative];
        symmetry[coordinate] = uint8_t(selected);
        return true;
    }

    static uint16_t corner_pos_symetry_table[40320][symmetry_count];
    static uint16_t corner_symmetry_class[40320];
    static uint8_t best_corner_symmetry[40320];

    static void create_corner_pos_symetry_table()
    {
        uint16_t class_count = 0;
        for (int index = 0; index < 40320; ++index)
        {
            uint64_t position = cube_symmetry::unpack(index, 8);
            position = cube_symmetry::expand_corner(position);
            for (int symmetry = 0; symmetry < 16; ++symmetry)
            {
                uint64_t position_copy = position;
                if (cube_symmetry::transform(&position_copy, nullptr, symmetry))
                {
                    int new_index = cube_symmetry::pack(cube_symmetry::compact_corner(position_copy), 8);
                    corner_pos_symetry_table[index][symmetry] = uint16_t(new_index);
                }
            }
            const uint16_t *list = corner_pos_symetry_table[index];
            const uint16_t *smallest = std::min_element(list, list + symmetry_count);
            best_corner_symmetry[index] = uint8_t(smallest - list);
            if (*smallest == index)
                corner_symmetry_class[index] = class_count++;
            else
                corner_symmetry_class[index] = corner_symmetry_class[*smallest];
        }
    }

    int get_index_from_corner(uint64_t corner, int symmetry)
    {
        if (symmetry < 0 || symmetry >= symmetry_count)
            return -1;

        initialize();
        int corner_index = pack(compact_corner(corner), 8);
        return corner_pos_symetry_table[corner_index][symmetry];
    }

    static uint8_t best_edge_symmetry[40320];
    static uint16_t edge_symmetry_class[40320];

    static void create_edge_pos_symetry_table()
    {
        uint16_t class_count = 0;
        for (int index = 0; index < 40320; ++index)
        {
            int list[symmetry_count];
            uint64_t position = expand_edge(unpack(index, 8));
            for (int symmetry = 0; symmetry < symmetry_count; ++symmetry)
            {
                uint64_t position_copy = position;
                transform(nullptr, &position_copy, symmetry);
                list[symmetry] = pack(compact_edge(position_copy), 8);
            }
            const int *smallest = std::min_element(list, list + symmetry_count);
            best_edge_symmetry[index] = uint8_t(smallest - list);
            if (*smallest == index)
                edge_symmetry_class[index] = class_count++;
            else
                edge_symmetry_class[index] = edge_symmetry_class[*smallest];
        }
    }

    int get_index_from_edge(uint64_t edge, int symmetry)
    {
        if (symmetry < 0 || symmetry >= symmetry_count)
            return -1;

        transform(nullptr, &edge, symmetry);
        return pack(compact_edge(edge), 8);
    }

    int get_best_edge_symmetry(uint64_t edge)
    {
        initialize();
        return best_edge_symmetry[pack(compact_edge(edge), 8)];
    }

    static uint8_t middle_pos_symetry_table[24][symmetry_count];

    static uint64_t compact_middle(uint64_t edge)
    {
        uint64_t compacted = 0;
        for (int i = 0; i < 4; ++i)
        {
            uint64_t piece = (edge >> (5 * (i + 4))) & 0b11;
            compacted |= piece << (3 * i);
        }
        return compacted;
    }

    static void create_middle_pos_symetry_table()
    {
        for (int index = 0; index < 24; ++index)
        {
            uint64_t pieces = unpack(index, 4);
            uint64_t position = expand_edge(unpack(0, 8));
            for (int i = 0; i < 4; ++i)
            {
                uint64_t piece = ((pieces >> (3 * i)) & 0b111) + 4;
                int shift = 5 * (i + 4);
                position = (position & ~(uint64_t{31} << shift)) | (piece << shift);
            }

            for (int symmetry = 0; symmetry < symmetry_count; ++symmetry)
            {
                uint64_t position_copy = position;
                transform(nullptr, &position_copy, symmetry);
                middle_pos_symetry_table[index][symmetry] = uint8_t(pack(compact_middle(position_copy), 4));
            }
        }
    }

    void initialize()
    {
        static const bool ready = []
        {
            constexpr const char *filename = "pruning_tables/phase_two_symmetry_v1.bin";
            if (!symmetry_cache::load(filename, corner_pos_symetry_table, corner_symmetry_class,
                                      best_corner_symmetry, best_edge_symmetry, edge_symmetry_class,
                                      middle_pos_symetry_table))
            {
                create_corner_pos_symetry_table();
                create_edge_pos_symetry_table();
                create_middle_pos_symetry_table();
                symmetry_cache::save(filename, corner_pos_symetry_table, corner_symmetry_class,
                                     best_corner_symmetry, best_edge_symmetry, edge_symmetry_class,
                                     middle_pos_symetry_table);
            }
            return true;
        }();
        (void)ready;
    }

    int get_index_from_mid(uint64_t edge, int symmetry)
    {
        if (symmetry < 0 || symmetry >= symmetry_count)
            return -1;

        initialize();
        int middle_index = pack(compact_middle(edge), 4);
        return middle_pos_symetry_table[middle_index][symmetry];
    }

    std::array<std::size_t, 3> symmetry_phase_2_indices(int corner_index, int edge_index, int middle_index)
    {
        initialize();

        int edge_symmetry_index = best_edge_symmetry[edge_index];
        int transformed_corner = corner_pos_symetry_table[corner_index][edge_symmetry_index];
        int middle_for_edge = middle_pos_symetry_table[middle_index][edge_symmetry_index];
        int corner_symmetry_index = best_corner_symmetry[corner_index];
        int middle_for_corner = middle_pos_symetry_table[middle_index][corner_symmetry_index];

        std::size_t edge_class = edge_symmetry_class[edge_index];
        std::size_t corner_class = corner_symmetry_class[corner_index];
        return {edge_class * 24 + middle_for_edge,
                corner_class * 24 + middle_for_corner,
                edge_class * 40320 + transformed_corner};
    }

    std::array<std::size_t, 3> symmetry_phase_2(uint64_t corner, uint64_t edge)
    {
        return symmetry_phase_2_indices(pack(compact_corner(corner), 8),
                                        pack(compact_edge(edge), 8),
                                        pack(compact_middle(edge), 4));
    }

}
