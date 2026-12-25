// tests/unit/test_dynarray.cpp
//
// Unit tests for DynArray<T>. Each test is a function; main() runs them all.
// A failed CHECK prints file:line and exits with 1, which ctest reports as a
// failure. Memory bugs (overflow, use-after-free, double free) and leaks are
// caught by ASan/LeakSanitizer in Debug builds, so several tests below just
// exercise a code path and let the sanitizer do the checking.

#include <cstdio>
#include <cstdlib>
#include <type_traits>
#include <utility>

#include "memory.hpp"

// If you put DynArray in `namespace ember`, uncomment this:
// using ember::DynArray;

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
// ---------------------------------------------------------------------------
static_assert(!std::is_copy_constructible_v<DynArray<int>>,
              "DynArray must not be copyable (double free)");
static_assert(!std::is_copy_assignable_v<DynArray<int>>,
              "DynArray must not be copy-assignable (double free)");
static_assert(std::is_nothrow_move_constructible_v<DynArray<int>>,
              "move constructor should be noexcept");
static_assert(std::is_nothrow_move_assignable_v<DynArray<int>>,
              "move assignment should be noexcept");

// Helper: fill an array with 0, 1, ..., n-1.
static void fill(DynArray<int>& arr, int n) {
  for (int i = 0; i < n; i++) arr.push(i);
}

// ---------------------------------------------------------------------------

static void testEmpty() {
  DynArray<int> arr;
  CHECK(arr.count() == 0);
  CHECK(arr.capacity() == 0);
  CHECK(arr.data() == nullptr);  // no allocation until the first push
}

static void testFirstPushAllocatesEight() {
  DynArray<int> arr;
  arr.push(42);
  CHECK(arr.count() == 1);
  CHECK(arr.capacity() == 8);
  CHECK(arr.data() != nullptr);
  CHECK(arr[0] == 42);
}

static void testPushThousand() {
  DynArray<int> arr;
  fill(arr, 1000);
  CHECK(arr.count() == 1000);
  CHECK(arr.capacity() == 1024);
  for (int i = 0; i < 1000; i++) CHECK(arr[i] == i);  // survived every grow
}

// Capacity must go 8, 16, 32, ... and change only when the array was full.
static void testGrowthSequence() {
  DynArray<int> arr;
  int expected = 0;
  for (int i = 0; i < 1000; i++) {
    bool wasFull = arr.count() == arr.capacity();
    arr.push(i);
    if (wasFull) expected = expected < 8 ? 8 : expected * 2;
    CHECK(arr.capacity() == expected);
    CHECK(arr.count() <= arr.capacity());
  }
}

// Growing exactly at a boundary: the 8th push fits, the 9th grows.
static void testBoundary() {
  DynArray<int> arr;
  fill(arr, 8);
  CHECK(arr.count() == 8);
  CHECK(arr.capacity() == 8);
  arr.push(8);
  CHECK(arr.count() == 9);
  CHECK(arr.capacity() == 16);
  for (int i = 0; i < 9; i++) CHECK(arr[i] == i);
}

static void testWriteThroughIndex() {
  DynArray<int> arr;
  fill(arr, 10);
  arr[3] = 300;
  CHECK(arr[3] == 300);
  CHECK(arr.data()[3] == 300);  // operator[] and data() see the same memory
}

static void testConstAccess() {
  DynArray<int> arr;
  fill(arr, 5);
  const DynArray<int>& view = arr;  // uses the const overloads
  CHECK(view.count() == 5);
  CHECK(view[4] == 4);
  CHECK(view.data() == arr.data());
}

// The Value type for Phase 1 is double; make sure non-int T works too.
static void testDoubles() {
  DynArray<double> arr;
  arr.push(1.2);
  arr.push(3.4);
  arr.push(5.6);
  CHECK(arr.count() == 3);
  CHECK(arr[0] == 1.2);
  CHECK(arr[2] == 5.6);
}

// Bytes: the type Chunk::code will use. 300 pushes forces several grows.
static void testBytes() {
  DynArray<unsigned char> arr;
  for (int i = 0; i < 300; i++) arr.push(static_cast<unsigned char>(i % 256));
  CHECK(arr.count() == 300);
  CHECK(arr.capacity() == 512);
  CHECK(arr[255] == 255);
  CHECK(arr[256] == 0);
}

// ---------------------------------------------------------------------------
// Moves: ownership must transfer, never be shared.
// ---------------------------------------------------------------------------

static void testMoveConstruct() {
  DynArray<int> source;
  fill(source, 100);
  const int* oldData = source.data();

  DynArray<int> dest(std::move(source));

  CHECK(dest.count() == 100);
  CHECK(dest.capacity() == 128);
  CHECK(dest.data() == oldData);  // the block was stolen, not copied
  for (int i = 0; i < 100; i++) CHECK(dest[i] == i);

  // The moved-from array must be empty, so its destructor frees nothing.
  // If it still pointed at oldData, ASan would report a double free when
  // both destructors run at the end of this function.
  CHECK(source.count() == 0);
  CHECK(source.capacity() == 0);
  CHECK(source.data() == nullptr);
}

static void testMovedFromIsReusable() {
  DynArray<int> source;
  fill(source, 10);
  DynArray<int> dest(std::move(source));
  source.push(7);  // a moved-from array must still be usable
  CHECK(source.count() == 1);
  CHECK(source[0] == 7);
  CHECK(dest.count() == 10);
}

static void testMoveAssignIntoEmpty() {
  DynArray<int> source;
  fill(source, 20);
  DynArray<int> dest;
  dest = std::move(source);
  CHECK(dest.count() == 20);
  CHECK(dest[19] == 19);
  CHECK(source.data() == nullptr);
}

// dest already owns memory: move assignment must free it first.
// If it doesn't, LeakSanitizer reports the 64-element block at exit.
static void testMoveAssignIntoFull() {
  DynArray<int> source;
  fill(source, 20);
  DynArray<int> dest;
  fill(dest, 50);
  dest = std::move(source);
  CHECK(dest.count() == 20);
  CHECK(dest.capacity() == 32);
  for (int i = 0; i < 20; i++) CHECK(dest[i] == i);
  CHECK(source.count() == 0);
  CHECK(source.data() == nullptr);
}

// a = std::move(a) must not free the array's own data.
// (Going through a reference hides the self-move from the compiler's
// -Wself-move warning; this is what happens in real code, e.g. in swaps.)
static void testSelfMoveAssign() {
  DynArray<int> arr;
  fill(arr, 10);
  DynArray<int>& alias = arr;
  arr = std::move(alias);
  CHECK(arr.count() == 10);
  for (int i = 0; i < 10; i++) CHECK(arr[i] == i);
}

static DynArray<int> makeArray(int n) {
  DynArray<int> arr;
  fill(arr, n);
  return arr;  // moved (or elided) out, never copied
}

static void testReturnFromFunction() {
  DynArray<int> arr = makeArray(30);
  CHECK(arr.count() == 30);
  CHECK(arr[29] == 29);
}

// ---------------------------------------------------------------------------
// reallocate() directly
// ---------------------------------------------------------------------------

static void testReallocate() {
  void* p = reallocate(nullptr, 0, 16);  // allocate
  CHECK(p != nullptr);
  p = reallocate(p, 16, 64);  // grow
  CHECK(p != nullptr);
  p = reallocate(p, 64, 0);  // free
  CHECK(p == nullptr);
}

// ---------------------------------------------------------------------------

int main() {
  testEmpty();
  testFirstPushAllocatesEight();
  testPushThousand();
  testGrowthSequence();
  testBoundary();
  testWriteThroughIndex();
  testConstAccess();
  testDoubles();
  testBytes();
  testMoveConstruct();
  testMovedFromIsReusable();
  testMoveAssignIntoEmpty();
  testMoveAssignIntoFull();
  testSelfMoveAssign();
  testReturnFromFunction();
  testReallocate();
  std::puts("dynarray: all tests passed");
  return 0;
}