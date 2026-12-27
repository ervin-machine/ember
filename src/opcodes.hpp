#pragma once

#include <cstdint>
enum class OpCode : std::uint8_t {
    Constant,
    Add, Substract, Multiply, Divide,
    Negate,
    Return
};