#include "vm.hpp"
#include "debug.hpp"
#include "chunk.hpp"

namespace ember {

VM::VM() = default;
VM::~VM() = default;

InterpretResult VM::interpret(std::string_view source) {
  // Phase 0: no scanner/compiler yet. Accept everything, run nothing.
  (void)source;
  return InterpretResult::Ok;
}

}  // namespace ember
