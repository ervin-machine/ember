#include "chunk.hpp";

void Chunk::write(std::uint8_t byte, int line) {
    code_.push(byte);
    lines_.push(line);
}

void Chunk::write(OpCode op, int line) {
    write(static_cast<std::uint8_t>(op), line);
}

int Chunk::addConstant(Value value) {
    constants_.push(value);
    return constants_.count() - 1;
}

const DynArray<std::uint8_t>& Chunk::code() const {
    return code_;
}

const DynArray<int>& Chunk::lines() const {
    return lines_;
}

const DynArray<Value>& Chunk::constants() const {
    return constants_;
}