#pragma once

#include "chunk.hpp"
#include <string_view>

static int simpleInstruction(const char* name, int offset);

static int constantInstruction(const char* name, const Chunk& c, int offset);