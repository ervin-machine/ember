#pragma once

#include <string_view>
#include "chunk.hpp"
#include "common.hpp"

namespace ember {

enum class InterpretResult {
  Ok,
  CompileError,
  RuntimeError,
};

// Phase 0 stub. In phase 1 this grows into a class holding the stack,
// call frames, globals and the object list. main.cpp only depends on
// this interface, so it won't need to change.
class VM {
  private:
    InterpretResult run();
    void push(Value v);
    Value pop();
    void resetStack();

    const Chunk* chunk_ = nullptr;
    const std::uint8_t* ip_ = nullptr;
    Value stack_[kStackMax];
    Value* stackTop_ = stack_;

 public:
  VM();
  ~VM();

  VM(const VM&) = delete;             // one VM owns one heap; no copies
  VM& operator=(const VM&) = delete;
  InterpretResult interpret(const Chunk& chunk);
  InterpretResult interpret(std::string_view source);
};

}  // namespace ember
