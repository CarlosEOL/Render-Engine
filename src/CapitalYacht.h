#pragma once

// Ship-local metres. Retain the original hangar hinge and docking datum at
// the stern. The centre of the visible hull is forward of the pilot seat.
namespace CapitalYacht {
inline constexpr double bow=138.,beam=43.,roof=16.8,stern=-59.;
inline constexpr double length=bow-stern,centre=(bow+stern)*.5;
inline constexpr double radius=147.; // Bounding sphere about the flight origin.
}
