#include <cstdio>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>

#include "common.hpp"
#include "vm.hpp"

namespace {

using ember::InterpretResult;
using ember::VM;

// Read a whole file into a string. std::nullopt on failure, so the caller
// decides how to report it (no exceptions on the I/O path).
std::optional<std::string> readFile(const char* path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return std::nullopt;
  std::ostringstream buf;
  buf << in.rdbuf();
  if (in.bad()) return std::nullopt;
  return std::move(buf).str();  // C++20: moves the buffer out, no copy
}

// The REPL keeps one VM alive, so globals defined on one line are visible
// on the next. A line is compiled and run on its own.
void repl(VM& vm) {
  std::string line;
  for (;;) {
    std::cout << "> " << std::flush;
    if (!std::getline(std::cin, line)) {  // Ctrl-D / EOF
      std::cout << '\n';
      break;
    }
    if (line.empty()) continue;
    vm.interpret(line);  // errors are already reported; keep going
  }
}

int runFile(VM& vm, const char* path) {
  auto source = readFile(path);
  if (!source) {
    std::cerr << "Could not read file \"" << path << "\".\n";
    return ember::kExitIoError;
  }
  switch (vm.interpret(*source)) {
    case InterpretResult::Ok:           return 0;
    case InterpretResult::CompileError: return ember::kExitCompileError;
    case InterpretResult::RuntimeError: return ember::kExitRuntimeError;
  }
  return 0;  // unreachable; keeps -Wreturn-type quiet
}

}  // namespace

int main(int argc, char* argv[]) {
  VM vm;
  if (argc == 1) {
    repl(vm);
    return 0;
  }
  if (argc == 2) return runFile(vm, argv[1]);

  std::cerr << "Usage: ember [path]\n";
  return ember::kExitUsage;
}
