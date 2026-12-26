#pragma once
// The switches of unfinished features: false until the user approves the feature, then the switch goes away. An off feature takes no program space.
// Use: if (Ram) ... in the code, features.on('Ram') in tools/dxcard.py and the other tools. FEATURES.md in the workspace says what each one is.
// ./play.sh all plays the game with all of them on. One line each, as here:
// constexpr bool Name = false;
constexpr bool StoryUltimates = false;   // characters with their ultimates in the story, from mission 3 on: startMatch, the #StoryUltimates lines of story.txt
constexpr bool SecretWicket = false;   // the secret ninth character, unlocked in the options: hasWicket (Match.h), dial, chooseLeads and optionLevels (Title.h), ZOOMIES in floodRange (Rules.h)
