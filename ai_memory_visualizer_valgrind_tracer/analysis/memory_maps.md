# Memory Maps

**AI usage:** an LLM assistant was used to generate a first draft of the analysis.
Every claim was checked against the source code, the program output and the
Valgrind output; errors found in the AI output are documented in the corrections section.

Addresses below come from one real run. They change on every run (ASLR),
but the **relative** layout (differences between addresses) stays the same.

Legend:
- **Stack**: automatic variables, one frame per function call, freed automatically on return.
- **Heap**: memory from `malloc`, lives until `free` is called, not tied to any function.
- **Read-only data**: string literals such as `"enter"` (neither stack nor heap).

---

## 1. stack_example.c (recursion and stack frames)

No `malloc` is called, so the **heap is empty for the whole program**.
Every variable in this program lives on the stack.

### Point A: `main` calls `walk_stack(0, 3)`

**Stack**
| Frame | Variable | Address | Value | Lifetime |
|-------|----------|---------|-------|----------|
| walk_stack(0) | depth | - | 0 | until walk_stack(0) returns |
| walk_stack(0) | max_depth | - | 3 | until walk_stack(0) returns |
| walk_stack(0) | marker | 0x7ffefc6a56e4 | 0 | until walk_stack(0) returns |
| main | (no locals) | - | - | until program exit |

**Heap**: empty

### Point B: `walk_stack(0)` calls `dump_frame("enter", 0)`

A new frame is pushed **below** walk_stack(0) (lower addresses).

| Frame | Variable | Address | Value | Lifetime |
|-------|----------|---------|-------|----------|
| dump_frame(enter,0) | label | - | address of literal `"enter"` (read-only data) | until dump_frame returns |
| dump_frame(enter,0) | local_int | 0x7ffefc6a5694 | 100 | until dump_frame returns |
| dump_frame(enter,0) | local_buf[16] | 0x7ffefc6a56a0 | `'A'`, `'\0'`, then 14 indeterminate bytes | until dump_frame returns |
| dump_frame(enter,0) | p_local | - | 0x7ffefc6a5694 (**alias of local_int**) | until dump_frame returns |
| walk_stack(0) | marker | 0x7ffefc6a56e4 | 0 | still alive |

`p_local` and `&local_int` print the same address: `p_local` points into its own frame.
When `dump_frame` returns, both `local_int` and `p_local` stop existing together.

### Point C: deepest point (`walk_stack(3)` calls `dump_frame("enter", 3)`)

Six frames exist at the same time:
main -> walk_stack(0) -> walk_stack(1) -> walk_stack(2) -> walk_stack(3) -> dump_frame(enter,3)

| Frame | marker address | marker value |
|-------|----------------|--------------|
| walk_stack(0) | 0x7ffefc6a56e4 | 0 |
| walk_stack(1) | 0x7ffefc6a56b4 | 10 |
| walk_stack(2) | 0x7ffefc6a5684 | 20 |
| walk_stack(3) | 0x7ffefc6a5654 | 30 |

| Frame | local_int address | local_buf address | local_int value |
|-------|-------------------|-------------------|-----------------|
| dump_frame(enter,3) | 0x7ffefc6a5604 | 0x7ffefc6a5610 | 103 |

Observations:
- Each deeper `marker` is exactly `0x30` (48 bytes) lower: the stack **grows downward**
  and one `walk_stack` frame is 48 bytes.
- Each recursive call has its **own copy** of `depth`, `max_depth` and `marker`.
  They are different objects at different addresses, not one shared variable.
- `dump_frame`'s `local_int` sits `0x50` below the `marker` of the `walk_stack` that called it.

### Point D: unwinding (`walk_stack(3)` returns, then 2, 1, 0)

- `walk_stack(3)` calls `dump_frame("exit", 3)`, prints, then returns: its frame is popped
  and `marker` (30) at 0x7ffefc6a5654 no longer exists.
- Control returns to `walk_stack(2)`, whose `marker` (20) was never touched: it lived the
  whole time in its own frame at 0x7ffefc6a5684.
- Same for depth 1 and depth 0.

### Point E: `dump_frame("exit", d)` prints the same addresses as `dump_frame("enter", d)`

| depth | enter: &local_int | exit: &local_int |
|-------|-------------------|------------------|
| 0 | 0x7ffefc6a5694 | 0x7ffefc6a5694 |
| 3 | 0x7ffefc6a5604 | 0x7ffefc6a5604 |

This is **not** the same frame surviving. The "enter" frame died when that call returned.
The "exit" call is a brand-new frame that lands at the same address because it is called
from the same `walk_stack(d)` frame, with the same stack pointer. `local_int` is recomputed
as `100 + depth`, it is not "remembered".

Stack reuse: after `dump_frame("enter", 0)` returned, `walk_stack(1)` was pushed into the
same region (its marker is at 0x7ffefc6a56b4, overlapping where dump_frame(enter,0)'s frame was).
Dead stack memory is not erased, it is simply overwritten by the next call.

### Point F: `main` returns

All frames are gone. Nothing was allocated on the heap, so nothing can leak.

---

## 2. aliasing_example.c (aliasing and use-after-free)

### Point A: line 12, inside `make_numbers(5)`

**Stack**
| Frame | Variable | Value | Lifetime |
|-------|----------|-------|----------|
| make_numbers | n | 5 | until make_numbers returns |
| make_numbers | i | 0..5 (loop) | until make_numbers returns |
| make_numbers | arr | 0x55ba038f12b0 | until make_numbers returns |
| main | a | NULL | until main returns |
| main | b | NULL | until main returns |
| main | n | 5 | until main returns |

**Heap**
| Address | Size | Contents (after loop) | Status |
|---------|------|-----------------------|--------|
| 0x55ba038f12b0 | 20 bytes (5 x 4) | {0, 11, 22, 33, 44} | allocated |

### Point B: line 30, after `make_numbers` returns

- The frame of `make_numbers` is gone: `arr`, `i` and its `n` no longer exist.
- The **heap block still exists**: heap lifetime is not tied to the function that called `malloc`.
- `a` (stack, main) = 0x55ba038f12b0. Ownership of the block passed from `arr` to `a`.

### Point C: line 34, `b = a`

**Stack (main)**
| Variable | Value |
|----------|-------|
| a | 0x55ba038f12b0 |
| b | 0x55ba038f12b0 (**alias of a**) |

**Heap**
| Address | Size | Pointed to by | Status |
|---------|------|---------------|--------|
| 0x55ba038f12b0 | 20 | a, b | allocated |

`a` and `b` are two separate 8-byte variables on the stack, but there is only **one** heap block.
Line 36 prints `a[2]=22 b[2]=22` because both read the same 4 bytes at offset 8.

Note the address ranges: heap block at `0x55ba...`, stack variables at `0x7ffe...`.
They are different regions of the process.

### Point D: line 38, `free(a)`

**Stack (main)**
| Variable | Value | State |
|----------|-------|-------|
| a | 0x55ba038f12b0 (unchanged) | dangling |
| b | 0x55ba038f12b0 (unchanged) | dangling |

**Heap**
| Address | Size | Status |
|---------|------|--------|
| 0x55ba038f12b0 | 20 | **freed**, lifetime ended |

`free` does not modify `a` or `b`. Both still hold the old address, but the object at that
address no longer exists. Freeing through `a` invalidates every alias, so `b` is dangling too.

### Point E: lines 40 to 45 (use-after-free)

| Line | Operation | Offset in freed block | What happens |
|------|-----------|-----------------------|--------------|
| 40 | prints the value of `b` | - | Undefined behavior per CERT MEM30-C (using the value of a pointer to freed memory). GCC 13 flags it with `-Wuse-after-free`. Valgrind does **not** report it, because it only reads the stack variable `b`, not the freed block. |
| 42 | reads `b[2]` | 8 bytes | invalid read of 4 bytes in freed block |
| 44 | writes `b[3] = 1234` | 12 bytes | invalid write of 4 bytes in freed block |
| 45 | reads `b[3]` | 12 bytes | invalid read of 4 bytes in freed block |

Observed result: line 42 printed `b[2]=-1595281579`, not 22. After `free`, the glibc allocator
reused the start of the freed chunk for its own bookkeeping data, overwriting the old value.
Under Valgrind the same read prints 22, because Valgrind keeps freed blocks in a quarantine
queue and does not reuse them. Same code, different output: this is undefined behavior.

Line 44 did not crash, but it wrote into memory the program no longer owns and may corrupt
allocator data. "It did not crash" is not evidence that the code is correct.

Build note: with the provided flags (`-Werror`) GCC 13 refuses to compile this file
(`-Werror=use-after-free`). It was compiled without `-Werror` for analysis only.

---
### Correction 1: incomplete list of Valgrind errors

- **AI said:** "Printing (void *)b on line 40 generally will not trigger a Valgrind
  memory error by itself, whereas reading b[2] on line 42 and writing b[3] = 1234 on
  line 44 are true use-after-free accesses that Valgrind will flag."
- **Why it is wrong:** The list is incomplete. Line 45
  (`printf("  wrote b[3]=%d\n", b[3]);`) also reads `b[3]` from the freed block.
  That is a third use-after-free access.
- **Correct version:** Valgrind reports three errors: an invalid read of size 4 at
  line 42 (offset 8 in the freed 20-byte block), an invalid write of size 4 at line 44
  (offset 12), and an invalid read of size 4 at line 45 (offset 12). The AI was correct
  that line 40 is undefined behavior that Valgrind does not report.

### Correction 2: misleading fix that ignores the alias

- **AI said:** "Set a = NULL; immediately after free(a);"
- **Why it is misleading:** In this program the bug is caused by aliasing. `a` and `b`
  are two separate stack variables holding the same heap address. Setting `a = NULL`
  only changes `a`. `b` still holds 0x55ba038f12b0 and is still dangling, so lines 42,
  44 and 45 would still be use-after-free. The advice gives a false sense of safety.
- **Correct version:** Every alias of a freed block becomes invalid. The fix is to
  decide one owner (`a`), stop using `b` after the free (or set **both** `a` and `b` to
  NULL), and move `free(a)` after the last use of the block.

### What the AI got right
- `b` is dangling after `free(a)`, because it aliases the same block.
- Line 40 is undefined behavior in standard C, even though it only prints the address.
