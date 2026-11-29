# Valgrind Analysis

**AI usage:** an LLM assistant was used to generate a first draft of the analysis.
Every claim was checked against the source code, the program output and the
Valgrind output; errors found in the AI output are documented in the corrections section.

Command used for every program:

    valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./<program>

| Program | Leaks | Invalid reads | Invalid writes | Uninitialised values |
|---------|-------|---------------|----------------|----------------------|
| heap_example | 1 (definitely lost, 6 bytes) | 0 | 0 | 0 |
| aliasing_example | 0 | 2 | 1 | 0 |

---

## 1. heap_example.c

### Valgrind output (relevant part)

    6 bytes in 1 blocks are definitely lost in loss record 1 of 1
       at 0x4848899: malloc
       by 0x109211: person_new (heap_example.c:21)
       by 0x1092FA: main (heap_example.c:51)

    LEAK SUMMARY:
       definitely lost: 6 bytes in 1 blocks

### Issue 1: memory leak due to lost ownership

- **Classification:** memory leak, "definitely lost".
- **Memory object:** the heap block for `alice->name`, allocated at line 21 inside
  `person_new("Alice", 30)` called from line 51. Size is 6 bytes: 5 characters of
  `"Alice"` plus the terminating `'\0'` (`len + 1`).
- **Ownership chain before the leak:**
  `alice` (stack, main) -> Person struct (heap, 16 bytes, 0x4a8c480) -> `name` field
  -> name block (heap, 6 bytes, 0x4a8c4d0).
  The only pointer to the name block is stored **inside** the Person struct.
- **Misuse:** line 69 calls `person_free_partial(alice)`, which only does `free(p)`
  (line 41). The struct is freed, but `p->name` is never freed first. Freeing the
  struct destroys the only pointer to the name block, so the block becomes
  unreachable while still allocated: a leak due to lost ownership.
- **Why "definitely lost" and not "indirectly lost":** "indirectly lost" means the
  only pointers to a block are inside another block that is itself lost but still
  allocated. Here the parent struct was already freed, so no pointer to the name
  block exists anywhere (no stack variable, no live heap block). With no pointer at
  all, Memcheck classifies it as definitely lost.
- **Why bob does not leak:** main frees in the correct order: `free(bob->name)`
  (line 66) and then `free(bob)` (line 67). The inner block is freed while the
  pointer to it is still readable.
- **CERT rule:** MEM31-C (free dynamically allocated memory when no longer needed).

### Heap summary explained

    in use at exit: 6 bytes in 1 blocks
    total heap usage: 5 allocs, 4 frees, 1,066 bytes allocated

- The program itself calls `malloc` 4 times: Person alice (16 bytes), "Alice" (6),
  Person bob (16), "Bob" (4) = 42 bytes.
- The 5th allocation (1,066 - 42 = 1,024 bytes) is the stdout buffer allocated
  internally by `printf`. It is freed by the C library at exit, so it is not a leak.
  Its size depends on where stdout goes: 1,024 bytes when stdout is a terminal
  (this run), 4,096 bytes when stdout is redirected to a file or a pipe.
- Frees: bob->name, bob, alice struct, stdout buffer = 4. The missing free is alice->name.
- `in use at exit: 6 bytes` matches exactly the leaked "Alice" name block.
- `sizeof(Person)` is 16: `char *` (8) + `int` (4) + 4 bytes of padding for alignment.

### Uninitialised values

None reported. Every byte that is read was written first: the name bytes and
`'\0'` are written in the loop (lines 28 to 30) and `age` at line 32.

---

## 2. aliasing_example.c

Memory state (from memory_maps.md): one heap block of 20 bytes (5 ints) allocated at
line 12, pointed to by both `a` and `b` (0x4a8c480 under Valgrind). Line 38 frees it
through `a`, so both pointers become dangling.

### Issue 1: invalid read (use-after-free), line 42

    Invalid read of size 4
       at 0x1092F5: main (aliasing_example.c:42)
     Address 0x4a8c488 is 8 bytes inside a block of size 20 free'd
       at 0x484B27F: free
       by 0x1092D1: main (aliasing_example.c:38)
     Block was alloc'd at
       at 0x4848899: malloc
       by 0x1091E4: make_numbers (aliasing_example.c:12)
       by 0x109272: main (aliasing_example.c:30)

- **Classification:** use-after-free (read).
- **Memory object:** the 20-byte array allocated at line 12, freed at line 38.
- **Explanation:** `b[2]` reads the `int` at offset 2 x 4 = 8 bytes
  (0x4a8c480 + 8 = 0x4a8c488). Size 4 is `sizeof(int)`. The block's lifetime ended
  at line 38, so the read accesses memory that is no longer allocated. `b` was never
  modified by `free(a)`; it still holds the old address because it aliases `a`.
- **Observed effect:** a normal run printed a garbage value instead of 22, because
  the allocator reused the freed chunk for its own bookkeeping. Under Valgrind it
  printed 22, because Memcheck quarantines freed blocks instead of reusing them.

### Issue 2: invalid write (use-after-free), line 44

    Invalid write of size 4
       at 0x109315: main (aliasing_example.c:44)
     Address 0x4a8c48c is 12 bytes inside a block of size 20 free'd

- **Classification:** use-after-free (write).
- **Explanation:** `b[3] = 1234` writes 4 bytes at offset 3 x 4 = 12
  (0x4a8c480 + 12 = 0x4a8c48c) in the freed block. Writing is more dangerous than
  reading: it can corrupt allocator metadata or the data of a new allocation that
  reuses this memory. The program did not crash, which does not make the write valid.

### Issue 3: invalid read (use-after-free), line 45

    Invalid read of size 4
       at 0x109323: main (aliasing_example.c:45)
     Address 0x4a8c48c is 12 bytes inside a block of size 20 free'd

- **Classification:** use-after-free (read).
- **Explanation:** `printf` reads `b[3]` back, offset 12 in the same freed block.
  It prints 1234 only because nothing reused the memory between lines 44 and 45.

### Heap summary

    in use at exit: 0 bytes in 0 blocks
    total heap usage: 2 allocs, 2 frees, 1,044 bytes allocated
    All heap blocks were freed -- no leaks are possible
    ERROR SUMMARY: 3 errors from 3 contexts

- No leak: the block was freed. The bug is not a missing free but use after the free.
- `2 allocs`: the array (20 bytes) + the stdout buffer from `printf`
  (1,044 - 20 = 1,024 bytes).

### What Valgrind does not report: line 40

Line 40 prints the value of `b` after the free. Valgrind is silent because it only
reads the stack variable `b`, not the freed block. It is still undefined behavior
(CERT MEM30-C), and GCC 13 rejects it with `-Werror=use-after-free`.
Valgrind tracks heap memory accesses, not the validity of pointer values.

---

## 3. AI Corrections

### Correction 1: stdout buffer size explained backwards

- **AI said:** "The first time printf writes to stdout when stdout isn't connected to
  an interactive terminal (or under Valgrind's redirected output), the C standard
  library allocates a 1,024-byte output buffer on the heap."
- **Why it is wrong:** The condition is reversed. In this run only stderr was
  redirected (`2> ~/vg_heap.txt`), so stdout **was** a terminal, and the buffer was
  1,024 bytes. Running the same program with stdout sent to a pipe
  (`valgrind ./heap_example | cat`) reports `5 allocs, 4 frees, 4,138 bytes allocated`:
  4,138 - 42 = 4,096 bytes. So glibc allocates 1,024 bytes when stdout is a terminal
  and 4,096 bytes when it is a pipe or a file. Also, Valgrind does not redirect
  stdout; it only writes its own messages to stderr.
- **Correct version:** The 5th allocation is the stdout buffer created by `printf`.
  Its size depends on the type of stdout: 1,024 bytes for a terminal (this run),
  4,096 bytes for a pipe or a regular file. It is not part of the program's own
  allocations and is freed by the C library at exit.

### What the AI got right
- The program calls `malloc` 4 times (16 + 6 + 16 + 4 = 42 bytes).
- `sizeof(Person)` is 16 because of 4 bytes of padding.
- The leaked block is `alice->name` (6 bytes), and it is "definitely lost" because
  the Person struct that held the only pointer to it was already freed.
- If `alice` had never been freed, the struct would be definitely lost and the name
  indirectly lost.
