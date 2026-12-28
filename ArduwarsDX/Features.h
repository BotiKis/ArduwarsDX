#pragma once
// The switches of unfinished features: false until the user approves the feature, then the switch goes away. An off feature takes no program space.
// Use: if (Ram) ... in the code, features.on('Ram') in tools/dxcard.py and the other tools. FEATURES.md in the workspace says what each one is.
// ./play.sh all plays the game with all of them on. One line each, as here:
// constexpr bool Name = false;
constexpr bool Talk = false;   // the leaders say a line in a battle against the computer (Leads.h)
