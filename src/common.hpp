#pragma once

// Shared includes and build-wide switches.
//
// The DEBUG_* flags are normally set from CMake (-DEMBER_TRACE=ON, ...)
// so you don't have to edit this file. You can still force one here
// while hunting a bug:
//
//   #define DEBUG_TRACE        // disassemble each instruction + dump the stack
//   #define DEBUG_PRINT_CODE   // dump each chunk after compiling it
//   #define DEBUG_STRESS_GC    // collect on every allocation (finds GC bugs fast)
//   #define DEBUG_LOG_GC       // log allocations, marks and frees

#include <cstddef>
#include <cstdint>

namespace ember {

// Limits. A single byte indexes locals and upvalues, so 256 slots per frame.
inline constexpr int kUint8Count = UINT8_MAX + 1;
inline constexpr int kFramesMax  = 64;
inline constexpr int kStackMax   = kFramesMax * kUint8Count;

// Process exit codes, following BSD sysexits.h (same as clox / jlox).
inline constexpr int kExitUsage        = 64;  // EX_USAGE
inline constexpr int kExitCompileError = 65;  // EX_DATAERR
inline constexpr int kExitRuntimeError = 70;  // EX_SOFTWARE
inline constexpr int kExitIoError      = 74;  // EX_IOERR

}  // namespace ember
