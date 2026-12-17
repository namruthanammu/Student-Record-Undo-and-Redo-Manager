#include "records.h"
#include "server.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
    int port = 5050;

    if (argc >= 2) {
        char *endptr = NULL;
        long parsed = strtol(argv[1], &endptr, 10);
        if (argv[1][0] == '\0' || *endptr != '\0' || parsed < 1 || parsed > 65535) {
            fprintf(stderr, "Usage: %s [port 1-65535]\n", argv[0]);
            return 1;
        }
        port = (int) parsed;
    }

    /* A hosting service sets PORT and needs the server reachable from outside.
       On your own laptop PORT is not set, so it stays private (127.0.0.1). */
    const char *host = "127.0.0.1";
    const char *env_port = getenv("PORT");
    if (env_port != NULL && atoi(env_port) > 0) {
        host = "0.0.0.0";
        port = atoi(env_port);
    }

    char listen_url[64];
    snprintf(listen_url, sizeof(listen_url), "http://%s:%d", host, port);

    RecordManager rm;
    if (!rm_init(&rm, "data/students.txt")) {
        fprintf(stderr, "Error: Failed to initialize Rewind from data/students.txt\n");
        rm_free(&rm);
        return 1;
    }

    int exit_code = server_run(&rm, "web", listen_url);

    /* Free all linked lists, stacks, and history entries on exit */
    rm_free(&rm);
    return exit_code;
}
