# Memory, pointers, arrays and object layout

Read this whenever code allocates, frees, indexes, does pointer
arithmetic, casts pointers, copies objects, or lays out structs.

## Contents
1. Ownership rules
2. Allocating through `mem.c`
3. Freeing and lifetime
4. Arrays, indexes and bounds
5. Pointer arithmetic and comparison
6. Aliasing and type punning (effective type)
7. Alignment
8. Struct layout, padding and copying
9. Variable-size data without C99 features
10. Stack use
11. Static-only allocation (when the target demands it)

---

## 1. Ownership rules

Every heap block has exactly one owner at any moment: a local variable,
a struct member, or the caller. The owner is responsible for freeing it.

* A function that **creates** an object hands it out through a double
  pointer (`thing_out`) and documents "caller owns; free with
  `module_destroy`".
* A function that **borrows** an object takes a single pointer and never
  stores it beyond the call unless documented ("the module keeps a
  reference until X").
* A **view** (`strbuf_view`) returns a pointer into an object the caller
  does not own; its lifetime ends at the next modifying call. Document it.
* Transfer = copy the pointer, then NULL the source:
  `*thing_out = thing; thing = NULL;`.
* Every allocation in a function is matched by a free on *every* path
  that does not transfer it (CERT MEM31-C, MISRA 22.1) [fileclose].
* Tests verify no leaks (`mem_live_blocks` before/after, valgrind,
  AddressSanitizer).

## 2. Allocating through `mem.c`

`malloc`/`calloc`/`realloc`/`free` are called only inside `mem.c`
(`assets/templates/src/mem.c`). Everyone else calls:

| Call | Purpose |
|---|---|
| `mem_alloc(size, &block)` | `size > 0`, contents indeterminate (`0xA5` in debug) |
| `mem_alloc_array(count, size, &block)` | overflow-checked `count * size`, zeroed bytes |
| `mem_resize(&block, new_size)` | on failure the old block is untouched and still owned |
| `mem_free(&block)` | frees and NULLs the handle; NULL is accepted |

Why the wrapper:

* `count * size` overflow is checked (CERT MEM35-C, INT30-C) [insufmem].
* `malloc(0)` is implementation-defined (may return NULL or a unique
  pointer); `mem.c` rejects 0 so behavior is the same everywhere.
* `p = realloc(p, n)` leaks `p` when `realloc` fails; `mem_resize` cannot
  be misused that way.
* Fault injection (`mem_inject_failure(n)`) makes the nth allocation fail
  so tests prove every unwind path (house rule: back out cleanly).
* Debug builds detect overruns (guard bytes), poison fresh and freed
  memory, move blocks on every resize (stale pointers show up), and count
  live blocks.

**The `void **` trap.** `mem_alloc` outputs through `void **`. Never pass
`(void **)&typed_ptr`: storing a `void *` through an lvalue of type
`void *` into an object declared `strbuf_t *` is an incompatible-type
access (CERT EXP39-C) and breaks on platforms where pointer
representations differ. Always:

```c
void *block = NULL;


...
res = mem_alloc (sizeof(*sb), &block);

if (!IS_OK (res)) {
  LEAVE_RESULT (res);
}

sb    = block;     /* implicit void * -> object pointer conversion */
block = NULL;
```

**Size from the object, not the type**: `sizeof(*sb)` stays right if the
type of `sb` changes; `sizeof(strbuf_t)` may not. Never `sizeof(sb)`
(size of the pointer) [sizeofptr] (CERT ARR01-C rec.).

**Zeroed is not the same as null/zero values.** `mem_alloc_array` (like
`calloc` and `memset(p, 0, n)`) sets all *bytes* to zero. C90 does not
promise that all-bits-zero is a null pointer or `0.0`. Initialize pointer
and floating members by assignment.

## 3. Freeing and lifetime

* Free through `mem_free(&p)`, which sets `p` to NULL. Other copies of the
  pointer are now dangling: don't keep copies of owned pointers in other
  places unless the ownership model says so (CERT MEM30-C) [accfree].
* Never free memory that did not come from the allocator: string
  literals, stack arrays, static data, pointers into the middle of a
  block (CERT MEM34-C, MISRA 22.2) [xfree].
* Never return or store the address of a local variable beyond its block
  (CERT DCL30-C, MISRA 18.6) [addrescape]. The classic:
  `char buf[64]; ... *text_out = buf;`.
* Destroy functions free children before the parent and NULL the
  caller's handle.
* Sensitive data (keys, passwords) is overwritten before free. A plain
  `memset` before `free` may be removed by the optimizer as a dead store
  (CERT MSC06-C rec.). In C90 write the zeros through a `volatile unsigned
  char *` loop:

```c
static result_t wipe(void *block, size_t size) {
  FUNCTION_ENTER;


  volatile unsigned char *bytes = NULL;
  size_t                  i     = 0u;


  REQUIRE (!IS_NULL (block));

  if (IS_NULL (block)) {
    LEAVE (RESULT_ERR_NULL);
  }

  bytes = (volatile unsigned char *) block;

  for (i = 0u; i < size; i++) {
    bytes[i] = 0u;
  }

  LEAVE (RESULT_OK);
leave:
  FUNCTION_LEAVE;
}
```

## 4. Arrays, indexes and bounds

* Every index is checked against the array's element count before use,
  as an unsigned comparison (`index < count`) (CERT ARR30-C, MISRA 18.1)
  [invptr].
* Element count of a true array: `PORT_COUNT_OF(arr)`. **Never** on a
  pointer or on an array parameter: an array parameter is a pointer, so
  `sizeof` gives the pointer size (MISRA 12.5; CERT ARR01-C rec.). Pass the
  length as a separate `size_t` parameter.
* A buffer and its length travel together: `(const uint8_t *data, size_t
  length)`, or a struct holding both.
* Off-by-one: a string of length `n` needs `n + 1` bytes. Loops use
  `i < n`, not `i <= n`.
* Library functions that take a pointer and a size must not be able to
  reach past the object (CERT ARR38-C, MISRA 21.17, 21.18) [libptr]:
  compute the size from the destination object, check the source length
  fits.
* Partially initialized arrays are a MISRA concern (9.3): initialize all
  elements, e.g. `uint8_t key[16] = { 0u };` zero-fills the rest legally,
  but say so in a comment when the remaining zeros matter.
* Multi-dimensional arrays: index each dimension separately and check
  each; flattening (`a[i * cols + j]`) needs an overflow check on
  `i * cols + j`.

## 5. Pointer arithmetic and comparison

* A pointer may point to any element of an array or **one past the end**;
  forming any other pointer (even without dereferencing) is undefined
  (CERT ARR30-C, ARR37-C). So `p - 1` when `p` is at the start is already
  a bug, as is `end + 1`.
* Do arithmetic on indexes (`size_t`), check them, and form pointers only
  at the end: `&buf[i]` after checking `i < len`.
* Scaling: `p + n` already multiplies by `sizeof(*p)`. Never add a byte
  count to a non-`char` pointer (CERT ARR39-C).
* Subtract pointers only within one array (CERT ARR36-C, MISRA 18.2)
  [ptrobj]; the result is `ptrdiff_t`.
* Relational comparisons (`<`, `<=`, `>`, `>=`) only between pointers into
  the same array or object (MISRA 18.3). There is no portable way to ask
  "does `p` point into `buf`?" with `<`; use `==` against each element, or
  restructure so the question never arises (see `strbuf_append`, which
  makes self-append safe by construction instead).
* MISRA 18.4 (advisory) prefers subscripts to pointer arithmetic: the
  house follows it. `buf[i]` is clearer and easier to check than `*(p+i)`.
  The exception is `mem.c`'s debug block layout, which must step back
  from the user pointer to the block header.
* No more than two levels of pointer in a declaration (MISRA 18.5); use
  typedefs for anything deeper. Power of 10 rule 9 goes further: no more
  than one dereference per expression, no hidden dereferences in macros,
  no function pointers. The house allows function pointers only for
  documented callback interfaces with a typedef.
* Null pointer constant: `NULL` only (MISRA 11.9), never `0` for pointers.

## 6. Aliasing and type punning (effective type)

C90 6.3 lets an object be accessed only through an
lvalue of: a type compatible with its declared type, a qualified version
of it, the signed/unsigned counterpart, an aggregate/union containing
one of those, or **a character type**. Everything else is undefined, and
optimizers rely on it ("strict aliasing") (CERT EXP39-C, MISRA 11.3)
[ptrcomp].

* Never cast `struct a *` to `struct b *`, `float *` to `uint32_t *`,
  `uint8_t *` buffer to `uint32_t *` and dereference.
* To reinterpret bytes, **copy** them: `memcpy(&value, bytes, sizeof
  value);` (and still mind byte order, `portability.md`).
* Reading any object's bytes through `unsigned char *` is always allowed.
* Union type punning (write one member, read another) is
  implementation-defined in C90 (6.3.2.3). Don't use unions for punning;
  MISRA 19.2 discourages unions entirely. A union for storage (one active
  member, tracked by a tag field) is fine.
* `const`/`volatile` are never cast away (CERT EXP40-C, EXP32-C, MISRA
  11.8).
* Function pointers are never cast to other function pointer types or to
  object pointers (MISRA 11.1; undefined in C90 6.3.4).

## 7. Alignment

* `malloc` returns memory aligned for any object. Pointers into the
  middle of a byte buffer are not. Never cast a `char *`/`uint8_t *` into
  a buffer to a wider type and dereference (CERT EXP36-C) [alignconv];
  `memcpy` the bytes out instead.
* C90 has no `_Alignof`/`max_align_t`. When you must lay out mixed data
  in one block (as `mem.c` does for its debug header), pad offsets to a
  multiple of the size of a union of the strictest types (`long`,
  `double`, `long double`, `void *`, function pointer).
* `realloc` keeps alignment; never "fix up" alignment by hand (CERT
  MEM36-C).

## 8. Struct layout, padding and copying

* Padding between and after members is unspecified; its *value* is
  unspecified too. Consequences:
  * Never compare structs with `memcmp` (CERT EXP42-C) [padcomp]; compare
    member by member.
  * Never `fwrite`/`send` a struct as a file or wire format; serialize each
    field with explicit width and byte order.
  * A struct copied across a trust boundary may leak old bytes in padding
    (CERT DCL39-C): `memset` it to zero before filling, or serialize.
* Struct assignment (`a = b;`) and passing/returning structs by value are
  C90 and fine for small structs (`result_t`).
* Overlapping copies: `memcpy` with overlapping regions is undefined;
  `memmove` handles overlap (MISRA 19.1). Assigning between partially
  overlapping objects is undefined.
* `offsetof(type, member)` from `<stddef.h>` is the only portable way to
  get a member offset; never on a bit-field.

## 9. Variable-size data without C99 features

C90 has no VLAs and no flexible array members, and the old "struct hack"
(`char data[1];` at the end, over-allocated) is undefined behavior
because indexing past the declared array bound leaves the array.

Portable choices:
1. **Separate allocation**: the struct holds a pointer to a second block
   (`strbuf` does this). Two allocations, two frees, simple and legal.
2. **One block, computed layout**: allocate `header_size + data_size`
   as raw bytes, keep the struct at the start, and access the data
   through an `unsigned char *` computed as `(unsigned char *)block +
   header_size`, with `header_size` rounded up for alignment (as `mem.c`
   does). Copy typed values in and out with `memcpy`.
3. **Fixed maximum**: a fixed-size array member with a documented maximum
   and a range check on every write. Best for small bounded data
   (Power of 10 rule 3 friendly).

Never put a large array on the stack sized by input; that is the C90
equivalent of an unchecked VLA.

## 10. Stack use

* No recursion (house rule; MISRA 17.2), so stack depth is bounded by the
  call graph.
* Large local arrays (more than a few hundred bytes) go on the heap or in
  `static` storage in the module (not reentrant: document it), especially
  on embedded targets.
* Never `alloca` (not standard).

## 11. Static-only allocation (when the target demands it)

For hard real-time or safety-critical targets (MISRA Dir 4.12, Power of
10 rule 3), switch the module to fixed pools: all memory is allocated at
initialization (or statically), objects come from fixed-size arrays with
free lists, and "allocation" failure is `RESULT_ERR_LIMIT`. The `mem.c`
interface can stay the same with a pool behind it. Say which model a
module uses in its header comment.

**Caller-supplied storage.** For modules used in drivers and on small
boards, offer an initialization function over memory the caller owns,
next to the heap-based `create`:

```c
/* Initialize *rb over storage (capacity bytes) owned by the caller.
 * No allocation; nothing to destroy. */
result_t ringbuf_init(uint8_t *storage, size_t capacity, ringbuf_t *rb);
```

This needs the struct type to be visible to the caller (not opaque), so
document its members as private, or provide `ringbuf_storage_size()` and
let the caller supply a suitably aligned block for an opaque object.
Either way, `init` must not trust the old contents of `*rb`.
