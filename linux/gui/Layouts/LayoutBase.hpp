#pragma once

#include "shared/compat.hpp"
#include "rawaccel-base.hpp"
#include <QString>

// Data-driven layout descriptor — which controls to show per acceleration mode.
// Replaces the C# inheritance chain (ClassicLayout, PowerLayout, etc.).
struct ModeLayout {
    QString display_name;
    rawaccel::accel_mode mode;

    bool show_gain_switch    = false;
    bool show_cap_classic    = false; // acceleration + cap type + in/out caps
    bool show_cap_power      = false; // scale + cap type + in/out caps
    bool show_decay_rate     = false;
    bool show_gamma          = false;
    bool show_smooth         = false;
    bool show_jump           = false; // input and output of the jump
    bool show_input_offset   = false;
    bool show_limit          = false;
    bool show_motivity       = false;
    bool show_power_classic  = false; // exponentClassic
    bool show_exponent_power = false; // exponentPower
    bool show_output_offset  = false;
    bool show_sync_speed     = false;
    bool show_lut            = false;
};

// Static layout definitions — one per acceleration mode shown in the dropdown.
namespace Layouts {

// The same formula as Classic, with its exponent fixed at 2
inline constexpr double LINEAR_EXPONENT = 2;

inline const ModeLayout Linear{
    "Linear", rawaccel::accel_mode::classic,
    .show_gain_switch   = true,
    .show_cap_classic   = true,
    .show_input_offset  = true,
};

inline const ModeLayout Classic{
    "Classic", rawaccel::accel_mode::classic,
    .show_gain_switch   = true,
    .show_cap_classic   = true,
    .show_input_offset  = true,
    .show_power_classic = true,
};

inline const ModeLayout Jump{
    "Jump", rawaccel::accel_mode::jump,
    .show_gain_switch = true,
    .show_smooth      = true,
    .show_jump        = true,
};

inline const ModeLayout Natural{
    "Natural", rawaccel::accel_mode::natural,
    .show_gain_switch  = true,
    .show_decay_rate   = true,
    .show_input_offset = true,
    .show_limit        = true,
};

inline const ModeLayout Synchronous{
    "Synchronous", rawaccel::accel_mode::synchronous,
    .show_gain_switch = true,
    .show_gamma       = true,
    .show_smooth      = true,
    .show_motivity    = true,
    .show_sync_speed  = true,
};

inline const ModeLayout Power{
    "Power", rawaccel::accel_mode::power,
    .show_gain_switch    = true,
    .show_cap_power      = true,
    .show_exponent_power = true,
    .show_output_offset  = true,
};

inline const ModeLayout LUT{
    "LookUpTable", rawaccel::accel_mode::lookup,
    .show_lut = true,
};

inline const ModeLayout Off{
    "Off", rawaccel::accel_mode::noaccel
};

// Ordered list for the dropdown (index → layout)
inline const ModeLayout* const ALL[] = {
    &Linear, &Classic, &Jump, &Natural, &Synchronous, &Power, &LUT, &Off
};
inline constexpr int COUNT = 8;

// The layout that edits these settings
const ModeLayout* forArgs(const rawaccel::accel_args& args);

} // namespace Layouts
