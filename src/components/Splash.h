#pragma once
#include <GfxRenderer.h>

// Logo, name and one line of text for the start and sleep screens, at the same
// place on both. `footer` goes in small type at the bottom edge.
void drawSplash(const GfxRenderer& renderer, const char* line, const char* footer = nullptr);
