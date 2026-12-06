#include "phase_one_symetries.h"
#include "../shared/symmetry_cache.h"
#include <algorithm>
#include <intrin.h>

using namespace std;

namespace phase_one_symmetry
{
    namespace
    {
        uint16_t edge_middle_class_id[edge_middle_count];
        uint16_t edge_middle_symmetries[edge_middle_count];
        int edge_middle_representative[class_count];
        uint16_t corner_orientation_symmetry[corner_count][symmetry_count];

        int choose(int n, int k)
        {
            if (k > n)
                return 0;
            int result = 1;
            for (int i = 1; i <= k; ++i)
                result = result * (n - i + 1) / i;
            return result;
        }

        bool transform_corner(uint16_t &corner, int symmetry)
        {
            bool swap_axes = face_symmetry[symmetry][1] == 2 ||
                             face_symmetry[symmetry][1] == 5;
            uint16_t transformed = 0;

            for (int slot = 0; slot < 8; ++slot)
            {
                int orientation = (corner >> (slot * 2)) & 3;
                if (swap_axes)
                    orientation = ((orientation & 1) << 1) | ((orientation & 2) >> 1);

                int destination = corner_symmetry[symmetry][slot];
                transformed |= uint16_t(orientation << (destination * 2));
            }

            corner = transformed;
            return true;
        }

        bool transform_edge_middle(uint16_t &edge, uint16_t &mid, int symmetry)
        {
            bool swap_axes = face_symmetry[symmetry][1] == 2 ||
                             face_symmetry[symmetry][1] == 5;
            if (swap_axes)
            {
                for (int slot = 0; slot < 12; ++slot)
                {
                    if (mid & (1u << slot))
                        edge ^= uint16_t(1u << slot);
                }

                constexpr uint16_t middle_slots = 0b0000'1111'0000;
                uint16_t middle_bits = edge & middle_slots;
                edge = uint16_t((edge & ~middle_slots) | (~middle_bits & middle_slots));
            }

            uint16_t transformed_edge = 0;
            uint16_t transformed_mid = 0;
            for (int slot = 0; slot < 12; ++slot)
            {
                int destination = edge_symmetry[symmetry][slot];
                transformed_edge |= uint16_t(((edge >> slot) & 1) << destination);
                transformed_mid |= uint16_t(((mid >> slot) & 1) << destination);
            }

            edge = transformed_edge;
            mid = transformed_mid;
            return true;
        }
    }

    uint16_t unpack_corner(int index)
    {
        constexpr int weights[7] = {1, 2, 1, 2, 2, 1, 2};
        uint16_t pos = 0;
        int modulo = 0;
        for (int i = 6; i >= 0; --i)
        {
            int orientation = index % 3;
            pos = uint16_t((pos << 2) | orientation);
            modulo += orientation * weights[i];
            index /= 3;
        }
        return uint16_t(pos | (((3 - modulo % 3) % 3) << 14));
    }

    uint16_t unpack_edge(int index)
    {
        int parity = 0;
        for (int i = 0; i < 11; ++i)
            parity ^= (index >> i) & 1;
        return uint16_t(index | (parity << 11));
    }

    uint16_t unpack_mid(int index)
    {
        uint16_t pos = 0;
        int slot = 11;
        for (int found = 4; found > 0; --found)
        {
            while (choose(slot, found) > index)
                --slot;
            index -= choose(slot, found);
            pos |= uint16_t(1u << slot);
            --slot;
        }
        return pos;
    }

    int compact_corner(uint16_t pos)
    {
        int index = 0;
        for (int i = 0; i < 7; ++i)
            index = index * 3 + ((pos >> (i * 2)) & 3);
        return index;
    }

    int compact_edge(uint16_t pos)
    {
        return pos & (edge_count - 1);
    }

    int compact_mid(uint16_t pos)
    {
        int index = 0;
        int found = 0;
        for (int slot = 0; slot < 12; ++slot)
            if (pos & (1u << slot))
                index += choose(slot, ++found);
        return index;
    }

    static bool build_index_tables()
    {
        for (int corner = 0; corner < corner_count; ++corner)
        {
            uint16_t position = unpack_corner(corner);
            for (int symmetry = 0; symmetry < symmetry_count; ++symmetry)
            {
                uint16_t transformed = position;
                if (!transform_corner(transformed, symmetry))
                    return false;
                corner_orientation_symmetry[corner][symmetry] = uint16_t(compact_corner(transformed));
            }
        }

        int next_class = 0;
        for (int index = 0; index < edge_middle_count; ++index)
        {
            uint16_t edge = unpack_edge(index / middle_count);
            uint16_t mid = unpack_mid(index % middle_count);
            int representative = index;
            uint16_t best_symmetries = 0;
            for (int symmetry = 0; symmetry < symmetry_count; ++symmetry)
            {
                uint16_t edge_copy = edge;
                uint16_t mid_copy = mid;
                if (!transform_edge_middle(edge_copy, mid_copy, symmetry))
                    return false;
                int transformed = get_edge_middle_index(compact_edge(edge_copy), compact_mid(mid_copy));
                if (transformed < representative)
                {
                    representative = transformed;
                    best_symmetries = 0;
                }
                if (transformed == representative)
                    best_symmetries |= uint16_t(1u << symmetry);
            }
            if (representative == index)
            {
                if (next_class == class_count)
                    return false;
                edge_middle_class_id[index] = uint16_t(next_class);
                edge_middle_representative[next_class++] = index;
            }
            else
                edge_middle_class_id[index] = edge_middle_class_id[representative];

            edge_middle_symmetries[index] = best_symmetries;
        }
        return next_class == class_count;
    }

    bool initialize()
    {
        static const bool ready = []
        {
            constexpr const char *filename = "pruning_tables/phase_one_symmetry_v1.bin";
            if (symmetry_cache::load(filename, edge_middle_class_id, edge_middle_symmetries,
                                     edge_middle_representative, corner_orientation_symmetry))
                return true;
            if (!build_index_tables())
                return false;
            symmetry_cache::save(filename, edge_middle_class_id, edge_middle_symmetries,
                                 edge_middle_representative, corner_orientation_symmetry);
            return true;
        }();
        return ready;
    }

    size_t get_index(int corner, int edge, int mid)
    {
        int combined = get_edge_middle_index(edge, mid);
        unsigned long symmetry;
        unsigned long best = edge_middle_symmetries[combined];
        _BitScanForward(&symmetry, best);
        int smallest_corner = corner_orientation_symmetry[corner][symmetry];

        // All symmetries tied for the smallest edge-and-slice index are eligible.
        while ((best &= best - 1) != 0)
        {
            _BitScanForward(&symmetry, best);
            smallest_corner = min(smallest_corner, int(corner_orientation_symmetry[corner][symmetry]));
        }
        return size_t(edge_middle_class_id[combined]) * corner_count + smallest_corner;
    }

    void decode_index(size_t index, int &corner, int &edge, int &mid)
    {
        corner = int(index % corner_count);
        int representative = edge_middle_representative[index / corner_count];
        edge = representative / middle_count;
        mid = representative % middle_count;
    }
}
