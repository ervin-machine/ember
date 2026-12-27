#pragma once

#include <cstdint>
#include "opcodes.hpp"
#include "value.hpp"
#include "memory.hpp"

class Chunk {
    public:
        void write(std::uint8_t byte, int line);
        void write(OpCode op, int line);
        int addConstant(Value value);

        const DynArray<std::uint8_t>& code() const;
        const DynArray<int>& lines() const;
        const DynArray<Value>& constants() const;

    private:
        DynArray<std::uint8_t> code_;
        DynArray<int> lines_;
        DynArray<Value> constants_;
};
