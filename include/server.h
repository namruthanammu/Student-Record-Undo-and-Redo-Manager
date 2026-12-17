#ifndef SERVER_H
#define SERVER_H

#include "records.h"

/*
 * Start the Mongoose HTTP server on http://127.0.0.1:5050, serving static files
 * from web_dir and handling all API endpoints using rm.
 * Runs until Ctrl+C (SIGINT/SIGTERM) sets the internal stop flag.
 * Returns 0 on clean exit, 1 on startup failure.
 */
int server_run(RecordManager *rm, const char *web_dir, const char *listen_url);

#endif /* SERVER_H */
