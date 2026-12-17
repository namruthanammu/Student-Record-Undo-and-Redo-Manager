#include "list.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Helper to write a formatted error message safely */
static void set_err(char *err_msg, size_t err_sz, const char *text) {
    if (err_msg != NULL && err_sz > 0) {
        snprintf(err_msg, err_sz, "%s", text);
    }
}

/*
 * Validate a text field:
 * 1. Reject NULL pointers.
 * 2. Reject '|', '\n', '\r', and any ASCII control characters anywhere in raw input.
 * 3. Trim leading and trailing spaces/tabs.
 * 4. Reject empty string or length exceeding max_len.
 */
static int validate_text_field(const char *raw,
                               const char *label,
                               size_t max_len,
                               char *dst,
                               size_t dst_sz,
                               char *err_msg,
                               size_t err_sz) {
    if (raw == NULL) {
        snprintf(err_msg, err_sz, "%s cannot be empty.", label);
        return 0;
    }

    /* Check raw input for '|' or newline/control characters before trimming */
    for (size_t i = 0; raw[i] != '\0'; i++) {
        unsigned char ch = (unsigned char) raw[i];
        if (ch == '|') {
            snprintf(err_msg, err_sz, "%s cannot contain the '|' character.", label);
            return 0;
        }
        if (ch == '\n' || ch == '\r') {
            snprintf(err_msg, err_sz, "%s cannot contain newline characters.", label);
            return 0;
        }
        if (ch < 0x20 && ch != '\t') {
            snprintf(err_msg, err_sz, "%s contains invalid control characters.", label);
            return 0;
        }
    }

    /* Find trimmed start and end */
    size_t start = 0;
    while (raw[start] == ' ' || raw[start] == '\t') {
        start++;
    }

    size_t len = strlen(raw);
    size_t end = len;
    while (end > start && (raw[end - 1] == ' ' || raw[end - 1] == '\t')) {
        end--;
    }

    size_t trimmed_len = end - start;
    if (trimmed_len == 0) {
        snprintf(err_msg, err_sz, "%s cannot be empty.", label);
        return 0;
    }

    if (trimmed_len > max_len || trimmed_len >= dst_sz) {
        snprintf(err_msg, err_sz, "%s must be at most %zu characters.", label, max_len);
        return 0;
    }

    memcpy(dst, raw + start, trimmed_len);
    dst[trimmed_len] = '\0';
    return 1;
}

/* Trim whitespace from a short numeric input into buf */
static int copy_trimmed_num(const char *raw,
                            const char *label,
                            char *buf,
                            size_t buf_sz,
                            char *err_msg,
                            size_t err_sz) {
    if (raw == NULL) {
        snprintf(err_msg, err_sz, "%s cannot be empty.", label);
        return 0;
    }

    for (size_t i = 0; raw[i] != '\0'; i++) {
        unsigned char ch = (unsigned char) raw[i];
        if (ch == '|' || ch == '\n' || ch == '\r') {
            snprintf(err_msg, err_sz, "%s contains invalid characters.", label);
            return 0;
        }
    }

    size_t start = 0;
    while (raw[start] == ' ' || raw[start] == '\t') {
        start++;
    }
    size_t end = strlen(raw);
    while (end > start && (raw[end - 1] == ' ' || raw[end - 1] == '\t')) {
        end--;
    }

    size_t len = end - start;
    if (len == 0) {
        snprintf(err_msg, err_sz, "%s cannot be empty.", label);
        return 0;
    }
    if (len >= buf_sz) {
        snprintf(err_msg, err_sz, "%s is not a valid number.", label);
        return 0;
    }

    memcpy(buf, raw + start, len);
    buf[len] = '\0';
    return 1;
}

/* Parse semester string as strict base-10 integer within [1, 8] */
static int parse_semester(const char *raw, int *out_sem, char *err_msg, size_t err_sz) {
    char buf[32];
    if (!copy_trimmed_num(raw, "Semester", buf, sizeof(buf), err_msg, err_sz)) {
        return 0;
    }

    /* Require digits only (optional leading '+' rejected? allow digits only for clarity) */
    for (size_t i = 0; buf[i] != '\0'; i++) {
        if (!isdigit((unsigned char) buf[i])) {
            set_err(err_msg, err_sz, "Semester must be a whole number between 1 and 8.");
            return 0;
        }
    }

    errno = 0;
    char *endptr = NULL;
    long val = strtol(buf, &endptr, 10);
    if (errno != 0 || endptr == buf || *endptr != '\0') {
        set_err(err_msg, err_sz, "Semester must be a valid integer.");
        return 0;
    }

    if (val < MIN_SEMESTER || val > MAX_SEMESTER) {
        set_err(err_msg, err_sz, "Semester must be between 1 and 8.");
        return 0;
    }

    *out_sem = (int) val;
    return 1;
}

/* Parse CGPA string as strict decimal number within [0.00, 10.00] */
static int parse_cgpa(const char *raw, double *out_cgpa, char *err_msg, size_t err_sz) {
    char buf[32];
    if (!copy_trimmed_num(raw, "CGPA", buf, sizeof(buf), err_msg, err_sz)) {
        return 0;
    }

    /* Reject hex/exponent/signs so only clean decimal numbers like 8 or 8.75 pass */
    int dots = 0;
    int digits = 0;
    for (size_t i = 0; buf[i] != '\0'; i++) {
        if (isdigit((unsigned char) buf[i])) {
            digits++;
        } else if (buf[i] == '.') {
            dots++;
            if (dots > 1) {
                set_err(err_msg, err_sz, "CGPA must be a valid number between 0.00 and 10.00.");
                return 0;
            }
        } else {
            set_err(err_msg, err_sz, "CGPA must be a valid number between 0.00 and 10.00.");
            return 0;
        }
    }

    if (digits == 0) {
        set_err(err_msg, err_sz, "CGPA must be a valid number between 0.00 and 10.00.");
        return 0;
    }

    errno = 0;
    char *endptr = NULL;
    double val = strtod(buf, &endptr);
    if (errno != 0 || endptr == buf || *endptr != '\0' || !isfinite(val)) {
        set_err(err_msg, err_sz, "CGPA must be a valid number between 0.00 and 10.00.");
        return 0;
    }

    if (val < MIN_CGPA || val > MAX_CGPA) {
        set_err(err_msg, err_sz, "CGPA must be between 0.00 and 10.00.");
        return 0;
    }

    *out_cgpa = val;
    return 1;
}

int student_validate_and_build(const char *usn_raw,
                               const char *name_raw,
                               const char *branch_raw,
                               const char *sem_raw,
                               const char *cgpa_raw,
                               Student *out,
                               char *err_msg,
                               size_t err_sz) {
    if (out == NULL) {
        set_err(err_msg, err_sz, "Internal error: null student output.");
        return 0;
    }

    Student temp;
    memset(&temp, 0, sizeof(temp));

    if (!validate_text_field(usn_raw, "USN", MAX_USN_LEN, temp.usn, sizeof(temp.usn), err_msg, err_sz)) {
        return 0;
    }
    if (!validate_text_field(name_raw, "Name", MAX_NAME_LEN, temp.name, sizeof(temp.name), err_msg, err_sz)) {
        return 0;
    }
    if (!validate_text_field(branch_raw, "Branch", MAX_BRANCH_LEN, temp.branch, sizeof(temp.branch), err_msg, err_sz)) {
        return 0;
    }
    if (!parse_semester(sem_raw, &temp.semester, err_msg, err_sz)) {
        return 0;
    }
    if (!parse_cgpa(cgpa_raw, &temp.cgpa, err_msg, err_sz)) {
        return 0;
    }

    *out = temp;
    return 1;
}

int usn_equals_ignore_case(const char *a, const char *b) {
    if (a == NULL || b == NULL) {
        return 0;
    }
    while (*a != '\0' && *b != '\0') {
        if (tolower((unsigned char) *a) != tolower((unsigned char) *b)) {
            return 0;
        }
        a++;
        b++;
    }
    return (*a == '\0' && *b == '\0');
}

void list_init(StudentList *list) {
    if (list == NULL) {
        return;
    }
    list->head = NULL;
    list->count = 0;
}

void list_free(StudentList *list) {
    if (list == NULL) {
        return;
    }
    StudentNode *cur = list->head;
    while (cur != NULL) {
        StudentNode *next = cur->next;
        free(cur);
        cur = next;
    }
    list->head = NULL;
    list->count = 0;
}

int list_insert_at(StudentList *list, const Student *s, int pos) {
    if (list == NULL || s == NULL || pos < 0 || pos > list->count) {
        return 0;
    }

    StudentNode *node = (StudentNode *) malloc(sizeof(StudentNode));
    if (node == NULL) {
        return 0;
    }
    node->data = *s;
    node->next = NULL;

    if (pos == 0) {
        node->next = list->head;
        list->head = node;
    } else {
        StudentNode *prev = list->head;
        for (int i = 0; i < pos - 1; i++) {
            prev = prev->next;
        }
        node->next = prev->next;
        prev->next = node;
    }

    list->count++;
    return 1;
}

int list_append(StudentList *list, const Student *s) {
    if (list == NULL) {
        return 0;
    }
    return list_insert_at(list, s, list->count);
}

int list_remove_at(StudentList *list, int pos, Student *removed) {
    if (list == NULL || pos < 0 || pos >= list->count || list->head == NULL) {
        return 0;
    }

    StudentNode *target = NULL;
    if (pos == 0) {
        target = list->head;
        list->head = target->next;
    } else {
        StudentNode *prev = list->head;
        for (int i = 0; i < pos - 1; i++) {
            prev = prev->next;
        }
        target = prev->next;
        prev->next = target->next;
    }

    if (removed != NULL) {
        *removed = target->data;
    }
    free(target);
    list->count--;
    return 1;
}

StudentNode *list_find_by_usn(const StudentList *list, const char *usn, int *pos_out) {
    if (list == NULL || usn == NULL) {
        return NULL;
    }

    int idx = 0;
    for (StudentNode *cur = list->head; cur != NULL; cur = cur->next) {
        if (usn_equals_ignore_case(cur->data.usn, usn)) {
            if (pos_out != NULL) {
                *pos_out = idx;
            }
            return cur;
        }
        idx++;
    }
    return NULL;
}

StudentNode *list_get_at(const StudentList *list, int pos) {
    if (list == NULL || pos < 0 || pos >= list->count) {
        return NULL;
    }

    StudentNode *cur = list->head;
    for (int i = 0; i < pos && cur != NULL; i++) {
        cur = cur->next;
    }
    return cur;
}
