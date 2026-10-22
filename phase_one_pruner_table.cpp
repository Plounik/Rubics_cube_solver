#include <iostream>
#include <cstdint>
#include "phase_one_pruner_table.h"
#include <algorithm>
#include <vector>
#include <fstream>
#include <filesystem>

using namespace std;

namespace
{
    int compact_edge(uint16_t pos);
    size_t get_index(int corner, int edge, int mid);

    vector<uint8_t> phase_one_pruner_table(1'108'546'560, 0xFF);

    int solved_corner = 0;
    int solved_edge = 0;
    int solved_edge_pos = compact_edge(0b0'0'0'0'1'1'1'1'0'0'0'0);

    int middle_layer_moves[495][18];
    int edge_moves[2048][18];
    int corner_moves[2187][18];

    int U[3][8][2];
    int F[3][8][2];
    int R[3][8][2];
    int D[3][8][2];
    int B[3][8][2];
    int L[3][8][2];

    int (*face1[6])[8][2] = {U, F, R, D, B, L};
    uint16_t masks[6][2];
    uint16_t c_masks[6][2];

    void tables();
    uint16_t turn_piece(uint16_t pos, int p0[2], int p1[2], int p2[2], int p3[2], uint16_t mask,
                        int multi);
    void turn_corner(int move, int index, uint16_t *corner);
    void turn_edge(int move, int index, uint16_t *edge);
    void turn_mid(int move, int index, uint16_t *edge);

    int choose(int n, int k);
    int compact_corner(uint16_t pos);

    void edge_table()
    {
        uint16_t mask = (0b1 << 11) - 1;

        for (uint16_t index = 0; index < 2048; ++index)
        {
            uint16_t pos = index;
            pos += (__popcnt16(pos) % 2 == 0) ? 0 : (0b1 << 11);

            for (int move = 0; move < 18; ++move)
            {
                uint16_t pos_copy = pos;
                turn_edge(move / 3, move % 3, &pos_copy);
                edge_moves[index][move] = pos_copy & mask;
            }
        }
    }

    void middle_layer_table()
    {
        for (int a = 0; a < 9; ++a)
        {
            for (int b = a + 1; b < 10; ++b)
            {
                for (int c = b + 1; c < 11; ++c)
                {
                    for (int d = c + 1; d < 12; ++d)
                    {
                        uint16_t pos = (1 << a) | (1 << b) | (1 << c) | (1 << d);
                        int index = compact_edge(pos);

                        for (int move = 0; move < 18; ++move)
                        {
                            uint16_t pos_copy = pos;
                            turn_mid(move / 3, move % 3, &pos_copy);

                            middle_layer_moves[index][move] = compact_edge(pos_copy);
                        }
                    }
                }
            }
        }
    }

    void corner_table()
    {
        int weights[7] = {1, 2, 1, 2, 2, 1, 2};

        for (int index = 0; index < 2187; ++index)
        {
            int c_index = index;
            uint16_t pos = 0;
            int modulo = 0;

            for (int i = 0; i < 7; ++i)
            {
                modulo += (c_index % 3) * weights[6 - i];
                pos = (pos << 2) + (c_index % 3);
                c_index /= 3;
            }

            pos |= ((3 - modulo % 3) % 3) << 14;

            for (int move = 0; move < 18; ++move)
            {
                uint16_t pos_copy = pos;
                turn_corner(move / 3, move % 3, &pos_copy);

                corner_moves[index][move] = compact_corner(pos_copy);
            }
        }
    }

    void tables()
    {
        int faces[6][8] = {
            {0, 1, 2, 3, 0, 1, 2, 3},
            {0, 4, 5, 1, 0, 4, 8, 5},
            {0, 3, 7, 4, 3, 7, 11, 4},
            {4, 7, 6, 5, 8, 11, 10, 9},
            {3, 2, 6, 7, 2, 6, 10, 7},
            {1, 5, 6, 2, 1, 5, 9, 6}
        };

        for (int i = 0; i < 6; ++i)
        {
            auto [c0, c1, c2, c3, e0, e1, e2, e3] = faces[i];

            int d = -1;

            int c[4] = {c0, c1, c2, c3};
            int e[4] = {e0, e1, e2, e3};

            uint16_t c_mask;
            for (int j = 0; j < 3; ++j)
            {
                c_mask = 0;
                for (int k = 0; k < 4; ++k)
                {
                    int next = (k + 2 - d) % 4;
                    face1[i][j][k][0] = c[k] * 2;
                    face1[i][j][k][1] = c[next] * 2;

                    face1[i][j][k + 4][0] = e[k];
                    face1[i][j][k + 4][1] = e[next];
                    c_mask |= uint16_t{1} << (c[k] * 2);
                }
                d += 2;
                d %= 3;
            }
            c_masks[i][0] = c_mask;
            c_masks[i][1] = c_mask << 1;
            uint16_t mask_c = (uint16_t{1} << 16) - 1;
            uint16_t mask_e = (uint16_t{1} << 12) - 1;
            for (int k = 0; k < 4; ++k)
            {
                mask_c &= ~(uint16_t{3} << c[k] * 2);
                mask_e &= ~(uint16_t{1} << e[k]);
            }
            masks[i][0] = mask_c;
            masks[i][1] = mask_e;
        }
    }

    void look_for_depth(int depth)
    {
        constexpr size_t entry_count = size_t(2187) * 2048 * 495;

        for (size_t index = 0; index < entry_count; ++index)
        {
            size_t byte_index = index / 2;
            int shift = (index % 2) * 4;

            int distance = (phase_one_pruner_table[byte_index] >> shift) & 15;

            if (distance == depth)
            {
                int corner = int(index / (2048 * 495));
                int edge = int((index / 495) % 2048);
                int mid = int(index % 495);

                for (int move = 0; move < 18; ++move)
                {
                    int corner_copy = corner_moves[corner][move];
                    int edge_copy = edge_moves[edge][move];
                    int mid_copy = middle_layer_moves[mid][move];
                    size_t next_index = get_index(corner_copy, edge_copy, mid_copy);
                    size_t next_byte = next_index / 2;
                    int next_shift = (next_index % 2) * 4;

                    int stored = (phase_one_pruner_table[next_byte] >> next_shift) & 15;

                    if (stored == 15)
                    {
                        phase_one_pruner_table[next_byte] =
                            uint8_t((phase_one_pruner_table[next_byte] & ~(15 << next_shift)) |
                                    ((depth + 1) << next_shift));
                    }
                }
            }
        }
    }

    void build_phase_one_pruner_table(int max_depth)
    {
        fill(phase_one_pruner_table.begin(), phase_one_pruner_table.end(), uint8_t{0xFF});

        size_t index = get_index(solved_corner, solved_edge, solved_edge_pos);
        size_t byte_index = index / 2;
        int shift = (index % 2) * 4;

        phase_one_pruner_table[byte_index] =
            uint8_t(phase_one_pruner_table[byte_index] & ~(15 << shift));

        for (int depth = 0; depth < max_depth; ++depth)
        {
            look_for_depth(depth);
        }
    }

    size_t get_index(int corner, int edge, int mid)
    {
        return (size_t(corner) * 2048 + edge) * 495 + mid;
    }

    uint16_t turn_piece(uint16_t pos, int p0[2], int p1[2], int p2[2], int p3[2], uint16_t mask,
                        int multi)
    {
        uint8_t m = (1 << multi) - 1;
        int *P[4] = {p0, p1, p2, p3};
        uint16_t V[4];
        for (int i = 0; i < 4; ++i)
        {
            V[i] = ((pos >> (P[i])[0]) & m) << P[i][1];
        }
        return ((pos & mask) | V[0] | V[1] | V[2] | V[3]);
    }

    void turn_edge(int move, int index, uint16_t *edge)
    {
        auto &[c0, c1, c2, c3, e0, e1, e2, e3] = face1[move][index];
        *edge = turn_piece(*edge, e0, e1, e2, e3, masks[move][1], 1);
        if (index != 2)
        {
            if (move == 1)
                *edge ^= 0b000100110001;
            else if (move == 4)
                *edge ^= 0b010011000100;
        }
    }

    void turn_mid(int move, int index, uint16_t *edge)
    {
        auto &[c0, c1, c2, c3, e0, e1, e2, e3] = face1[move][index];
        *edge = turn_piece(*edge, e0, e1, e2, e3, masks[move][1], 1);
    }

    void turn_corner(int move, int index, uint16_t *corner)
    {
        auto &[c0, c1, c2, c3, e0, e1, e2, e3] = face1[move][index];
        *corner = turn_piece(*corner, c0, c1, c2, c3, masks[move][0], 2);
        uint16_t low_mask = c_masks[move][0];
        uint16_t high_mask = c_masks[move][1];
        if (index != 2)
        {
            switch (move % 3)
            {
            case 0:
            {
                uint16_t low_bits = *corner & low_mask;
                uint16_t high_bits = *corner & high_mask;

                *corner = (*corner & ~(low_mask | high_mask)) | (low_bits << 1) | (high_bits >> 1);
                break;
            }

            case 1:
                *corner ^= (~*corner & low_mask) << 1;
                break;

            case 2:
                *corner ^= (~*corner & high_mask) >> 1;
                break;
            }
        }
    }

    int choose(int n, int k)
    {
        if (k > n)
            return 0;

        int result = 1;
        for (int i = 1; i <= k; ++i)
            result = result * (n - i + 1) / i;

        return result;
    }

    int compact_corner(uint16_t pos)
    {
        int index = 0;
        for (int i = 0; i < 7; ++i)
        {
            int orientation = (pos >> (i * 2)) & 3;
            index = index * 3 + orientation;
        }
        return index;
    }

    int compact_edge(uint16_t pos)
    {
        int index = 0;
        int found = 0;

        for (int k = 0; k < 12; ++k)
        {
            if (pos & (1 << k))
            {
                ++found;
                index += choose(k, found);
            }
        }

        return index;
    }
}

void generate_phase_one_pruner_table()
{
    filesystem::create_directories("pruning_tables");
    tables();
    edge_table();
    middle_layer_table();
    corner_table();
    build_phase_one_pruner_table(12);

    ofstream file("pruning_tables/phase_one_pruner_table.bin", ios::binary);
    if (!file)
    {
        cout << "Could not create the file\n";
        return;
    }

    file.write(reinterpret_cast<const char *>(phase_one_pruner_table.data()),
               static_cast<streamsize>(phase_one_pruner_table.size()));
    file.close();

    if (!file)
    {
        cout << "Writing failed\n";
        return;
    }

    cout << "Saved " << phase_one_pruner_table.size() << " bytes to pruning_tables/phase_one_pruner_table.bin\n";
}
