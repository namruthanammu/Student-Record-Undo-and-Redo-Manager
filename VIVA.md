# VIVA Guide — Rewind (Student Record Undo & Redo Manager)

## 1. Simple Explanation of Each File

- **`include/list.h` & `src/list.c`**
  Defines the `Student` structure (`usn`, `name`, `branch`, `semester`, `cgpa`) and a singly linked list (`StudentList` with `head` and `count`). Supports appending at the end, inserting at a specific 0-based index (used when undoing a delete), removing at an index, case-insensitive USN lookup, and validating all user inputs.
- **`include/stack.h` & `src/stack.c`**
  Defines `Operation` (`type`, `before`, `after`, `position`) and `OpStack` — a linked-list implementation of a stack with `stack_push`, `stack_pop`, `stack_peek`, `stack_is_empty`, and `stack_clear`. Stores full `Student` copies by value, never pointers to list nodes.
- **`include/storage.h` & `src/storage.c`**
  Reads and writes `data/students.txt` using `|` as the delimiter (`usn|name|branch|semester|cgpa`). Skips empty, comment, duplicate, or malformed lines safely on load.
- **`include/records.h` & `src/records.c`**
  Contains `RecordManager`, which coordinates the student list, `undo_stack`, `redo_stack`, `history` linked list (newest first, capped at 20), and persistence. Implements `rm_add_student`, `rm_edit_student`, `rm_delete_student`, `rm_undo`, and `rm_redo`.
- **`include/server.h` & `src/server.c`**
  Embeds the Mongoose HTTP server (`127.0.0.1:8080`). Serves static files from `web/` and handles `/api/*` endpoints, decoding URL-encoded form data and escaping all JSON output strings.
- **`src/main.c`**
  Program entry point: loads `data/students.txt`, starts the HTTP server, and frees all dynamic memory when `Ctrl+C` is pressed.
- **`web/index.html`, `web/style.css`, `web/app.js`**
  Plain frontend UI. Displays counts, form, searchable table, both stacks with `TOP` marked, and history. All DSA logic stays in C; JS inserts text safely using `textContent`.
- **`tests/test_records.c`**
  Automated C unit tests verifying add/edit/delete, undo/redo, head/middle/tail delete-undo, redo clearing, empty stacks, duplicate USN, validation, history limit of 20, and file persistence.

---

## 2. Why Stacks Are Used for Undo and Redo

1. **LIFO Order Matches Human Expectations:** When you make changes $A \rightarrow B \rightarrow C$, the first change you want to undo is always the **most recent** one ($C$), then $B$, then $A$. A stack's Last-In, First-Out (LIFO) property models this naturally.
2. **Two Stacks Enable Reversible History:**
   - **Undo Stack** holds operations that have been applied and can be reversed.
   - **Redo Stack** holds operations that were just undone and can be reapplied.
   - Undoing moves the top `Operation` from Undo $\rightarrow$ Redo. Redoing moves it from Redo $\rightarrow$ Undo.
3. **Why New Operations Clear the Redo Stack:** If you undo a change and then make a brand-new edit, you have branched onto a new timeline; the old undone future is no longer valid, so `stack_clear(&redo_stack)` prevents inconsistent states.
4. **Why Linked-List Stacks:** Unlike fixed-size arrays, a linked-list stack grows dynamically with `malloc` and never hits an arbitrary capacity limit.
5. **Why Copies Instead of Node Pointers:** When a student node is deleted and freed, a pointer to that `StudentNode` would become a **dangling pointer**. Storing `Student before` and `Student after` by value keeps every `Operation` completely self-contained.

---

## 3. Worked Undo / Redo Example

Suppose the student list starts empty `[]`, `Undo = []`, `Redo = []`:

1. **Add `U1` (Alice, Sem 4, CGPA 8.50)**
   - List: `[U1]` (at position `0`)
   - Undo Stack (top first): `[ADD U1 @ pos 0]`
   - Redo Stack: `[]`
2. **Add `U2` (Bob, Sem 4, CGPA 9.00)**
   - List: `[U1, U2]`
   - Undo Stack (top first): `[ADD U2 @ pos 1, ADD U1 @ pos 0]`
   - Redo Stack: `[]`
3. **Edit `U1` (CGPA 8.50 $\rightarrow$ 8.90)**
   - List: `[U1(8.90), U2]`
   - Undo Stack (top first): `[EDIT U1 @ pos 0 (8.50->8.90), ADD U2, ADD U1]`
   - Redo Stack: `[]`
4. **Delete `U1` (at position `0`)**
   - List: `[U2]`
   - Undo Stack (top first): `[DELETE U1 @ pos 0, EDIT U1, ADD U2, ADD U1]`
   - Redo Stack: `[]`
5. **Click UNDO (reverses `DELETE U1`)**
   - Pops `DELETE U1 @ pos 0` from Undo, reinserts `U1(8.90)` at index `0`, pushes to Redo.
   - List: `[U1(8.90), U2]` (exact original position restored!)
   - Undo Stack (top first): `[EDIT U1, ADD U2, ADD U1]`
   - Redo Stack (top first): `[DELETE U1 @ pos 0]`
6. **Click UNDO again (reverses `EDIT U1`)**
   - Pops `EDIT U1` from Undo, restores `before` (`CGPA 8.50`), pushes to Redo.
   - List: `[U1(8.50), U2]`
   - Undo Stack: `[ADD U2, ADD U1]`
   - Redo Stack (top first): `[EDIT U1, DELETE U1 @ pos 0]`
7. **Click REDO (reapplies `EDIT U1`)**
   - Pops `EDIT U1` from Redo, applies `after` (`CGPA 8.90`), pushes back to Undo.
   - List: `[U1(8.90), U2]`
   - Undo Stack (top first): `[EDIT U1, ADD U2, ADD U1]`
   - Redo Stack: `[DELETE U1 @ pos 0]`
8. **Add `U3` (new forward operation)**
   - List: `[U1(8.90), U2, U3]`
   - Undo Stack (top first): `[ADD U3 @ pos 2, EDIT U1, ADD U2, ADD U1]`
   - Redo Stack is **cleared**: `[]`

---

## 4. Time Complexity of Each Operation

Let $N$ = number of students in the singly linked list, $R$ = size of Redo stack, and $H \le 20$ = history entries:

| Operation | Time Complexity | Reason |
|---|---|---|
| `Add Student` | $O(N)$ | Duplicate USN check + traversing to end of singly linked list; `stack_push` is $O(1)$. |
| `Edit Student` | $O(N)$ | Linear search by USN in singly linked list; updating fields and `stack_push` are $O(1)$. |
| `Delete Student` | $O(N)$ | Linear search by USN + unlinking at position; `stack_push` is $O(1)$. |
| `Undo` | $O(N)$ | `stack_pop` and `stack_push` are $O(1)$; list reinsertion/removal at `op.position` takes $O(N)$ in worst case. |
| `Redo` | $O(N)$ | `stack_pop` and `stack_push` are $O(1)$; list reinsertion/removal at `op.position` takes $O(N)$ in worst case. |
| `Stack Push / Pop / Peek / isEmpty` | $O(1)$ | Operates directly on the `top` pointer of the linked-list stack. |
| `Stack Clear` | $O(R)$ | Frees each node in the Redo stack one by one. |
| `History Add` | $O(1)$ | Prepends at head and trims beyond fixed constant `HISTORY_MAX = 20` ($O(20) = O(1)$). |
| `Save / Load File` | $O(N)$ | Writes or reads all $N$ student records sequentially. |

---

## 5. 15 Viva Questions with Answers

1. **Q: Why did you choose a singly linked list for students instead of a fixed-size array?**
   **A:** A singly linked list grows and shrinks dynamically with `malloc` and `free`, so there is no fixed student limit and deleting from the middle does not require shifting array elements.
2. **Q: How does `Undo` restore a deleted student to the exact same row?**
   **A:** Before deleting, `rm_delete_student` saves the student's 0-based `position` inside `Operation.position`. On Undo, `list_insert_at` walks to `position - 1` and links the student back at that exact index.
3. **Q: Why do you store `Student before` and `Student after` structs inside `Operation` instead of `StudentNode *` pointers?**
   **A:** When a student node is deleted, `free()` releases that memory. A pointer to that node would become a dangling pointer. Storing full struct copies makes every stack node safe and independent.
4. **Q: What happens to the Redo stack when you perform a new Add/Edit/Delete after an Undo?**
   **A:** The Redo stack is cleared (`stack_clear`) because the new action starts a new edit timeline and the previously undone branch is no longer valid.
5. **Q: What happens if a validation check fails (e.g., duplicate USN or invalid CGPA)?**
   **A:** Validation runs completely before any list, stack, history, or file modification. A failed operation returns an error status and leaves all data structures and `students.txt` unchanged.
6. **Q: How do you check duplicate USNs regardless of letter case?**
   **A:** `usn_equals_ignore_case` compares characters using `tolower((unsigned char) ch)` so `1MS23CS001` and `1ms23cs001` are treated as the same USN.
7. **Q: Why can't the USN be edited once a student is added?**
   **A:** USN is the unique primary key identifying each student across the list, stacks, and history. Keeping it immutable avoids ambiguity when undoing/redoing edits.
8. **Q: How do you enforce the maximum 20 entries in the History list?**
   **A:** New entries are always inserted at `history.head` (newest first). If `history.count > 20`, `history_add` walks to the 20th node, disconnects `cur->next`, and frees the extra tail node.
9. **Q: Why are the Undo/Redo stacks and History empty after restarting the program?**
   **A:** Only persistent student records are saved to `data/students.txt`. Undo/Redo stacks and session history represent in-memory session edits and start empty on each launch.
10. **Q: How do you prevent `|` or newline characters from corrupting `data/students.txt`?**
    **A:** Since `students.txt` uses `|` as the field separator and `\n` as the record separator, `validate_text_field` rejects any input containing `|`, `\n`, `\r`, or control characters before accepting it.
11. **Q: How does `storage_load` handle corrupted lines in `data/students.txt`?**
    **A:** It reads line by line, checks that there are exactly 4 `|` separators (5 fields), runs the same `student_validate_and_build` check, checks for duplicates, and skips any bad line without crashing.
12. **Q: Why did you compile with `-std=c11 -Wall -Wextra -Werror -Wpedantic`?**
    **A:** To ensure all project logic follows standard portable C11 with zero compiler warnings, unused variables, or implicit conversions.
13. **Q: What is the role of Mongoose in this project?**
    **A:** Mongoose (`mongoose.c` / `mongoose.h`) acts as a lightweight embedded HTTP server on `127.0.0.1:8080`. It serves the static `web/` files and routes `/api/*` requests to our C `RecordManager` functions.
14. **Q: How does the frontend prevent XSS (Cross-Site Scripting) when displaying student names or messages?**
    **A:** In `web/app.js`, every user-supplied value and server message is inserted into DOM elements using `.textContent` instead of `.innerHTML`, so characters like `<script>` are rendered strictly as plain text.
15. **Q: How does the server avoid memory leaks when stopped?**
    **A:** Pressing `Ctrl+C` triggers the `SIGINT` signal handler, which clears `s_keep_running`. The `mg_mgr_poll` loop exits, `mg_mgr_free` closes Mongoose sockets, and `rm_free` frees every node in `StudentList`, `undo_stack`, `redo_stack`, and `history`.
