#ifndef STORAGE_H
#define STORAGE_H

#include "list.h"

/*
 * Load student records from filepath into list.
 * Each valid line has the format: usn|name|branch|semester|cgpa
 * Empty lines, '#' comments, duplicate USNs, and malformed lines are skipped.
 * If the file does not exist yet, returns 1 with an empty list.
 */
int storage_load(const char *filepath, StudentList *list);

/*
 * Save all student records in list to filepath in pipe-delimited format.
 * Returns 1 on success, 0 on I/O error.
 */
int storage_save(const char *filepath, const StudentList *list);

#endif /* STORAGE_H */
