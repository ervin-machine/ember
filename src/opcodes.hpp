#pragma once

#include <cstdint>
enum class OpCode : std::uint8_t {
    Consant,
    Add, Substract, Multiply, Divide,
    Negate,
    Return
};