#include "records.h"
#include "storage.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void assert_student_eq(const Student *s,
                              const char *usn,
                              const char *name,
                              const char *branch,
                              int sem,
                              double cgpa) {
    assert(s != NULL);
    assert(strcmp(s->usn, usn) == 0);
    assert(strcmp(s->name, name) == 0);
    assert(strcmp(s->branch, branch) == 0);
    assert(s->semester == sem);
    assert(fabs(s->cgpa - cgpa) < 0.001);
}

static void test_add_edit_delete_undo_redo(void) {
    RecordManager rm;
    char msg[256];
    assert(rm_init(&rm, NULL) == 1);

    /* Add */
    assert(rm_add_student(&rm, "1MS23CS101", "Alice", "CSE", "4", "9.10", msg, sizeof(msg)) == RM_OK);
    assert(rm.students.count == 1);
    assert(rm.undo_stack.count == 1);
    assert(rm.redo_stack.count == 0);
    assert(rm.history.count == 1);
    assert(strcmp(rm.history.head->action, "ADD") == 0);

    /* Undo ADD */
    assert(rm_undo(&rm, msg, sizeof(msg)) == RM_OK);
    assert(rm.students.count == 0);
    assert(rm.undo_stack.count == 0);
    assert(rm.redo_stack.count == 1);
    assert(strcmp(rm.history.head->action, "UNDO ADD") == 0);

    /* Redo ADD */
    assert(rm_redo(&rm, msg, sizeof(msg)) == RM_OK);
    assert(rm.students.count == 1);
    assert(rm.undo_stack.count == 1);
    assert(rm.redo_stack.count == 0);
    assert_student_eq(&list_get_at(&rm.students, 0)->data, "1MS23CS101", "Alice", "CSE", 4, 9.10);
    assert(strcmp(rm.history.head->action, "REDO ADD") == 0);

    /* Edit */
    assert(rm_edit_student(&rm, "1MS23CS101", "Alice Rao", "ISE", "5", "9.45", msg, sizeof(msg)) == RM_OK);
    assert_student_eq(&list_get_at(&rm.students, 0)->data, "1MS23CS101", "Alice Rao", "ISE", 5, 9.45);
    assert(rm.undo_stack.count == 2);

    /* Undo EDIT */
    assert(rm_undo(&rm, msg, sizeof(msg)) == RM_OK);
    assert_student_eq(&list_get_at(&rm.students, 0)->data, "1MS23CS101", "Alice", "CSE", 4, 9.10);
    assert(strcmp(rm.history.head->action, "UNDO EDIT") == 0);

    /* Redo EDIT */
    assert(rm_redo(&rm, msg, sizeof(msg)) == RM_OK);
    assert_student_eq(&list_get_at(&rm.students, 0)->data, "1MS23CS101", "Alice Rao", "ISE", 5, 9.45);
    assert(strcmp(rm.history.head->action, "REDO EDIT") == 0);

    /* Delete */
    assert(rm_delete_student(&rm, "1MS23CS101", msg, sizeof(msg)) == RM_OK);
    assert(rm.students.count == 0);
    assert(rm.undo_stack.count == 3);

    /* Undo DELETE */
    assert(rm_undo(&rm, msg, sizeof(msg)) == RM_OK);
    assert(rm.students.count == 1);
    assert_student_eq(&list_get_at(&rm.students, 0)->data, "1MS23CS101", "Alice Rao", "ISE", 5, 9.45);
    assert(strcmp(rm.history.head->action, "UNDO DELETE") == 0);

    /* Redo DELETE */
    assert(rm_redo(&rm, msg, sizeof(msg)) == RM_OK);
    assert(rm.students.count == 0);
    assert(strcmp(rm.history.head->action, "REDO DELETE") == 0);

    rm_free(&rm);
    printf("PASS: test_add_edit_delete_undo_redo\n");
}

static void test_delete_positions_and_undo(void) {
    RecordManager rm;
    char msg[256];
    assert(rm_init(&rm, NULL) == 1);

    assert(rm_add_student(&rm, "U1", "Head", "CSE", "1", "8.00", msg, sizeof(msg)) == RM_OK);
    assert(rm_add_student(&rm, "U2", "Middle", "ECE", "2", "8.50", msg, sizeof(msg)) == RM_OK);
    assert(rm_add_student(&rm, "U3", "Tail", "ISE", "3", "9.00", msg, sizeof(msg)) == RM_OK);

    /* Delete from HEAD (pos 0), then undo -> must return to index 0 */
    assert(rm_delete_student(&rm, "U1", msg, sizeof(msg)) == RM_OK);
    assert(rm.students.count == 2);
    assert(strcmp(list_get_at(&rm.students, 0)->data.usn, "U2") == 0);
    assert(rm_undo(&rm, msg, sizeof(msg)) == RM_OK);
    assert(rm.students.count == 3);
    assert(strcmp(list_get_at(&rm.students, 0)->data.usn, "U1") == 0);
    assert(strcmp(list_get_at(&rm.students, 1)->data.usn, "U2") == 0);
    assert(strcmp(list_get_at(&rm.students, 2)->data.usn, "U3") == 0);

    /* Delete from MIDDLE (pos 1), then undo -> must return to index 1 */
    assert(rm_delete_student(&rm, "U2", msg, sizeof(msg)) == RM_OK);
    assert(rm.students.count == 2);
    assert(strcmp(list_get_at(&rm.students, 0)->data.usn, "U1") == 0);
    assert(strcmp(list_get_at(&rm.students, 1)->data.usn, "U3") == 0);
    assert(rm_undo(&rm, msg, sizeof(msg)) == RM_OK);
    assert(rm.students.count == 3);
    assert(strcmp(list_get_at(&rm.students, 0)->data.usn, "U1") == 0);
    assert(strcmp(list_get_at(&rm.students, 1)->data.usn, "U2") == 0);
    assert(strcmp(list_get_at(&rm.students, 2)->data.usn, "U3") == 0);

    /* Delete from TAIL (pos 2), then undo -> must return to index 2 */
    assert(rm_delete_student(&rm, "U3", msg, sizeof(msg)) == RM_OK);
    assert(rm.students.count == 2);
    assert(strcmp(list_get_at(&rm.students, 1)->data.usn, "U2") == 0);
    assert(rm_undo(&rm, msg, sizeof(msg)) == RM_OK);
    assert(rm.students.count == 3);
    assert(strcmp(list_get_at(&rm.students, 0)->data.usn, "U1") == 0);
    assert(strcmp(list_get_at(&rm.students, 1)->data.usn, "U2") == 0);
    assert(strcmp(list_get_at(&rm.students, 2)->data.usn, "U3") == 0);

    rm_free(&rm);
    printf("PASS: test_delete_positions_and_undo\n");
}

static void test_redo_cleared_and_empty_stacks(void) {
    RecordManager rm;
    char msg[256];
    assert(rm_init(&rm, NULL) == 1);

    /* Empty stacks must fail cleanly */
    assert(rm_undo(&rm, msg, sizeof(msg)) == RM_ERR_EMPTY_STACK);
    assert(rm_redo(&rm, msg, sizeof(msg)) == RM_ERR_EMPTY_STACK);

    assert(rm_add_student(&rm, "U1", "One", "CSE", "1", "7.50", msg, sizeof(msg)) == RM_OK);
    assert(rm_add_student(&rm, "U2", "Two", "CSE", "2", "8.00", msg, sizeof(msg)) == RM_OK);

    assert(rm_undo(&rm, msg, sizeof(msg)) == RM_OK);
    assert(rm.redo_stack.count == 1);

    /* A failed operation must NOT clear redo stack */
    assert(rm_add_student(&rm, "", "Bad", "CSE", "2", "8.00", msg, sizeof(msg)) == RM_ERR_INVALID);
    assert(rm.redo_stack.count == 1);

    /* A new successful operation MUST clear redo stack */
    assert(rm_add_student(&rm, "U3", "Three", "ECE", "3", "8.25", msg, sizeof(msg)) == RM_OK);
    assert(rm.redo_stack.count == 0);
    assert(rm_redo(&rm, msg, sizeof(msg)) == RM_ERR_EMPTY_STACK);

    rm_free(&rm);
    printf("PASS: test_redo_cleared_and_empty_stacks\n");
}

static void test_validation_and_duplicate_usn(void) {
    RecordManager rm;
    char msg[256];
    assert(rm_init(&rm, NULL) == 1);

    assert(rm_add_student(&rm, "1MS23CS010", "Kiran", "CSE", "4", "8.80", msg, sizeof(msg)) == RM_OK);

    /* Case-insensitive duplicate USN */
    assert(rm_add_student(&rm, "1ms23cs010", "Other", "ISE", "4", "7.00", msg, sizeof(msg)) == RM_ERR_DUPLICATE);
    assert(rm.students.count == 1);
    assert(rm.undo_stack.count == 1);

    /* Empty fields */
    assert(rm_add_student(&rm, "   ", "Name", "CSE", "3", "8.0", msg, sizeof(msg)) == RM_ERR_INVALID);
    assert(rm_add_student(&rm, "U2", "", "CSE", "3", "8.0", msg, sizeof(msg)) == RM_ERR_INVALID);
    assert(rm_add_student(&rm, "U2", "Name", " ", "3", "8.0", msg, sizeof(msg)) == RM_ERR_INVALID);

    /* Disallowed '|' and newline */
    assert(rm_add_student(&rm, "U2|X", "Name", "CSE", "3", "8.0", msg, sizeof(msg)) == RM_ERR_INVALID);
    assert(rm_add_student(&rm, "U2", "Bad\nName", "CSE", "3", "8.0", msg, sizeof(msg)) == RM_ERR_INVALID);

    /* Length limits */
    assert(rm_add_student(&rm, "1234567890123456", "Name", "CSE", "3", "8.0", msg, sizeof(msg)) == RM_ERR_INVALID);
    assert(rm_add_student(&rm, "U2", "123456789012345678901234567890123456789012345678901", "CSE", "3", "8.0", msg, sizeof(msg)) == RM_ERR_INVALID);
    assert(rm_add_student(&rm, "U2", "Name", "1234567890123456789012345678901", "3", "8.0", msg, sizeof(msg)) == RM_ERR_INVALID);

    /* Ranges & non-numbers */
    assert(rm_add_student(&rm, "U2", "Name", "CSE", "0", "8.0", msg, sizeof(msg)) == RM_ERR_INVALID);
    assert(rm_add_student(&rm, "U2", "Name", "CSE", "9", "8.0", msg, sizeof(msg)) == RM_ERR_INVALID);
    assert(rm_add_student(&rm, "U2", "Name", "CSE", "3.5", "8.0", msg, sizeof(msg)) == RM_ERR_INVALID);
    assert(rm_add_student(&rm, "U2", "Name", "CSE", "abc", "8.0", msg, sizeof(msg)) == RM_ERR_INVALID);
    assert(rm_add_student(&rm, "U2", "Name", "CSE", "3", "-0.1", msg, sizeof(msg)) == RM_ERR_INVALID);
    assert(rm_add_student(&rm, "U2", "Name", "CSE", "3", "10.01", msg, sizeof(msg)) == RM_ERR_INVALID);
    assert(rm_add_student(&rm, "U2", "Name", "CSE", "3", "8.5xyz", msg, sizeof(msg)) == RM_ERR_INVALID);

    /* Unknown USN */
    assert(rm_edit_student(&rm, "UNKNOWN", "Name", "CSE", "3", "8.0", msg, sizeof(msg)) == RM_ERR_NOT_FOUND);
    assert(rm_delete_student(&rm, "UNKNOWN", msg, sizeof(msg)) == RM_ERR_NOT_FOUND);

    /* Confirm nothing changed after all failed calls */
    assert(rm.students.count == 1);
    assert(rm.undo_stack.count == 1);
    assert(rm.history.count == 1);

    rm_free(&rm);
    printf("PASS: test_validation_and_duplicate_usn\n");
}

static void test_history_limit_20(void) {
    RecordManager rm;
    char msg[256];
    assert(rm_init(&rm, NULL) == 1);

    for (int i = 1; i <= 25; i++) {
        char usn[16];
        snprintf(usn, sizeof(usn), "USN%02d", i);
        assert(rm_add_student(&rm, usn, "Student", "CSE", "4", "8.50", msg, sizeof(msg)) == RM_OK);
    }

    assert(rm.students.count == 25);
    assert(rm.history.count == HISTORY_MAX);

    /* Verify newest is first (USN25) and oldest kept is USN06 (20 entries total) */
    assert(strcmp(rm.history.head->usn, "USN25") == 0);

    HistoryNode *cur = rm.history.head;
    int actual_len = 0;
    const char *last_usn = NULL;
    while (cur != NULL) {
        actual_len++;
        last_usn = cur->usn;
        cur = cur->next;
    }
    assert(actual_len == 20);
    assert(strcmp(last_usn, "USN06") == 0);

    rm_free(&rm);
    printf("PASS: test_history_limit_20\n");
}

static void test_storage_bad_lines_and_persistence(void) {
    const char *tmp_path = "tests_temp_students.txt";
    FILE *fp = fopen(tmp_path, "w");
    assert(fp != NULL);
    fprintf(fp,
            "# comment line\n"
            "\n"
            "BAD_NO_PIPES\n"
            "1MS23CS001|Valid One|CSE|4|9.00\n"
            "1ms23cs001|Duplicate Case|ISE|4|8.00\n"
            "1MS23CS002||ISE|4|8.00\n"
            "1MS23CS003|Bad Sem|ECE|9|8.00\n"
            "1MS23CS004|Bad CGPA|ECE|4|abc\n"
            "1MS23CS005|Valid Two|MECH|6|7.85\n");
    fclose(fp);

    RecordManager rm;
    char msg[256];
    assert(rm_init(&rm, tmp_path) == 1);
    assert(rm.students.count == 2);
    assert(rm.undo_stack.count == 0);
    assert(rm.redo_stack.count == 0);
    assert(rm.history.count == 0);
    assert_student_eq(&list_get_at(&rm.students, 0)->data, "1MS23CS001", "Valid One", "CSE", 4, 9.00);
    assert_student_eq(&list_get_at(&rm.students, 1)->data, "1MS23CS005", "Valid Two", "MECH", 6, 7.85);

    /* Modify and persist */
    assert(rm_add_student(&rm, "1MS23CS006", "Valid Three", "AIML", "2", "9.50", msg, sizeof(msg)) == RM_OK);
    rm_free(&rm);

    /* Reload from disk */
    assert(rm_init(&rm, tmp_path) == 1);
    assert(rm.students.count == 3);
    assert(rm.undo_stack.count == 0);
    assert(rm.history.count == 0);
    assert_student_eq(&list_get_at(&rm.students, 2)->data, "1MS23CS006", "Valid Three", "AIML", 2, 9.50);
    rm_free(&rm);

    remove(tmp_path);
    printf("PASS: test_storage_bad_lines_and_persistence\n");
}

int main(void) {
    test_add_edit_delete_undo_redo();
    test_delete_positions_and_undo();
    test_redo_cleared_and_empty_stacks();
    test_validation_and_duplicate_usn();
    test_history_limit_20();
    test_storage_bad_lines_and_persistence();
    printf("ALL TESTS PASSED\n");
    return 0;
}
