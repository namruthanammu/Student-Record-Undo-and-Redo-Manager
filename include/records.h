#ifndef RECORDS_H
#define RECORDS_H

#include "list.h"
#include "stack.h"
#include <stddef.h>

#define HISTORY_MAX 20

/* One entry in the recent operations history list */
typedef struct HistoryNode {
    char action[24];            /* ADD, EDIT, DELETE, UNDO ..., REDO ... */
    char usn[MAX_USN_LEN + 1];
    char timestamp[24];         /* YYYY-MM-DD HH:MM:SS */
    struct HistoryNode *next;
} HistoryNode;

/* Singly linked list of recent history entries (newest at head, max 20) */
typedef struct HistoryList {
    HistoryNode *head;
    int count;
} HistoryList;

/* Status codes returned by RecordManager operations */
typedef enum RmStatus {
    RM_OK = 0,
    RM_ERR_INVALID = 1,
    RM_ERR_DUPLICATE = 2,
    RM_ERR_NOT_FOUND = 3,
    RM_ERR_EMPTY_STACK = 4,
    RM_ERR_MEMORY = 5,
    RM_ERR_IO = 6
} RmStatus;

/* Central manager holding students, undo stack, redo stack, history, and file path */
typedef struct RecordManager {
    StudentList students;
    OpStack undo_stack;
    OpStack redo_stack;
    HistoryList history;
    char data_file[260];
} RecordManager;

/* Initialize history list */
void history_init(HistoryList *history);

/* Free all nodes in the history list */
void history_free(HistoryList *history);

/* Prepend a new history entry (newest first), trimming past HISTORY_MAX (20) */
int history_add(HistoryList *history, const char *action, const char *usn);

/* Initialize manager, load students from data_file (if provided), stacks/history start empty */
int rm_init(RecordManager *rm, const char *data_file);

/* Free all dynamically allocated memory owned by the manager */
void rm_free(RecordManager *rm);

/* Add a new student at the end of the list, push to undo stack, clear redo stack, log & save */
RmStatus rm_add_student(RecordManager *rm,
                        const char *usn,
                        const char *name,
                        const char *branch,
                        const char *sem_str,
                        const char *cgpa_str,
                        char *msg,
                        size_t msg_sz);

/* Edit an existing student (USN cannot be changed), push to undo stack, clear redo stack, log & save */
RmStatus rm_edit_student(RecordManager *rm,
                         const char *usn,
                         const char *name,
                         const char *branch,
                         const char *sem_str,
                         const char *cgpa_str,
                         char *msg,
                         size_t msg_sz);

/* Delete an existing student by USN, push to undo stack, clear redo stack, log & save */
RmStatus rm_delete_student(RecordManager *rm,
                           const char *usn,
                           char *msg,
                           size_t msg_sz);

/* Undo the most recent operation on the undo stack and push it onto the redo stack */
RmStatus rm_undo(RecordManager *rm, char *msg, size_t msg_sz);

/* Redo the most recent undone operation on the redo stack and push it back onto the undo stack */
RmStatus rm_redo(RecordManager *rm, char *msg, size_t msg_sz);

#endif /* RECORDS_H */
