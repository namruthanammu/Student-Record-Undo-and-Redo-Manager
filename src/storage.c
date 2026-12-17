#include "storage.h"

#include <stdio.h>
#include <string.h>

/* Split a line into exactly 5 fields separated by '|'. Returns 1 if exact, 0 otherwise. */
static int split_pipe_fields(char *line, char *fields[5]) {
    int count = 0;
    char *cursor = line;

    fields[count++] = cursor;
    while (*cursor != '\0') {
        if (*cursor == '|') {
            if (count >= 5) {
                return 0; /* Too many fields */
            }
            *cursor = '\0';
            fields[count++] = cursor + 1;
        }
        cursor++;
    }

    return (count == 5);
}

int storage_load(const char *filepath, StudentList *list) {
    if (filepath == NULL || filepath[0] == '\0' || list == NULL) {
        return 0;
    }

    FILE *fp = fopen(filepath, "r");
    if (fp == NULL) {
        /* Missing data file on first run is valid: start with an empty list */
        return 1;
    }

    char line[512];
    while (fgets(line, sizeof(line), fp) != NULL) {
        size_t len = strlen(line);

        /* If the line exceeded our buffer without a newline, discard the rest and skip it */
        if (len == sizeof(line) - 1 && line[len - 1] != '\n') {
            int ch;
            while ((ch = fgetc(fp)) != '\n' && ch != EOF) {
            }
            continue;
        }

        /* Strip trailing \r and \n */
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[--len] = '\0';
        }

        /* Skip blank lines or comment lines */
        if (len == 0 || line[0] == '#') {
            continue;
        }

        char *fields[5];
        if (!split_pipe_fields(line, fields)) {
            continue;
        }

        Student s;
        char err[128];
        if (!student_validate_and_build(fields[0], fields[1], fields[2],
                                        fields[3], fields[4], &s,
                                        err, sizeof(err))) {
            continue;
        }

        /* Skip duplicate USNs in file */
        if (list_find_by_usn(list, s.usn, NULL) != NULL) {
            continue;
        }

        if (!list_append(list, &s)) {
            fclose(fp);
            return 0;
        }
    }

    fclose(fp);
    return 1;
}

int storage_save(const char *filepath, const StudentList *list) {
    if (filepath == NULL || filepath[0] == '\0' || list == NULL) {
        return 0;
    }

    FILE *fp = fopen(filepath, "w");
    if (fp == NULL) {
        return 0;
    }

    for (StudentNode *cur = list->head; cur != NULL; cur = cur->next) {
        if (fprintf(fp, "%s|%s|%s|%d|%.2f\n",
                    cur->data.usn,
                    cur->data.name,
                    cur->data.branch,
                    cur->data.semester,
                    cur->data.cgpa) < 0) {
            fclose(fp);
            return 0;
        }
    }

    if (ferror(fp) || fclose(fp) != 0) {
        return 0;
    }
    return 1;
}
