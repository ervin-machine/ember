// tests/unit/test_chunk.cpp
//
// Unit tests for Chunk. Each test is a function; main() runs them all.
// A failed CHECK prints file:line and exits with 1, which ctest reports as a
// failure. Memory bugs and leaks are caught by ASan in Debug builds.

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <type_traits>
#include <utility>

#include "chunk.hpp"

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__,  \
                   #cond);                                                   \
      std::exit(1);                                                          \
    }                                                                        \
  } while (false)

// ---------------------------------------------------------------------------
// Compile-time checks: these fail the *build*, not the run.
// Chunk gets these for free from its DynArray members.
// ---------------------------------------------------------------------------
static_assert(!std::is_copy_constructible_v<Chunk>,
              "Chunk must not be copyable (its arrays would be freed twice)");
static_assert(!std::is_copy_assignable_v<Chunk>,
              "Chunk must not be copy-assignable");
static_assert(std::is_nothrow_move_constructible_v<Chunk>,
              "Chunk should be movable, so functions can return one");

// The byte each opcode must be stored as. If you reorder the enum, these
// fail at build time and remind you that compiled bytecode depends on it.
static_assert(static_cast<std::uint8_t>(OpCode::Constant) == 0);
static_assert(static_cast<std::uint8_t>(OpCode::Add) == 1);
static_assert(static_cast<std::uint8_t>(OpCode::Divide) == 4);
static_assert(static_cast<std::uint8_t>(OpCode::Negate) == 5);
static_assert(static_cast<std::uint8_t>(OpCode::Return) == 6);
static_assert(sizeof(OpCode) == 1, "an opcode must fit in one byte");

// Helper: read a byte through the const interface, as the disassembler will.
static int byteAt(const Chunk& chunk, int i) { return chunk.code()[i]; }

// ---------------------------------------------------------------------------
// Starting state
// ---------------------------------------------------------------------------

static void testEmpty() {
  Chunk chunk;
  CHECK(chunk.code().count() == 0);
  CHECK(chunk.lines().count() == 0);
  CHECK(chunk.constants().count() == 0);
}

// ---------------------------------------------------------------------------
// Writing
// ---------------------------------------------------------------------------

static void testWriteByte() {
  Chunk chunk;
  chunk.write(std::uint8_t{0x2A}, 7);
  CHECK(chunk.code().count() == 1);
  CHECK(byteAt(chunk, 0) == 0x2A);
  CHECK(chunk.lines()[0] == 7);
}

static void testWriteOpCodeStoresItsNumber() {
  Chunk chunk;
  chunk.write(OpCode::Constant, 1);
  chunk.write(OpCode::Return, 1);
  CHECK(byteAt(chunk, 0) == 0);
  CHECK(byteAt(chunk, 1) == 6);
}

// The full byte range survives: 0 and 255 are the edges of std::uint8_t.
static void testByteEdges() {
  Chunk chunk;
  chunk.write(std::uint8_t{0}, 1);
  chunk.write(std::uint8_t{255}, 1);
  CHECK(byteAt(chunk, 0) == 0);
  CHECK(byteAt(chunk, 1) == 255);
}

// The rule Chunk must always keep: one line entry per code byte.
static void testCodeAndLinesStayInStep() {
  Chunk chunk;
  chunk.write(OpCode::Constant, 1);
  CHECK(chunk.code().count() == chunk.lines().count());
  chunk.write(std::uint8_t{0}, 1);
  CHECK(chunk.code().count() == chunk.lines().count());
  chunk.write(OpCode::Negate, 2);
  CHECK(chunk.code().count() == chunk.lines().count());
  chunk.addConstant(1.0);  // constants never touch code or lines
  CHECK(chunk.code().count() == chunk.lines().count());
  CHECK(chunk.code().count() == 3);
}

static void testDifferentLinesKeptApart() {
  Chunk chunk;
  chunk.write(OpCode::Constant, 1);
  chunk.write(std::uint8_t{0}, 1);
  chunk.write(OpCode::Return, 2);
  CHECK(chunk.lines().count() == 3);
  CHECK(chunk.lines()[0] == 1);
  CHECK(chunk.lines()[1] == 1);
  CHECK(chunk.lines()[2] == 2);
}

// ---------------------------------------------------------------------------
// Constants
// ---------------------------------------------------------------------------

static void testAddConstantReturnsIndex() {
  Chunk chunk;
  CHECK(chunk.addConstant(1.2) == 0);
  CHECK(chunk.addConstant(3.4) == 1);
  CHECK(chunk.addConstant(5.6) == 2);
  CHECK(chunk.constants().count() == 3);
  CHECK(chunk.constants()[0] == 1.2);
  CHECK(chunk.constants()[1] == 3.4);
  CHECK(chunk.constants()[2] == 5.6);
}

static void testAddConstantDoesNotWriteCode() {
  Chunk chunk;
  chunk.write(OpCode::Return, 1);
  chunk.addConstant(42.0);
  CHECK(chunk.code().count() == 1);
  CHECK(chunk.lines().count() == 1);
}

// No de-duplication yet: the same value added twice gets two slots.
static void testDuplicateConstantsGetTwoSlots() {
  Chunk chunk;
  CHECK(chunk.addConstant(1.0) == 0);
  CHECK(chunk.addConstant(1.0) == 1);
  CHECK(chunk.constants().count() == 2);
}

// ---------------------------------------------------------------------------
// The Phase 1 program: -((1.2 + 3.4) / 5.6), as in section 6 of the chapter
// ---------------------------------------------------------------------------

static Chunk buildPhase1Chunk() {
  Chunk chunk;
  const int line = 123;

  int c0 = chunk.addConstant(1.2);
  chunk.write(OpCode::Constant, line);
  chunk.write(static_cast<std::uint8_t>(c0), line);

  int c1 = chunk.addConstant(3.4);
  chunk.write(OpCode::Constant, line);
  chunk.write(static_cast<std::uint8_t>(c1), line);

  chunk.write(OpCode::Add, line);

  int c2 = chunk.addConstant(5.6);
  chunk.write(OpCode::Constant, line);
  chunk.write(static_cast<std::uint8_t>(c2), line);

  chunk.write(OpCode::Divide, line);
  chunk.write(OpCode::Negate, line);
  chunk.write(OpCode::Return, line);
  return chunk;  // moved out: needs Chunk to be movable
}

static void testPhase1Program() {
  Chunk chunk = buildPhase1Chunk();

  const std::uint8_t expected[] = {0x00, 0x00, 0x00, 0x01, 0x01,
                                   0x00, 0x02, 0x04, 0x05, 0x06};
  const int n = static_cast<int>(sizeof expected);

  CHECK(chunk.code().count() == n);
  for (int i = 0; i < n; i++) {
    if (byteAt(chunk, i) != expected[i]) {
      std::fprintf(stderr, "byte %d: expected %02X, got %02X\n", i,
                   expected[i], byteAt(chunk, i));
    }
    CHECK(byteAt(chunk, i) == expected[i]);
  }

  CHECK(chunk.lines().count() == n);
  for (int i = 0; i < n; i++) CHECK(chunk.lines()[i] == 123);

  CHECK(chunk.constants().count() == 3);
  CHECK(chunk.constants()[0] == 1.2);
  CHECK(chunk.constants()[1] == 3.4);
  CHECK(chunk.constants()[2] == 5.6);
}

// ---------------------------------------------------------------------------
// Growth: Chunk relies on DynArray; check it through Chunk too.
// ---------------------------------------------------------------------------

static void testManyWrites() {
  Chunk chunk;
  for (int i = 0; i < 1000; i++) {
    chunk.write(static_cast<std::uint8_t>(i % 256), i);
  }
  CHECK(chunk.code().count() == 1000);
  CHECK(chunk.lines().count() == 1000);
  for (int i = 0; i < 1000; i++) {
    CHECK(byteAt(chunk, i) == i % 256);
    CHECK(chunk.lines()[i] == i);
  }
}

static void testManyConstants() {
  Chunk chunk;
  for (int i = 0; i < 300; i++) {
    CHECK(chunk.addConstant(static_cast<double>(i)) == i);
  }
  CHECK(chunk.constants().count() == 300);
  CHECK(chunk.constants()[299] == 299.0);
}

// ---------------------------------------------------------------------------
// Moving a whole Chunk
// ---------------------------------------------------------------------------

static void testMoveChunk() {
  Chunk source = buildPhase1Chunk();
  Chunk dest(std::move(source));
  CHECK(dest.code().count() == 10);
  CHECK(dest.constants().count() == 3);
  CHECK(source.code().count() == 0);  // moved-from chunk is empty
  CHECK(source.constants().count() == 0);
}

// ---------------------------------------------------------------------------

int main() {
  testEmpty();
  testWriteByte();
  testWriteOpCodeStoresItsNumber();
  testByteEdges();
  testCodeAndLinesStayInStep();
  testDifferentLinesKeptApart();
  testAddConstantReturnsIndex();
  testAddConstantDoesNotWriteCode();
  testDuplicateConstantsGetTwoSlots();
  testPhase1Program();
  testManyWrites();
  testManyConstants();
  testMoveChunk();
  std::puts("chunk: all tests passed");
  return 0;
}