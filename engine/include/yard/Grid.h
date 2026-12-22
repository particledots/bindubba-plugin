// The two counters of the 4 x 4 grid, worked out from Nonlinear Circuits' published Bindubba schematic and circuit board
// artwork (build guide PDF, pages 3 to 5). Written from the documents: no code from any other version was used.
//
// Verified by tracing:
//   - Two 4-bit up/down counters. The horizontal one picks the column, the vertical one the row. Only the 1st and 2nd
//     bits of each pick the grid position. The counters are not chained.
//   - A high Direction input counts down. A Jump input loads its counter for as long as it is high; the counter ignores
//     its clock meanwhile.
//   - What a jump loads (circuit board): bits 3, 4 from bits 1, 2 of the OTHER counter; bits 1, 2 from its own bits 4, 3.
// Inferred ("best reading"):
//   - The load is see-through, so it ripples until it settles: the position becomes the other counter's position with its
//     two bits swapped. engine_test holds a bit-by-bit model of the chips that this shortcut is compared with.
//   - Both jumps together have no stable answer on the hardware. Here the horizontal one goes first, so the row decides.

#pragma once

namespace yard
{
    enum Axis { kHorizontal = 0, kVertical = 1 };
    enum { kJumpAsWired = 0, kJumpAsDescribed = 1 };

    // 0,1,2,3 -> 0,2,1,3
    inline constexpr int swapBits (int two) { return ((two & 1) << 1) | ((two >> 1) & 1); }

    struct Grid
    {
        int count[2] = { 0, 0 };                    // 0..15 each

        int column() const { return count[kHorizontal] & 3; }
        int row() const    { return count[kVertical] & 3; }
        int step() const   { return row() * 4 + column(); }     // 0..15; the panel says 1..16

        void clock (int axis, bool reverse) { count[axis] = (count[axis] + (reverse ? 15 : 1)) & 15; }

        void jump (int axis, int rule)
        {
            const int other = count[1 - axis];
            if (rule == kJumpAsDescribed)           // NLC's text: "the 3rd and 4th bits of the count of the other clock"
                count[axis] = (count[axis] & 12) | (other >> 2);
            else
                count[axis] = ((other & 3) << 2) | swapBits (other & 3);
        }

        bool operator== (const Grid& o) const { return count[0] == o.count[0] && count[1] == o.count[1]; }
    };
} // namespace yard
