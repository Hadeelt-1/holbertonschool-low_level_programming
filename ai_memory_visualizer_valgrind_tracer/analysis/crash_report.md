# Crash Report: crash_example.c

**AI usage:** an LLM assistant was used to generate a first draft of the analysis.
Every claim was checked against the source code, the program output and the
Valgrind output; errors found in the AI output are documented in the corrections section.

## 1. Description of the crash

- **Program:** `crash_example` (compiled with `-Wall -Wextra -Werror -pedantic -std=gnu89 -g`).
- **Observed result:** the process is killed by signal 11 (SIGSEGV),
  "Segmentation fault (core dumped)", exit status 139 (128 + 11).
- **Faulting instruction:** the write `nums[0] = 42;` at line 32.
- **Valgrind evidence:**

      Invalid write of size 4
         at main (crash_example.c:32)
       Address 0x0 is not stack'd, malloc'd or (recently) free'd
      Process terminating with default action of signal 11 (SIGSEGV)
       Access not within mapped region at address 0x0

  "size 4" is `sizeof(int)`, and address `0x0` is `NULL + 0 * sizeof(int)`.
- Lines 34 and 36 are never executed: the process dies at line 32.

## 2. Root cause analysis (causal chain)

| Step | Line | Event | Memory state |
|------|------|-------|--------------|
| 1 | 24-25 | `nums = NULL`, `n = 0` | main frame (stack): nums = NULL, n = 0 |
| 2 | 30 | `allocate_numbers(0)` is called | new frame (stack): n = 0, arr = NULL, i = 0 |
| 3 | 9-10 | `n <= 0` is true, the function returns `NULL` | `malloc` is **never called**; heap is untouched |
| 4 | 30 | return value stored in `nums` | allocate_numbers frame is gone; nums = NULL |
| 5 | 32 | `nums[0] = 42` writes 4 bytes at address 0x0 | invalid write |
| 6 | - | page 0 is not mapped; the CPU raises a page fault, the kernel sends SIGSEGV | process terminated |

**Root cause:** `main` uses the return value of `allocate_numbers` without
checking it for `NULL`. `allocate_numbers` behaves correctly: returning `NULL`
for `n <= 0` is its documented failure signal. The defect is in the caller,
which ignores that signal.

## 3. Why the memory access is invalid

- **Category of undefined behavior:** NULL pointer dereference
  (CERT C rule EXP34-C: do not dereference null pointers).
- **Stack or heap?** Neither for the target.
  The pointer variable `nums` lives on the **stack** (main's frame), and its
  value is `NULL`. The accessed address, `0x0`, belongs to no object: it is
  not on the stack, not in any heap block, and not freed memory. No heap
  memory is involved at all, because `malloc` was never reached.
- **Why it crashes every time:** Linux never maps the lowest page of the
  address space (`vm.mmap_min_addr`), precisely so that NULL dereferences
  trap. A write to address 0 always hits an unmapped page, so the fault is
  deterministic on this platform. In terms of the C standard, however, the
  behavior is undefined; the crash is the platform's consequence of it, not a
  guarantee of the language.

### Other details in the Valgrind output

- `still reachable: 1,024 bytes in 1 blocks`: the stdout buffer allocated by
  `printf`. It was not freed because the process was killed by a signal before
  normal exit cleanup. It is not a leak in the program's logic.
- The message "If you believe this happened as a result of a stack overflow..."
  is a generic hint Valgrind prints for every SIGSEGV. It is not a diagnosis:
  the faulting address is 0x0, there is no recursion, and the stack is small.

## 4. Critique of AI explanations

The AI was asked: "This program crashes with a segmentation fault. What are the
possible causes and possible fixes?"

| AI claim | Assessment | Reason |
|----------|------------|--------|
| "`allocate_numbers(0)` hits `if (n <= 0) return NULL;`, so `nums` is `NULL`. Executing `nums[0] = 42;` immediately dereferences `NULL`." | **Correct** | This is the actual root cause and matches the Valgrind evidence (invalid write of size 4 at address 0x0, line 32). |
| "Even if `n` were positive, `malloc` can return `NULL` on allocation failure." | **Speculative** | A real defect in the code, but not a cause of this crash: `malloc` is never called in this run. Valgrind reports `1 allocs`, which is the stdout buffer; if `allocate_numbers` had called `malloc` there would be 2. |
| "Out-of-bounds write risk if `n` changes: writing to indices `>= n` would be out of bounds." | **Incorrect / irrelevant** | No index `>= n` is ever written. The AI itself admits `nums[0]` is valid whenever `n >= 1`, so this "cause" cannot produce this crash. |
| Presenting the crash as having several "possible causes" | **Misleading** | The crash is deterministic and has exactly one cause: `n == 0` makes the function return `NULL`, and `main` dereferences it unchecked. A list of possibilities treats a fully explainable fault as uncertain. |
| Fix 1 message: "safe handling of NULL / zero-length allocation" | **Incorrect wording** | There is no zero-length allocation: `allocate_numbers` returns before reaching `malloc`. |
| Fix 1: check `if (!nums)` in `main` | **Correct** | This fixes the defect where it is: in the caller that ignores the failure signal. |
| Fix 2: "set `n` to at least 1" | **Hides the bug** | Avoids the crash for this input only; any later call with `n <= 0` would crash again unless the check from Fix 1 is kept. |
| Fix 3: distinguish "zero elements" from "allocation failed" | **Correct** | Valid design improvement: today `NULL` means two different things. |

**Omissions in the AI answer:**
- It never says where the memory is: `nums` is a stack variable in `main` holding
  `NULL`, and the target address `0x0` is neither stack nor heap.
- It does not explain why the fault is deterministic: Linux never maps page 0, so a
  write to address 0 always traps.
- It does not name the CERT rule (EXP34-C, do not dereference null pointers).

## 5. Suggested fix (optional, not applied)

> **Suggested fix, not applied to the code.**

Check the return value before using it:

    nums = allocate_numbers(n);
    if (nums == NULL)
    {
        fprintf(stderr, "allocate_numbers failed for n=%d\n", n);
        return 1;
    }

Changing `n` to a positive value would hide the crash for this input but would
not fix the defect: any caller passing `n <= 0`, or any `malloc` failure, would
crash again.
