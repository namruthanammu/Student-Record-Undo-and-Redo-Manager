# REWIND — Student Record Undo and Redo Manager

**Tagline:** *Every change has a way back.*

Rewind is a Data Structures and Algorithms (DSA) mini project written in **C11** with a plain **HTML/CSS/JavaScript** frontend served by the **Mongoose** embedded HTTP library (`127.0.0.1:8080`). All data structures, validation, undo/redo logic, and file persistence run in C.

## Features

- **Student Record CRUD:** Add, edit, and delete student records (`USN`, `Name`, `Branch`, `Semester`, `CGPA`).
- **Singly Linked List Storage:** Active students are maintained in insertion order in a singly linked list (`StudentList`).
- **Two-Stack Undo / Redo Engine:**
  - Every successful `ADD`, `EDIT`, or `DELETE` pushes a value copy of the `Operation` (including `before`, `after`, and list `position`) onto the **Undo Stack** and clears the **Redo Stack**.
  - **Undo** pops from the Undo Stack, reverses the operation in the list, and pushes it onto the Redo Stack.
  - **Redo** pops from the Redo Stack, reapplies the operation in the list, and pushes it back onto the Undo Stack.
- **Operation History (Max 20):** Linked list storing the 20 most recent actions (`ADD`, `EDIT`, `DELETE`, `UNDO ...`, `REDO ...`), USN, and timestamp, newest first.
- **File Persistence:** Automatically saves student records to `data/students.txt` after every successful change (including Undo and Redo) and reloads them on startup. Invalid lines in the file are skipped safely.
- **Strict C11 Validation:** Rejects empty fields, duplicate USNs (case-insensitive), out-of-range semester (`1–8`) or CGPA (`0.00–10.00`), non-numeric values, over-length fields, `|` delimiter characters, and newlines. Failed operations leave all data structures untouched.
- **Live DSA Visualizer UI:** Displays record/stack counts, search by USN or name, both stacks with `TOP` highlighted, history feed, and safe `textContent` rendering.

## How It Works

1. `main.c` initializes `RecordManager` (`rm_init`), loading `data/students.txt` into `StudentList` with empty Undo/Redo stacks and empty History.
2. `server.c` starts Mongoose on `http://127.0.0.1:8080`, serving `web/` static files and handling REST endpoints:
   - `GET /api/state` — returns students, Undo stack (top first), Redo stack (top first), history (newest first), and counts.
   - `POST /api/students/add` — URL-encoded `usn`, `name`, `branch`, `semester`, `cgpa`.
   - `POST /api/students/edit` — URL-encoded `usn` (immutable key), `name`, `branch`, `semester`, `cgpa`.
   - `POST /api/students/delete` — URL-encoded `usn`.
   - `POST /api/undo` — undoes the top operation.
   - `POST /api/redo` — redoes the top undone operation.
3. On `Ctrl+C` (`SIGINT`/`SIGTERM`), the event loop exits cleanly and `rm_free()` frees every linked-list node, stack node, and history node.

## Folder Structure

```text
rewind/
  src/
    main.c          Entry point, initializes RecordManager, starts server, cleans up
    server.c        Mongoose HTTP server, URL-encoded form parsing, JSON serialization
    list.c          Singly linked list of students + strict C11 input validation
    stack.c         Linked-list stack (push, pop, peek, isEmpty, clear)
    records.c       RecordManager (add, edit, delete, undo, redo, history list)
    storage.c       Pipe-delimited persistence to/from data/students.txt
  include/
    list.h
    stack.h
    records.h
    storage.h
    server.h
  third_party/
    mongoose/
      mongoose.c
      mongoose.h
  web/
    index.html
    style.css
    app.js
  data/
    students.txt
  tests/
    test_records.c  C unit tests for all DSA and validation rules
  build.ps1         PowerShell build script (builds rewind.exe & test_records.exe)
  run.ps1           PowerShell run script
  README.md
  VIVA.md
  .gitignore
```

## PowerShell Commands (Build, Run, Test)

Open PowerShell inside the `rewind` directory:

### Build (`rewind.exe` and `test_records.exe`)
```powershell
.\build.ps1
```

### Run Unit Tests
```powershell
.\test_records.exe
```

### Run the Web Server
```powershell
.\run.ps1
```
Then open **http://localhost:8080** (or **http://127.0.0.1:8080**) in your browser. Press `Ctrl+C` in PowerShell to stop the server cleanly.

If port `8080` is already in use by another program on your machine, pass an alternate port:
```powershell
.\run.ps1 -Port 18080
```
