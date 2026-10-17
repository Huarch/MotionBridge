#pragma once

#include "motion_bridge/types.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <span>

namespace motion_bridge {

// Extracted six-axis keys; provenance and seam corrections: docs/data/reference-motion.json.
struct ReferenceMotionPoint { double at_ms; double position; };
struct ReferenceMotionProfile {
    double duration_ms;
    std::array<std::span<const ReferenceMotionPoint>,6> tracks;
    unsigned source_cycles{1};
    double start_cycle_phase{};
};
struct ReferenceMotionEntry { std::uint32_t bit; const ReferenceMotionProfile* profile; };

inline constexpr std::array<ReferenceMotionPoint,7> synchronous_flow_L0{{
    {0.0, 0.500000000000},
    {92.0, 0.530000000000},
    {373.0, 0.870000000000},
    {466.0, 0.900000000000},
    {513.0, 0.870000000000},
    {652.0, 0.530000000000},
    {700.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,7> synchronous_flow_L1{{
    {0.0, 0.500000000000},
    {92.0, 0.520000000000},
    {373.0, 0.680000000000},
    {466.0, 0.700000000000},
    {513.0, 0.680000000000},
    {652.0, 0.520000000000},
    {700.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,7> synchronous_flow_L2{{
    {0.0, 0.500571428571},
    {139.0, 0.580000000000},
    {233.0, 0.600000000000},
    {279.0, 0.590000000000},
    {419.0, 0.510000000000},
    {466.0, 0.500000000000},
    {700.0, 0.500571428571},
}};
inline constexpr std::array<ReferenceMotionPoint,7> synchronous_flow_R0{{
    {0.0, 0.501785714286},
    {139.0, 0.750000000000},
    {233.0, 0.800000000000},
    {279.0, 0.780000000000},
    {419.0, 0.520000000000},
    {466.0, 0.500000000000},
    {700.0, 0.501785714286},
}};
inline constexpr std::array<ReferenceMotionPoint,7> synchronous_flow_R1{{
    {0.0, 0.501785714286},
    {139.0, 0.750000000000},
    {233.0, 0.800000000000},
    {279.0, 0.780000000000},
    {419.0, 0.520000000000},
    {466.0, 0.500000000000},
    {700.0, 0.501785714286},
}};
inline constexpr std::array<ReferenceMotionPoint,7> synchronous_flow_R2{{
    {0.0, 0.400000000000},
    {92.0, 0.430000000000},
    {373.0, 0.770000000000},
    {466.0, 0.800000000000},
    {513.0, 0.770000000000},
    {652.0, 0.430000000000},
    {700.0, 0.400000000000},
}};
inline constexpr ReferenceMotionProfile synchronous_flow{700.0, {synchronous_flow_L0, synchronous_flow_L1, synchronous_flow_L2, synchronous_flow_R0, synchronous_flow_R1, synchronous_flow_R2}, 1, 0.0};

inline constexpr std::array<ReferenceMotionPoint,7> rotating_flow_L0{{
    {0.0, 0.200000000000},
    {96.0, 0.250000000000},
    {385.0, 0.750000000000},
    {483.0, 0.800000000000},
    {559.0, 0.750000000000},
    {789.0, 0.250000000000},
    {866.0, 0.200000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> rotating_flow_L1{{
    {0.0, 0.500000000000},
    {866.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> rotating_flow_L2{{
    {0.0, 0.500000000000},
    {866.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,8> rotating_flow_R0{{
    {0.0, 0.334782608696},
    {39.0, 0.250000000000},
    {116.0, 0.200000000000},
    {213.0, 0.250000000000},
    {502.0, 0.750000000000},
    {600.0, 0.800000000000},
    {676.0, 0.750000000000},
    {866.0, 0.334782608696},
}};
inline constexpr std::array<ReferenceMotionPoint,8> rotating_flow_R1{{
    {0.0, 0.334782608696},
    {39.0, 0.250000000000},
    {116.0, 0.200000000000},
    {213.0, 0.250000000000},
    {502.0, 0.750000000000},
    {600.0, 0.800000000000},
    {676.0, 0.750000000000},
    {866.0, 0.334782608696},
}};
inline constexpr std::array<ReferenceMotionPoint,8> rotating_flow_R2{{
    {0.0, 0.553846153846},
    {154.0, 0.850000000000},
    {241.0, 0.900000000000},
    {327.0, 0.850000000000},
    {588.0, 0.350000000000},
    {675.0, 0.300000000000},
    {761.0, 0.350000000000},
    {866.0, 0.553846153846},
}};
inline constexpr ReferenceMotionProfile rotating_flow{866.0, {rotating_flow_L0, rotating_flow_L1, rotating_flow_L2, rotating_flow_R0, rotating_flow_R1, rotating_flow_R2}, 1, 0.0};

inline constexpr std::array<ReferenceMotionPoint,13> phase_flow_L0{{
    {0.0, 0.000000000000},
    {47.0, 0.060000000000},
    {187.0, 0.740000000000},
    {234.0, 0.800000000000},
    {280.0, 0.740000000000},
    {419.0, 0.060000000000},
    {467.0, 0.000000000000},
    {513.0, 0.060000000000},
    {653.0, 0.740000000000},
    {700.0, 0.800000000000},
    {746.0, 0.740000000000},
    {886.0, 0.060000000000},
    {933.0, 0.000000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,14> phase_flow_L1{{
    {0.0, 0.582456140351},
    {50.0, 0.600000000000},
    {87.0, 0.580000000000},
    {196.0, 0.320000000000},
    {234.0, 0.300000000000},
    {290.0, 0.320000000000},
    {460.0, 0.580000000000},
    {517.0, 0.600000000000},
    {554.0, 0.580000000000},
    {663.0, 0.320000000000},
    {700.0, 0.300000000000},
    {757.0, 0.320000000000},
    {927.0, 0.580000000000},
    {933.0, 0.582456140351},
}};
inline constexpr std::array<ReferenceMotionPoint,2> phase_flow_L2{{
    {0.0, 0.500000000000},
    {933.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> phase_flow_R0{{
    {0.0, 0.500000000000},
    {933.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> phase_flow_R1{{
    {0.0, 0.500000000000},
    {933.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,16> phase_flow_R2{{
    {0.0, 0.566666666667},
    {20.0, 0.660000000000},
    {50.0, 0.700000000000},
    {87.0, 0.660000000000},
    {196.0, 0.240000000000},
    {234.0, 0.200000000000},
    {367.0, 0.200000000000},
    {396.0, 0.240000000000},
    {487.0, 0.660000000000},
    {517.0, 0.700000000000},
    {554.0, 0.660000000000},
    {663.0, 0.240000000000},
    {700.0, 0.200000000000},
    {834.0, 0.200000000000},
    {863.0, 0.240000000000},
    {933.0, 0.566666666667},
}};
inline constexpr ReferenceMotionProfile phase_flow{933.0, {phase_flow_L0, phase_flow_L1, phase_flow_L2, phase_flow_R0, phase_flow_R1, phase_flow_R2}, 2, 0.0};

inline constexpr std::array<ReferenceMotionPoint,7> hold_press_L0{{
    {0.0, 0.800000000000},
    {46.0, 0.740000000000},
    {186.0, 0.060000000000},
    {233.0, 0.000000000000},
    {280.0, 0.060000000000},
    {419.0, 0.740000000000},
    {466.0, 0.800000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,8> hold_press_L1{{
    {0.0, 0.400000000000},
    {166.0, 0.400000000000},
    {196.0, 0.420000000000},
    {286.0, 0.580000000000},
    {316.0, 0.600000000000},
    {346.0, 0.580000000000},
    {436.0, 0.420000000000},
    {466.0, 0.400000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> hold_press_L2{{
    {0.0, 0.500000000000},
    {466.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> hold_press_R0{{
    {0.0, 0.500000000000},
    {466.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> hold_press_R1{{
    {0.0, 0.500000000000},
    {466.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,8> hold_press_R2{{
    {0.0, 0.300000000000},
    {166.0, 0.300000000000},
    {196.0, 0.340000000000},
    {286.0, 0.760000000000},
    {316.0, 0.800000000000},
    {346.0, 0.760000000000},
    {436.0, 0.340000000000},
    {466.0, 0.300000000000},
}};
inline constexpr ReferenceMotionProfile hold_press{466.0, {hold_press_L0, hold_press_L1, hold_press_L2, hold_press_R0, hold_press_R1, hold_press_R2}, 1, 0.5};

inline constexpr std::array<ReferenceMotionPoint,7> compound_flow_L0{{
    {0.0, 0.300000000000},
    {40.0, 0.340000000000},
    {160.0, 0.760000000000},
    {200.0, 0.800000000000},
    {333.0, 0.300000000000},
    {400.0, 0.500000000000},
    {466.0, 0.300000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,8> compound_flow_L1{{
    {0.0, 0.466000000000},
    {146.0, 0.320000000000},
    {200.0, 0.300000000000},
    {239.0, 0.320000000000},
    {359.0, 0.480000000000},
    {400.0, 0.500000000000},
    {452.0, 0.480000000000},
    {466.0, 0.466000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> compound_flow_L2{{
    {0.0, 0.500000000000},
    {466.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> compound_flow_R0{{
    {0.0, 0.500000000000},
    {466.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> compound_flow_R1{{
    {0.0, 0.500000000000},
    {466.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,8> compound_flow_R2{{
    {0.0, 0.457250000000},
    {146.0, 0.220000000000},
    {200.0, 0.200000000000},
    {239.0, 0.220000000000},
    {359.0, 0.480000000000},
    {400.0, 0.500000000000},
    {452.0, 0.480000000000},
    {466.0, 0.457250000000},
}};
inline constexpr ReferenceMotionProfile compound_flow{466.0, {compound_flow_L0, compound_flow_L1, compound_flow_L2, compound_flow_R0, compound_flow_R1, compound_flow_R2}, 1, 0.0};

inline constexpr std::array<ReferenceMotionPoint,13> paired_sway_L0{{
    {0.0, 0.900000000000},
    {46.0, 0.870000000000},
    {186.0, 0.530000000000},
    {233.0, 0.500000000000},
    {280.0, 0.530000000000},
    {419.0, 0.870000000000},
    {466.0, 0.900000000000},
    {513.0, 0.870000000000},
    {652.0, 0.530000000000},
    {700.0, 0.500000000000},
    {746.0, 0.530000000000},
    {886.0, 0.870000000000},
    {933.0, 0.900000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,13> paired_sway_L1{{
    {0.0, 0.600000000000},
    {46.0, 0.590000000000},
    {186.0, 0.510000000000},
    {233.0, 0.500000000000},
    {280.0, 0.510000000000},
    {419.0, 0.590000000000},
    {466.0, 0.600000000000},
    {513.0, 0.590000000000},
    {652.0, 0.510000000000},
    {700.0, 0.500000000000},
    {746.0, 0.510000000000},
    {886.0, 0.590000000000},
    {933.0, 0.600000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,7> paired_sway_L2{{
    {0.0, 0.600000000000},
    {92.0, 0.580000000000},
    {373.0, 0.420000000000},
    {466.0, 0.400000000000},
    {559.0, 0.420000000000},
    {840.0, 0.580000000000},
    {933.0, 0.600000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,7> paired_sway_R0{{
    {0.0, 0.800000000000},
    {92.0, 0.750000000000},
    {373.0, 0.250000000000},
    {466.0, 0.200000000000},
    {559.0, 0.250000000000},
    {839.0, 0.750000000000},
    {933.0, 0.800000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,13> paired_sway_R1{{
    {0.0, 0.800000000000},
    {46.0, 0.790000000000},
    {186.0, 0.710000000000},
    {233.0, 0.700000000000},
    {280.0, 0.660000000000},
    {419.0, 0.240000000000},
    {466.0, 0.200000000000},
    {513.0, 0.210000000000},
    {652.0, 0.290000000000},
    {700.0, 0.300000000000},
    {746.0, 0.340000000000},
    {885.0, 0.760000000000},
    {933.0, 0.800000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,13> paired_sway_R2{{
    {0.0, 0.300000000000},
    {46.0, 0.320000000000},
    {186.0, 0.480000000000},
    {233.0, 0.500000000000},
    {280.0, 0.480000000000},
    {419.0, 0.320000000000},
    {466.0, 0.300000000000},
    {513.0, 0.320000000000},
    {652.0, 0.480000000000},
    {700.0, 0.500000000000},
    {746.0, 0.480000000000},
    {886.0, 0.320000000000},
    {933.0, 0.300000000000},
}};
inline constexpr ReferenceMotionProfile paired_sway{933.0, {paired_sway_L0, paired_sway_L1, paired_sway_L2, paired_sway_R0, paired_sway_R1, paired_sway_R2}, 2, 0.5};

inline constexpr std::array<ReferenceMotionPoint,7> held_twist_L0{{
    {0.0, 0.000000000000},
    {47.0, 0.060000000000},
    {186.0, 0.640000000000},
    {233.0, 0.700000000000},
    {280.0, 0.640000000000},
    {419.0, 0.060000000000},
    {467.0, 0.000000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,7> held_twist_L1{{
    {0.0, 0.500000000000},
    {47.0, 0.540000000000},
    {186.0, 0.960000000000},
    {233.0, 1.000000000000},
    {280.0, 0.960000000000},
    {419.0, 0.540000000000},
    {467.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,7> held_twist_L2{{
    {0.0, 0.500000000000},
    {47.0, 0.540000000000},
    {186.0, 0.960000000000},
    {233.0, 1.000000000000},
    {280.0, 0.960000000000},
    {419.0, 0.540000000000},
    {467.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> held_twist_R0{{
    {0.0, 0.900000000000},
    {467.0, 0.900000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,7> held_twist_R1{{
    {0.0, 0.400000000000},
    {47.0, 0.380000000000},
    {186.0, 0.120000000000},
    {233.0, 0.100000000000},
    {280.0, 0.120000000000},
    {419.0, 0.380000000000},
    {467.0, 0.400000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,7> held_twist_R2{{
    {0.0, 0.400000000000},
    {47.0, 0.430000000000},
    {186.0, 0.770000000000},
    {233.0, 0.800000000000},
    {280.0, 0.770000000000},
    {419.0, 0.430000000000},
    {467.0, 0.400000000000},
}};
inline constexpr ReferenceMotionProfile held_twist{467.0, {held_twist_L0, held_twist_L1, held_twist_L2, held_twist_R0, held_twist_R1, held_twist_R2}, 1, 0.0};

inline constexpr std::array<ReferenceMotionPoint,7> combined_flow_L0{{
    {0.0, 0.860000000000},
    {47.0, 0.790000000000},
    {186.0, 0.070000000000},
    {233.0, 0.000000000000},
    {280.0, 0.070000000000},
    {419.0, 0.790000000000},
    {467.0, 0.860000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,8> combined_flow_L1{{
    {0.0, 0.500000000000},
    {184.0, 0.500000000000},
    {210.0, 0.490000000000},
    {290.0, 0.410000000000},
    {317.0, 0.400000000000},
    {347.0, 0.410000000000},
    {436.0, 0.490000000000},
    {467.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> combined_flow_L2{{
    {0.0, 0.500000000000},
    {467.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> combined_flow_R0{{
    {0.0, 0.100000000000},
    {467.0, 0.100000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> combined_flow_R1{{
    {0.0, 0.500000000000},
    {467.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,8> combined_flow_R2{{
    {0.0, 0.500000000000},
    {184.0, 0.500000000000},
    {210.0, 0.480000000000},
    {290.0, 0.320000000000},
    {317.0, 0.300000000000},
    {347.0, 0.320000000000},
    {436.0, 0.480000000000},
    {467.0, 0.500000000000},
}};
inline constexpr ReferenceMotionProfile combined_flow{467.0, {combined_flow_L0, combined_flow_L1, combined_flow_L2, combined_flow_R0, combined_flow_R1, combined_flow_R2}, 1, 0.5};

inline constexpr std::array<ReferenceMotionPoint,7> pitch_flow_L0{{
    {0.0, 0.000000000000},
    {96.0, 0.060000000000},
    {386.0, 0.740000000000},
    {483.0, 0.800000000000},
    {560.0, 0.740000000000},
    {789.0, 0.060000000000},
    {867.0, 0.000000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> pitch_flow_L1{{
    {0.0, 0.500000000000},
    {867.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> pitch_flow_L2{{
    {0.0, 0.500000000000},
    {867.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> pitch_flow_R0{{
    {0.0, 0.500000000000},
    {867.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> pitch_flow_R1{{
    {0.0, 0.500000000000},
    {867.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,8> pitch_flow_R2{{
    {0.0, 0.552702702703},
    {154.0, 0.850000000000},
    {241.0, 0.900000000000},
    {328.0, 0.850000000000},
    {587.0, 0.350000000000},
    {675.0, 0.300000000000},
    {761.0, 0.350000000000},
    {867.0, 0.552702702703},
}};
inline constexpr ReferenceMotionProfile pitch_flow{867.0, {pitch_flow_L0, pitch_flow_L1, pitch_flow_L2, pitch_flow_R0, pitch_flow_R1, pitch_flow_R2}, 1, 0.0};

inline constexpr std::array<ReferenceMotionPoint,7> reverse_surge_L0{{
    {0.0, 0.000000000000},
    {230.0, 0.080000000000},
    {920.0, 0.880000000000},
    {1150.0, 0.960000000000},
    {1310.0, 0.880000000000},
    {1789.0, 0.080000000000},
    {1950.0, 0.000000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,7> reverse_surge_L1{{
    {0.0, 0.500000000000},
    {230.0, 0.480000000000},
    {920.0, 0.220000000000},
    {1150.0, 0.200000000000},
    {1310.0, 0.220000000000},
    {1789.0, 0.480000000000},
    {1950.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> reverse_surge_L2{{
    {0.0, 0.500000000000},
    {1950.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> reverse_surge_R0{{
    {0.0, 0.500000000000},
    {1950.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> reverse_surge_R1{{
    {0.0, 0.500000000000},
    {1950.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,7> reverse_surge_R2{{
    {0.0, 0.500000000000},
    {230.0, 0.470000000000},
    {920.0, 0.130000000000},
    {1150.0, 0.100000000000},
    {1310.0, 0.130000000000},
    {1789.0, 0.470000000000},
    {1950.0, 0.500000000000},
}};
inline constexpr ReferenceMotionProfile reverse_surge{1950.0, {reverse_surge_L0, reverse_surge_L1, reverse_surge_L2, reverse_surge_R0, reverse_surge_R1, reverse_surge_R2}, 1, 0.0};

inline constexpr std::array<ReferenceMotionPoint,3> short_deep_L0{{
    {0.0, 0.960000000000},
    {100.0, 0.660000000000},
    {200.0, 0.960000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,3> short_deep_L1{{
    {0.0, 0.700000000000},
    {100.0, 0.500000000000},
    {200.0, 0.700000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> short_deep_L2{{
    {0.0, 0.500000000000},
    {200.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> short_deep_R0{{
    {0.0, 0.500000000000},
    {200.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,2> short_deep_R1{{
    {0.0, 0.500000000000},
    {200.0, 0.500000000000},
}};
inline constexpr std::array<ReferenceMotionPoint,3> short_deep_R2{{
    {0.0, 0.800000000000},
    {100.0, 0.600000000000},
    {200.0, 0.800000000000},
}};
inline constexpr ReferenceMotionProfile short_deep{200.0, {short_deep_L0, short_deep_L1, short_deep_L2, short_deep_R0, short_deep_R1, short_deep_R2}, 1, 0.5};

inline constexpr std::array<ReferenceMotionEntry,11> reference_motion_catalog{{
    {1U << 1, &synchronous_flow},
    {1U << 2, &rotating_flow},
    {1U << 3, &phase_flow},
    {1U << 4, &hold_press},
    {1U << 6, &compound_flow},
    {1U << 9, &paired_sway},
    {1U << 10, &held_twist},
    {1U << 11, &combined_flow},
    {1U << 12, &pitch_flow},
    {1U << 13, &reverse_surge},
    {1U << 14, &short_deep},
}};

// Periodic PCHIP: preserves keys/holds and does not overshoot. All six axes
// sample the same phase; no independent followers or accumulate/release gates.
inline double reference_motion_tangent(std::span<const ReferenceMotionPoint> keys, std::size_t index) {
    if (keys.size() <= 2) return 0;
    const auto last = keys.size()-1;
    const auto left = index == 0 || index == last ? last-1 : index-1;
    const auto right = index == 0 || index == last ? 1 : index+1;
    const auto h0 = index == 0 || index == last ? keys[last].at_ms-keys[left].at_ms : keys[index].at_ms-keys[left].at_ms;
    const auto h1 = index == 0 || index == last ? keys[right].at_ms : keys[right].at_ms-keys[index].at_ms;
    const auto d0 = (keys[index].position-keys[left].position)/h0;
    const auto d1 = (keys[right].position-keys[index].position)/h1;
    if (d0*d1 <= 0) return 0;
    const auto w0=2*h1+h0, w1=h1+2*h0;
    return (w0+w1)/(w0/d0+w1/d1);
}
inline Axes sample_reference_motion(const ReferenceMotionProfile& profile, double phase) {
    Axes result;
    const auto time=(phase-std::floor(phase))*profile.duration_ms;
    for(std::size_t axis=0;axis<6;++axis){
        const auto keys=profile.tracks[axis];
        std::size_t right=1;
        while(right+1<keys.size() && time>keys[right].at_ms)++right;
        const auto left=right-1;
        const auto duration=keys[right].at_ms-keys[left].at_ms;
        const auto u=std::clamp((time-keys[left].at_ms)/duration,0.0,1.0);
        const auto m0=reference_motion_tangent(keys,left), m1=reference_motion_tangent(keys,right);
        const auto value=(2*u*u*u-3*u*u+1)*keys[left].position+(u*u*u-2*u*u+u)*duration*m0
            +(-2*u*u*u+3*u*u)*keys[right].position+(u*u*u-u*u)*duration*m1;
        result[axis]=std::clamp(value,std::min(keys[left].position,keys[right].position),std::max(keys[left].position,keys[right].position));
    }
    return result;
}
// Exact maximum |d(position)/d(profile phase)| for each periodic cubic.
// This accounts for steep short segments, not just the stroke frequency.
inline std::array<double,6> reference_motion_peak_slopes(const ReferenceMotionProfile& profile) {
    std::array<double,6> peaks{};
    for (std::size_t axis=0; axis<6; ++axis) {
        const auto keys=profile.tracks[axis];
        for (std::size_t right=1; right<keys.size(); ++right) {
            const auto left=right-1;
            const auto h=keys[right].at_ms-keys[left].at_ms;
            const auto y0=keys[left].position, y1=keys[right].position;
            const auto m0=reference_motion_tangent(keys,left), m1=reference_motion_tangent(keys,right);
            const auto a=2*y0-2*y1+h*(m0+m1);
            const auto b=-3*y0+3*y1-h*(2*m0+m1);
            const auto c=h*m0;
            const auto derivative=[&](double u) { return std::abs((3*a*u*u+2*b*u+c)*profile.duration_ms/h); };
            auto peak=std::max(derivative(0),derivative(1));
            if (std::abs(a)>1e-15) {
                const auto u=-b/(3*a);
                if (u>0 && u<1) peak=std::max(peak,derivative(u));
            }
            peaks[axis]=std::max(peaks[axis],peak);
        }
    }
    return peaks;
}

inline const auto& reference_motion_catalog_slopes() {
    static const auto slopes=[] {
        std::array<std::array<double,6>,reference_motion_catalog.size()> values{};
        for (std::size_t i=0; i<values.size(); ++i)
            values[i]=reference_motion_peak_slopes(*reference_motion_catalog[i].profile);
        return values;
    }();
    return slopes;
}

} // namespace motion_bridge
