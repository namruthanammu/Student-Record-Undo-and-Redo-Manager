#ifndef LIST_H
#define LIST_H

#include <stddef.h>

/* Maximum field lengths required by the specification */
#define MAX_USN_LEN    15
#define MAX_NAME_LEN   50
#define MAX_BRANCH_LEN 30

#define MIN_SEMESTER 1
#define MAX_SEMESTER 8
#define MIN_CGPA     0.0
#define MAX_CGPA     10.0

/* A single student record stored by value inside list nodes and operations */
typedef struct Student {
    char usn[MAX_USN_LEN + 1];
    char name[MAX_NAME_LEN + 1];
    char branch[MAX_BRANCH_LEN + 1];
    int semester;
    double cgpa;
} Student;

/* One node in the singly linked list of students */
typedef struct StudentNode {
    Student data;
    struct StudentNode *next;
} StudentNode;

/* Singly linked list head + count of active students */
typedef struct StudentList {
    StudentNode *head;
    int count;
} StudentList;

/* Initialize an empty student list */
void list_init(StudentList *list);

/* Free all nodes in the student list and reset count to 0 */
void list_free(StudentList *list);

/* Append a copy of student s to the end of the list. Returns 1 on success, 0 on error. */
int list_append(StudentList *list, const Student *s);

/* Insert a copy of student s at 0-based position pos (0..count). Returns 1 on success, 0 on error. */
int list_insert_at(StudentList *list, const Student *s, int pos);

/* Remove node at 0-based pos. If removed != NULL, store the deleted Student copy there. */
int list_remove_at(StudentList *list, int pos, Student *removed);

/* Find student by USN (case-insensitive). Returns node pointer or NULL; sets *pos_out if non-NULL. */
StudentNode *list_find_by_usn(const StudentList *list, const char *usn, int *pos_out);

/* Return node pointer at 0-based index pos, or NULL if out of bounds. */
StudentNode *list_get_at(const StudentList *list, int pos);

/* Portable case-insensitive string equality check for USNs. Returns 1 if equal, 0 otherwise. */
int usn_equals_ignore_case(const char *a, const char *b);

/*
 * Validate and parse raw string inputs into a Student struct.
 * Checks empty fields, disallowed characters ('|', newlines, control chars),
 * length bounds, integer semester (1-8), and numeric CGPA (0.00-10.00).
 * Returns 1 if valid, 0 otherwise and writes a clear explanation into err_msg.
 */
int student_validate_and_build(const char *usn_raw,
                               const char *name_raw,
                               const char *branch_raw,
                               const char *sem_raw,
                               const char *cgpa_raw,
                               Student *out,
                               char *err_msg,
                               size_t err_sz);

#endif /* LIST_H */
