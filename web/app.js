(function () {
  "use strict";

  const form = document.getElementById("student-form");
  const formTitle = document.getElementById("form-title");
  const formModeBadge = document.getElementById("form-mode-badge");
  const submitBtn = document.getElementById("submit-btn");
  const cancelEditBtn = document.getElementById("cancel-edit-btn");

  const usnInput = document.getElementById("usn");
  const nameInput = document.getElementById("name");
  const branchInput = document.getElementById("branch");
  const semesterInput = document.getElementById("semester");
  const cgpaInput = document.getElementById("cgpa");

  const undoBtn = document.getElementById("undo-btn");
  const redoBtn = document.getElementById("redo-btn");
  const searchInput = document.getElementById("search-input");

  const countStudents = document.getElementById("count-students");
  const countUndo = document.getElementById("count-undo");
  const countRedo = document.getElementById("count-redo");

  const studentsTbody = document.getElementById("students-tbody");
  const undoStackList = document.getElementById("undo-stack-list");
  const redoStackList = document.getElementById("redo-stack-list");
  const historyList = document.getElementById("history-list");

  const statusBanner = document.getElementById("status-banner");
  const serverWarning = document.getElementById("server-warning");

  let isEditMode = false;
  let cachedState = {
    counts: { students: 0, undo: 0, redo: 0 },
    students: [],
    undo: [],
    redo: [],
    history: []
  };

  function showMessage(text, isSuccess) {
    statusBanner.textContent = text;
    statusBanner.className = "banner " + (isSuccess ? "banner-success" : "banner-error");
  }

  function showServerWarning(visible) {
    if (visible) {
      serverWarning.classList.remove("hidden");
    } else {
      serverWarning.classList.add("hidden");
    }
  }

  function enterAddMode() {
    isEditMode = false;
    formTitle.textContent = "Add Student";
    formModeBadge.textContent = "NEW";
    formModeBadge.className = "badge badge-add";
    submitBtn.textContent = "Add Student";
    cancelEditBtn.classList.add("hidden");
    usnInput.readOnly = false;
    form.reset();
  }

  function enterEditMode(student) {
    isEditMode = true;
    formTitle.textContent = "Edit Student";
    formModeBadge.textContent = "EDIT";
    formModeBadge.className = "badge badge-edit";
    submitBtn.textContent = "Save Changes";
    cancelEditBtn.classList.remove("hidden");

    usnInput.value = student.usn;
    usnInput.readOnly = true;
    nameInput.value = student.name;
    branchInput.value = student.branch;
    semesterInput.value = String(student.semester);
    cgpaInput.value = Number(student.cgpa).toFixed(2);
    nameInput.focus();
  }

  function badgeClassForType(type) {
    if (type === "ADD") return "badge badge-add";
    if (type === "EDIT") return "badge badge-edit";
    if (type === "DELETE") return "badge badge-delete";
    if (type.indexOf("UNDO") === 0) return "badge badge-undo";
    if (type.indexOf("REDO") === 0) return "badge badge-redo";
    return "badge";
  }

  function renderStudentsTable() {
    const query = searchInput.value.trim().toLowerCase();
    studentsTbody.textContent = "";

    const filtered = cachedState.students.filter(function (s) {
      if (!query) return true;
      return (
        s.usn.toLowerCase().indexOf(query) !== -1 ||
        s.name.toLowerCase().indexOf(query) !== -1
      );
    });

    if (filtered.length === 0) {
      const tr = document.createElement("tr");
      const td = document.createElement("td");
      td.colSpan = 7;
      td.className = "empty-cell";
      td.textContent = cachedState.students.length === 0
        ? "No student records yet. Add one using the form."
        : "No students match your search.";
      tr.appendChild(td);
      studentsTbody.appendChild(tr);
      return;
    }

    filtered.forEach(function (student, idx) {
      const tr = document.createElement("tr");

      const cIdx = document.createElement("td");
      cIdx.textContent = String(idx + 1);

      const cUsn = document.createElement("td");
      const strongUsn = document.createElement("strong");
      strongUsn.textContent = student.usn;
      cUsn.appendChild(strongUsn);

      const cName = document.createElement("td");
      cName.textContent = student.name;

      const cBranch = document.createElement("td");
      cBranch.textContent = student.branch;

      const cSem = document.createElement("td");
      cSem.textContent = String(student.semester);

      const cCgpa = document.createElement("td");
      cCgpa.textContent = Number(student.cgpa).toFixed(2);

      const cActions = document.createElement("td");
      cActions.className = "actions-cell";

      const editBtn = document.createElement("button");
      editBtn.type = "button";
      editBtn.className = "btn btn-sm btn-edit";
      editBtn.textContent = "Edit";
      editBtn.addEventListener("click", function () {
        enterEditMode(student);
      });

      const delBtn = document.createElement("button");
      delBtn.type = "button";
      delBtn.className = "btn btn-sm btn-delete";
      delBtn.textContent = "Delete";
      delBtn.addEventListener("click", function () {
        handleDelete(student);
      });

      cActions.appendChild(editBtn);
      cActions.appendChild(delBtn);

      tr.appendChild(cIdx);
      tr.appendChild(cUsn);
      tr.appendChild(cName);
      tr.appendChild(cBranch);
      tr.appendChild(cSem);
      tr.appendChild(cCgpa);
      tr.appendChild(cActions);

      studentsTbody.appendChild(tr);
    });
  }

  function renderStack(container, items, emptyText) {
    container.textContent = "";
    if (!items || items.length === 0) {
      const li = document.createElement("li");
      li.className = "empty-item";
      li.textContent = emptyText;
      container.appendChild(li);
      return;
    }

    items.forEach(function (op, index) {
      const li = document.createElement("li");
      li.className = "stack-item" + (index === 0 ? " stack-item-top" : "");

      const topRow = document.createElement("div");
      topRow.className = "item-row";

      const leftGroup = document.createElement("div");
      const typeBadge = document.createElement("span");
      typeBadge.className = badgeClassForType(op.type);
      typeBadge.textContent = op.type;

      const usnSpan = document.createElement("strong");
      usnSpan.textContent = " " + op.usn;

      leftGroup.appendChild(typeBadge);
      leftGroup.appendChild(usnSpan);
      topRow.appendChild(leftGroup);

      if (index === 0) {
        const topBadge = document.createElement("span");
        topBadge.className = "badge badge-top";
        topBadge.textContent = "TOP";
        topRow.appendChild(topBadge);
      }

      const detail = document.createElement("div");
      detail.className = "item-detail";
      if (op.type === "ADD" && op.after) {
        detail.textContent =
          "Added at pos " + op.position + ": " + op.after.name +
          " (" + op.after.branch + ", Sem " + op.after.semester +
          ", CGPA " + Number(op.after.cgpa).toFixed(2) + ")";
      } else if (op.type === "DELETE" && op.before) {
        detail.textContent =
          "Deleted from pos " + op.position + ": " + op.before.name +
          " (" + op.before.branch + ", Sem " + op.before.semester +
          ", CGPA " + Number(op.before.cgpa).toFixed(2) + ")";
      } else if (op.type === "EDIT" && op.before && op.after) {
        detail.textContent =
          "Pos " + op.position + ": " + op.before.name + " -> " + op.after.name +
          " (Sem " + op.before.semester + "->" + op.after.semester +
          ", CGPA " + Number(op.before.cgpa).toFixed(2) + "->" + Number(op.after.cgpa).toFixed(2) + ")";
      } else {
        detail.textContent = "Position " + op.position;
      }

      li.appendChild(topRow);
      li.appendChild(detail);
      container.appendChild(li);
    });
  }

  function renderHistory(items) {
    historyList.textContent = "";
    if (!items || items.length === 0) {
      const li = document.createElement("li");
      li.className = "empty-item";
      li.textContent = "No operations recorded yet.";
      historyList.appendChild(li);
      return;
    }

    items.forEach(function (entry) {
      const li = document.createElement("li");
      li.className = "history-item";

      const row = document.createElement("div");
      row.className = "item-row";

      const actionBadge = document.createElement("span");
      actionBadge.className = badgeClassForType(entry.action);
      actionBadge.textContent = entry.action;

      const usnStrong = document.createElement("strong");
      usnStrong.textContent = entry.usn;

      row.appendChild(actionBadge);
      row.appendChild(usnStrong);

      const timeDiv = document.createElement("div");
      timeDiv.className = "item-detail";
      timeDiv.textContent = entry.time;

      li.appendChild(row);
      li.appendChild(timeDiv);
      historyList.appendChild(li);
    });
  }

  function renderAll(state) {
    cachedState = state;
    countStudents.textContent = String(state.counts.students);
    countUndo.textContent = String(state.counts.undo);
    countRedo.textContent = String(state.counts.redo);

    undoBtn.disabled = state.counts.undo === 0;
    redoBtn.disabled = state.counts.redo === 0;

    renderStudentsTable();
    renderStack(undoStackList, state.undo, "Undo stack is empty.");
    renderStack(redoStackList, state.redo, "Redo stack is empty.");
    renderHistory(state.history);
  }

  async function fetchState() {
    try {
      const res = await fetch("/api/state", { cache: "no-store" });
      if (!res.ok) {
        throw new Error("Server returned HTTP " + res.status);
      }
      const data = await res.json();
      if (!data.ok) {
        throw new Error(data.message || "Failed to load state");
      }
      showServerWarning(false);
      renderAll(data);
    } catch (err) {
      showServerWarning(true);
      undoBtn.disabled = true;
      redoBtn.disabled = true;
    }
  }

  async function postForm(url, paramsObj) {
    const body = new URLSearchParams(paramsObj || {});
    try {
      const res = await fetch(url, {
        method: "POST",
        headers: { "Content-Type": "application/x-www-form-urlencoded;charset=UTF-8" },
        body: body.toString()
      });
      const data = await res.json();
      showServerWarning(false);
      showMessage(data.message || (data.ok ? "Success" : "Request failed"), Boolean(data.ok));
      await fetchState();
      return Boolean(data.ok);
    } catch (err) {
      showServerWarning(true);
      showMessage("Cannot reach server at http://127.0.0.1:5050.", false);
      return false;
    }
  }

  form.addEventListener("submit", async function (event) {
    event.preventDefault();
    const payload = {
      usn: usnInput.value,
      name: nameInput.value,
      branch: branchInput.value,
      semester: semesterInput.value,
      cgpa: cgpaInput.value
    };

    const url = isEditMode ? "/api/students/edit" : "/api/students/add";
    const ok = await postForm(url, payload);
    if (ok) {
      enterAddMode();
    }
  });

  cancelEditBtn.addEventListener("click", function () {
    enterAddMode();
  });

  async function handleDelete(student) {
    const confirmed = window.confirm(
      "Delete student " + student.usn + " (" + student.name + ")?"
    );
    if (!confirmed) {
      return;
    }
    const ok = await postForm("/api/students/delete", { usn: student.usn });
    if (ok && isEditMode && usnInput.value.toLowerCase() === student.usn.toLowerCase()) {
      enterAddMode();
    }
  }

  undoBtn.addEventListener("click", async function () {
    const ok = await postForm("/api/undo", {});
    if (ok && isEditMode) {
      enterAddMode();
    }
  });

  redoBtn.addEventListener("click", async function () {
    const ok = await postForm("/api/redo", {});
    if (ok && isEditMode) {
      enterAddMode();
    }
  });

  searchInput.addEventListener("input", renderStudentsTable);

  if (window.location.protocol === "file:") {
    showServerWarning(true);
  }
  fetchState();
})();
