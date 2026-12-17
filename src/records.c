#include "records.h"
#include "storage.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void set_msg(char *msg, size_t msg_sz, const char *text) {
    if (msg != NULL && msg_sz > 0) {
        snprintf(msg, msg_sz, "%s", text);
    }
}

/* Format current local date/time into YYYY-MM-DD HH:MM:SS */
static void current_timestamp(char *buf, size_t buf_sz) {
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    if (tm_info == NULL || strftime(buf, buf_sz, "%Y-%m-%d %H:%M:%S", tm_info) == 0) {
        snprintf(buf, buf_sz, "0000-00-00 00:00:00");
    }
}

/* Save to disk if a data file path is configured */
static int save_if_configured(const RecordManager *rm) {
    if (rm->data_file[0] == '\0') {
        return 1;
    }
    return storage_save(rm->data_file, &rm->students);
}

void history_init(HistoryList *history) {
    if (history == NULL) {
        return;
    }
    history->head = NULL;
    history->count = 0;
}

void history_free(HistoryList *history) {
    if (history == NULL) {
        return;
    }
    HistoryNode *cur = history->head;
    while (cur != NULL) {
        HistoryNode *next = cur->next;
        free(cur);
        cur = next;
    }
    history->head = NULL;
    history->count = 0;
}

int history_add(HistoryList *history, const char *action, const char *usn) {
    if (history == NULL || action == NULL || usn == NULL) {
        return 0;
    }

    HistoryNode *node = (HistoryNode *) malloc(sizeof(HistoryNode));
    if (node == NULL) {
        return 0;
    }

    snprintf(node->action, sizeof(node->action), "%s", action);
    snprintf(node->usn, sizeof(node->usn), "%s", usn);
    current_timestamp(node->timestamp, sizeof(node->timestamp));

    /* Insert at head so newest entry is always first */
    node->next = history->head;
    history->head = node;
    history->count++;

    /* Keep at most HISTORY_MAX entries by dropping the oldest tail node */
    if (history->count > HISTORY_MAX) {
        HistoryNode *cur = history->head;
        for (int i = 1; i < HISTORY_MAX && cur != NULL; i++) {
            cur = cur->next;
        }
        if (cur != NULL && cur->next != NULL) {
            HistoryNode *to_free = cur->next;
            cur->next = NULL;
            while (to_free != NULL) {
                HistoryNode *next = to_free->next;
                free(to_free);
                to_free = next;
                history->count--;
            }
        }
    }

    return 1;
}

int rm_init(RecordManager *rm, const char *data_file) {
    if (rm == NULL) {
        return 0;
    }

    list_init(&rm->students);
    stack_init(&rm->undo_stack);
    stack_init(&rm->redo_stack);
    history_init(&rm->history);
    rm->data_file[0] = '\0';

    if (data_file != NULL && data_file[0] != '\0') {
        snprintf(rm->data_file, sizeof(rm->data_file), "%s", data_file);
        if (!storage_load(rm->data_file, &rm->students)) {
            list_free(&rm->students);
            return 0;
        }
    }

    return 1;
}

void rm_free(RecordManager *rm) {
    if (rm == NULL) {
        return;
    }
    list_free(&rm->students);
    stack_clear(&rm->undo_stack);
    stack_clear(&rm->redo_stack);
    history_free(&rm->history);
}

RmStatus rm_add_student(RecordManager *rm,
                        const char *usn,
                        const char *name,
                        const char *branch,
                        const char *sem_str,
                        const char *cgpa_str,
                        char *msg,
                        size_t msg_sz) {
    if (rm == NULL) {
        set_msg(msg, msg_sz, "Internal error: invalid record manager.");
        return RM_ERR_INVALID;
    }

    Student s;
    if (!student_validate_and_build(usn, name, branch, sem_str, cgpa_str, &s, msg, msg_sz)) {
        return RM_ERR_INVALID;
    }

    if (list_find_by_usn(&rm->students, s.usn, NULL) != NULL) {
        snprintf(msg, msg_sz, "Duplicate USN: student '%s' already exists.", s.usn);
        return RM_ERR_DUPLICATE;
    }

    int insert_pos = rm->students.count;
    if (!list_append(&rm->students, &s)) {
        set_msg(msg, msg_sz, "Memory allocation failed while adding student.");
        return RM_ERR_MEMORY;
    }

    Operation op;
    memset(&op, 0, sizeof(op));
    op.type = OP_ADD;
    op.after = s;
    op.position = insert_pos;

    if (!stack_push(&rm->undo_stack, &op)) {
        list_remove_at(&rm->students, insert_pos, NULL);
        set_msg(msg, msg_sz, "Memory allocation failed while recording undo operation.");
        return RM_ERR_MEMORY;
    }

    if (!save_if_configured(rm)) {
        stack_pop(&rm->undo_stack, NULL);
        list_remove_at(&rm->students, insert_pos, NULL);
        set_msg(msg, msg_sz, "Failed to save student records to file.");
        return RM_ERR_IO;
    }

    /* New forward change invalidates any previously undone redo branch */
    stack_clear(&rm->redo_stack);
    history_add(&rm->history, "ADD", s.usn);

    snprintf(msg, msg_sz, "Added student %s (%s).", s.usn, s.name);
    return RM_OK;
}

RmStatus rm_edit_student(RecordManager *rm,
                         const char *usn,
                         const char *name,
                         const char *branch,
                         const char *sem_str,
                         const char *cgpa_str,
                         char *msg,
                         size_t msg_sz) {
    if (rm == NULL) {
        set_msg(msg, msg_sz, "Internal error: invalid record manager.");
        return RM_ERR_INVALID;
    }

    Student updated;
    if (!student_validate_and_build(usn, name, branch, sem_str, cgpa_str, &updated, msg, msg_sz)) {
        return RM_ERR_INVALID;
    }

    int pos = -1;
    StudentNode *node = list_find_by_usn(&rm->students, updated.usn, &pos);
    if (node == NULL) {
        snprintf(msg, msg_sz, "Student with USN '%s' was not found.", updated.usn);
        return RM_ERR_NOT_FOUND;
    }

    /* Preserve original USN casing so USN cannot be edited */
    Student old_copy = node->data;
    snprintf(updated.usn, sizeof(updated.usn), "%s", old_copy.usn);

    Operation op;
    memset(&op, 0, sizeof(op));
    op.type = OP_EDIT;
    op.before = old_copy;
    op.after = updated;
    op.position = pos;

    node->data = updated;

    if (!stack_push(&rm->undo_stack, &op)) {
        node->data = old_copy;
        set_msg(msg, msg_sz, "Memory allocation failed while recording undo operation.");
        return RM_ERR_MEMORY;
    }

    if (!save_if_configured(rm)) {
        stack_pop(&rm->undo_stack, NULL);
        node->data = old_copy;
        set_msg(msg, msg_sz, "Failed to save student records to file.");
        return RM_ERR_IO;
    }

    stack_clear(&rm->redo_stack);
    history_add(&rm->history, "EDIT", updated.usn);

    snprintf(msg, msg_sz, "Updated student %s (%s).", updated.usn, updated.name);
    return RM_OK;
}

RmStatus rm_delete_student(RecordManager *rm,
                           const char *usn,
                           char *msg,
                           size_t msg_sz) {
    if (rm == NULL) {
        set_msg(msg, msg_sz, "Internal error: invalid record manager.");
        return RM_ERR_INVALID;
    }

    /* Trim leading/trailing spaces on USN lookup without requiring other fields */
    Student probe;
    char dummy_err[128];
    if (!student_validate_and_build(usn, "dummy", "dummy", "1", "0", &probe, dummy_err, sizeof(dummy_err))) {
        set_msg(msg, msg_sz, dummy_err);
        return RM_ERR_INVALID;
    }

    int pos = -1;
    if (list_find_by_usn(&rm->students, probe.usn, &pos) == NULL) {
        snprintf(msg, msg_sz, "Student with USN '%s' was not found.", probe.usn);
        return RM_ERR_NOT_FOUND;
    }

    Student removed;
    if (!list_remove_at(&rm->students, pos, &removed)) {
        set_msg(msg, msg_sz, "Failed to delete student record.");
        return RM_ERR_NOT_FOUND;
    }

    Operation op;
    memset(&op, 0, sizeof(op));
    op.type = OP_DELETE;
    op.before = removed;
    op.position = pos;

    if (!stack_push(&rm->undo_stack, &op)) {
        list_insert_at(&rm->students, &removed, pos);
        set_msg(msg, msg_sz, "Memory allocation failed while recording undo operation.");
        return RM_ERR_MEMORY;
    }

    if (!save_if_configured(rm)) {
        stack_pop(&rm->undo_stack, NULL);
        list_insert_at(&rm->students, &removed, pos);
        set_msg(msg, msg_sz, "Failed to save student records to file.");
        return RM_ERR_IO;
    }

    stack_clear(&rm->redo_stack);
    history_add(&rm->history, "DELETE", removed.usn);

    snprintf(msg, msg_sz, "Deleted student %s (%s).", removed.usn, removed.name);
    return RM_OK;
}

RmStatus rm_undo(RecordManager *rm, char *msg, size_t msg_sz) {
    if (rm == NULL) {
        set_msg(msg, msg_sz, "Internal error: invalid record manager.");
        return RM_ERR_INVALID;
    }

    if (stack_is_empty(&rm->undo_stack)) {
        set_msg(msg, msg_sz, "Nothing to undo. The undo stack is empty.");
        return RM_ERR_EMPTY_STACK;
    }

    Operation op;
    stack_pop(&rm->undo_stack, &op);

    int ok = 0;
    const char *usn = "";
    char hist_action[24];

    if (op.type == OP_ADD) {
        usn = op.after.usn;
        /* Remove the student that was added */
        StudentNode *at_pos = list_get_at(&rm->students, op.position);
        int remove_pos = op.position;
        if (at_pos == NULL || !usn_equals_ignore_case(at_pos->data.usn, usn)) {
            list_find_by_usn(&rm->students, usn, &remove_pos);
        }
        ok = list_remove_at(&rm->students, remove_pos, NULL);
        snprintf(hist_action, sizeof(hist_action), "UNDO ADD");
    } else if (op.type == OP_DELETE) {
        usn = op.before.usn;
        /* Reinsert deleted student at the exact same position */
        int insert_pos = op.position;
        if (insert_pos < 0) insert_pos = 0;
        if (insert_pos > rm->students.count) insert_pos = rm->students.count;
        ok = list_insert_at(&rm->students, &op.before, insert_pos);
        snprintf(hist_action, sizeof(hist_action), "UNDO DELETE");
    } else if (op.type == OP_EDIT) {
        usn = op.before.usn;
        /* Restore old field values */
        StudentNode *node = list_get_at(&rm->students, op.position);
        if (node == NULL || !usn_equals_ignore_case(node->data.usn, usn)) {
            node = list_find_by_usn(&rm->students, usn, NULL);
        }
        if (node != NULL) {
            node->data = op.before;
            ok = 1;
        }
        snprintf(hist_action, sizeof(hist_action), "UNDO EDIT");
    } else {
        set_msg(msg, msg_sz, "Unknown operation on undo stack.");
        return RM_ERR_INVALID;
    }

    if (!ok) {
        stack_push(&rm->undo_stack, &op);
        set_msg(msg, msg_sz, "Failed to undo operation.");
        return RM_ERR_MEMORY;
    }

    if (!stack_push(&rm->redo_stack, &op)) {
        /* Roll back reverse change if pushing to redo fails */
        if (op.type == OP_ADD) {
            list_insert_at(&rm->students, &op.after, op.position);
        } else if (op.type == OP_DELETE) {
            list_remove_at(&rm->students, op.position, NULL);
        } else if (op.type == OP_EDIT) {
            StudentNode *node = list_find_by_usn(&rm->students, usn, NULL);
            if (node != NULL) node->data = op.after;
        }
        stack_push(&rm->undo_stack, &op);
        set_msg(msg, msg_sz, "Memory allocation failed while pushing to redo stack.");
        return RM_ERR_MEMORY;
    }

    if (!save_if_configured(rm)) {
        stack_pop(&rm->redo_stack, NULL);
        if (op.type == OP_ADD) {
            list_insert_at(&rm->students, &op.after, op.position);
        } else if (op.type == OP_DELETE) {
            list_remove_at(&rm->students, op.position, NULL);
        } else if (op.type == OP_EDIT) {
            StudentNode *node = list_find_by_usn(&rm->students, usn, NULL);
            if (node != NULL) node->data = op.after;
        }
        stack_push(&rm->undo_stack, &op);
        set_msg(msg, msg_sz, "Failed to save student records to file.");
        return RM_ERR_IO;
    }

    history_add(&rm->history, hist_action, usn);
    snprintf(msg, msg_sz, "Undid %s for %s.", op_type_name(op.type), usn);
    return RM_OK;
}

RmStatus rm_redo(RecordManager *rm, char *msg, size_t msg_sz) {
    if (rm == NULL) {
        set_msg(msg, msg_sz, "Internal error: invalid record manager.");
        return RM_ERR_INVALID;
    }

    if (stack_is_empty(&rm->redo_stack)) {
        set_msg(msg, msg_sz, "Nothing to redo. The redo stack is empty.");
        return RM_ERR_EMPTY_STACK;
    }

    Operation op;
    stack_pop(&rm->redo_stack, &op);

    int ok = 0;
    const char *usn = "";
    char hist_action[24];

    if (op.type == OP_ADD) {
        usn = op.after.usn;
        int insert_pos = op.position;
        if (insert_pos < 0) insert_pos = 0;
        if (insert_pos > rm->students.count) insert_pos = rm->students.count;
        ok = list_insert_at(&rm->students, &op.after, insert_pos);
        snprintf(hist_action, sizeof(hist_action), "REDO ADD");
    } else if (op.type == OP_DELETE) {
        usn = op.before.usn;
        StudentNode *at_pos = list_get_at(&rm->students, op.position);
        int remove_pos = op.position;
        if (at_pos == NULL || !usn_equals_ignore_case(at_pos->data.usn, usn)) {
            list_find_by_usn(&rm->students, usn, &remove_pos);
        }
        ok = list_remove_at(&rm->students, remove_pos, NULL);
        snprintf(hist_action, sizeof(hist_action), "REDO DELETE");
    } else if (op.type == OP_EDIT) {
        usn = op.after.usn;
        StudentNode *node = list_get_at(&rm->students, op.position);
        if (node == NULL || !usn_equals_ignore_case(node->data.usn, usn)) {
            node = list_find_by_usn(&rm->students, usn, NULL);
        }
        if (node != NULL) {
            node->data = op.after;
            ok = 1;
        }
        snprintf(hist_action, sizeof(hist_action), "REDO EDIT");
    } else {
        set_msg(msg, msg_sz, "Unknown operation on redo stack.");
        return RM_ERR_INVALID;
    }

    if (!ok) {
        stack_push(&rm->redo_stack, &op);
        set_msg(msg, msg_sz, "Failed to redo operation.");
        return RM_ERR_MEMORY;
    }

    if (!stack_push(&rm->undo_stack, &op)) {
        if (op.type == OP_ADD) {
            list_remove_at(&rm->students, op.position, NULL);
        } else if (op.type == OP_DELETE) {
            list_insert_at(&rm->students, &op.before, op.position);
        } else if (op.type == OP_EDIT) {
            StudentNode *node = list_find_by_usn(&rm->students, usn, NULL);
            if (node != NULL) node->data = op.before;
        }
        stack_push(&rm->redo_stack, &op);
        set_msg(msg, msg_sz, "Memory allocation failed while pushing to undo stack.");
        return RM_ERR_MEMORY;
    }

    if (!save_if_configured(rm)) {
        stack_pop(&rm->undo_stack, NULL);
        if (op.type == OP_ADD) {
            list_remove_at(&rm->students, op.position, NULL);
        } else if (op.type == OP_DELETE) {
            list_insert_at(&rm->students, &op.before, op.position);
        } else if (op.type == OP_EDIT) {
            StudentNode *node = list_find_by_usn(&rm->students, usn, NULL);
            if (node != NULL) node->data = op.before;
        }
        stack_push(&rm->redo_stack, &op);
        set_msg(msg, msg_sz, "Failed to save student records to file.");
        return RM_ERR_IO;
    }

    history_add(&rm->history, hist_action, usn);
    snprintf(msg, msg_sz, "Redid %s for %s.", op_type_name(op.type), usn);
    return RM_OK;
}
