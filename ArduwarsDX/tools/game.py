"""Settings for the CHGame build tools (chgame build, sim, run). They read this file by its name."""
# The library sends the screen in rows of 1 instead of 2: 512 bytes of RAM for the picture cache (Device.h).
# Nothing in the game uses pin interrupts: 448 bytes of program less.
DEFINES = ["GFX_CHUNK_ROWS=1", "EXTI_MODULE_DISABLED"]
# The save lies on the SD card (Turn.h), so the program may use the two flash pages the library keeps for it.
SAVE_PAGES = 0
