#include "server.h"
#include "mongoose.h"

#include <signal.h>
#include <stdio.h>
#include <string.h>

/* Flag cleared by Ctrl+C / SIGTERM so the event loop exits and frees memory */
static volatile sig_atomic_t s_keep_running = 1;

static void handle_signal(int sig) {
    (void) sig;
    s_keep_running = 0;
}

/* Context passed to the Mongoose HTTP event handler */
typedef struct ServerContext {
    RecordManager *rm;
    const char *web_dir;
} ServerContext;

/* Append a raw C string into an mg_iobuf */
static void buf_puts(struct mg_iobuf *io, const char *s) {
    if (s != NULL) {
        size_t len = strlen(s);
        if (len > 0) {
            mg_iobuf_add(io, io->len, s, len);
        }
    }
}

/* Append a JSON-escaped string (wrapped in double quotes) into an mg_iobuf */
static void buf_put_json_str(struct mg_iobuf *io, const char *s) {
    buf_puts(io, "\"");
    if (s != NULL) {
        for (size_t i = 0; s[i] != '\0'; i++) {
            unsigned char ch = (unsigned char) s[i];
            switch (ch) {
                case '\"': buf_puts(io, "\\\""); break;
                case '\\': buf_puts(io, "\\\\"); break;
                case '\b': buf_puts(io, "\\b"); break;
                case '\f': buf_puts(io, "\\f"); break;
                case '\n': buf_puts(io, "\\n"); break;
                case '\r': buf_puts(io, "\\r"); break;
                case '\t': buf_puts(io, "\\t"); break;
                default:
                    if (ch < 0x20) {
                        char esc[8];
                        snprintf(esc, sizeof(esc), "\\u%04x", (unsigned int) ch);
                        buf_puts(io, esc);
                    } else {
                        mg_iobuf_add(io, io->len, &s[i], 1);
                    }
                    break;
            }
        }
    }
    buf_puts(io, "\"");
}

/* Append a Student object as JSON */
static void buf_put_student(struct mg_iobuf *io, const Student *s) {
    char num_buf[512];
    buf_puts(io, "{\"usn\":");
    buf_put_json_str(io, s->usn);
    buf_puts(io, ",\"name\":");
    buf_put_json_str(io, s->name);
    buf_puts(io, ",\"branch\":");
    buf_put_json_str(io, s->branch);
    snprintf(num_buf, sizeof(num_buf), ",\"semester\":%d,\"cgpa\":%.2f}",
             s->semester, s->cgpa);
    buf_puts(io, num_buf);
}

/* Append an entire OpStack as a JSON array (top of stack first) */
static void buf_put_stack(struct mg_iobuf *io, const OpStack *stack) {
    buf_puts(io, "[");
    int first = 1;
    for (StackNode *cur = stack->top; cur != NULL; cur = cur->next) {
        const Operation *op = &cur->op;
        const char *usn = (op->type == OP_DELETE) ? op->before.usn : op->after.usn;
        char pos_buf[32];

        if (!first) {
            buf_puts(io, ",");
        }
        first = 0;

        buf_puts(io, "{\"type\":");
        buf_put_json_str(io, op_type_name(op->type));
        buf_puts(io, ",\"usn\":");
        buf_put_json_str(io, usn);
        snprintf(pos_buf, sizeof(pos_buf), ",\"position\":%d", op->position);
        buf_puts(io, pos_buf);

        buf_puts(io, ",\"before\":");
        if (op->type == OP_EDIT || op->type == OP_DELETE) {
            buf_put_student(io, &op->before);
        } else {
            buf_puts(io, "null");
        }

        buf_puts(io, ",\"after\":");
        if (op->type == OP_ADD || op->type == OP_EDIT) {
            buf_put_student(io, &op->after);
        } else {
            buf_puts(io, "null");
        }

        buf_puts(io, "}");
    }
    buf_puts(io, "]");
}

/* Send a simple JSON {ok, message} reply */
static void reply_json_status(struct mg_connection *c, int http_status, int ok, const char *message) {
    struct mg_iobuf io;
    mg_iobuf_init(&io, 0, 256);

    buf_puts(&io, ok ? "{\"ok\":true,\"message\":" : "{\"ok\":false,\"message\":");
    buf_put_json_str(&io, message);
    buf_puts(&io, "}");

    mg_http_reply(c, http_status,
                  "Content-Type: application/json\r\nCache-Control: no-store\r\n",
                  "%.*s", (int) io.len, io.buf != NULL ? (const char *) io.buf : "{}");
    mg_iobuf_free(&io);
}

/* Send full state JSON for GET /api/state */
static void reply_full_state(struct mg_connection *c, const RecordManager *rm) {
    struct mg_iobuf io;
    mg_iobuf_init(&io, 0, 2048);

    char counts_buf[256];
    snprintf(counts_buf, sizeof(counts_buf),
             "{\"ok\":true,\"message\":\"State loaded\","
             "\"counts\":{\"students\":%d,\"undo\":%d,\"redo\":%d,\"history\":%d},",
             rm->students.count, rm->undo_stack.count,
             rm->redo_stack.count, rm->history.count);
    buf_puts(&io, counts_buf);

    /* Students array (insertion order) */
    buf_puts(&io, "\"students\":[");
    int first = 1;
    for (StudentNode *cur = rm->students.head; cur != NULL; cur = cur->next) {
        if (!first) buf_puts(&io, ",");
        first = 0;
        buf_put_student(&io, &cur->data);
    }
    buf_puts(&io, "],");

    /* Undo stack (top first) */
    buf_puts(&io, "\"undo\":");
    buf_put_stack(&io, &rm->undo_stack);
    buf_puts(&io, ",");

    /* Redo stack (top first) */
    buf_puts(&io, "\"redo\":");
    buf_put_stack(&io, &rm->redo_stack);
    buf_puts(&io, ",");

    /* History list (newest first, max 20) */
    buf_puts(&io, "\"history\":[");
    first = 1;
    for (HistoryNode *cur = rm->history.head; cur != NULL; cur = cur->next) {
        if (!first) buf_puts(&io, ",");
        first = 0;
        buf_puts(&io, "{\"action\":");
        buf_put_json_str(&io, cur->action);
        buf_puts(&io, ",\"usn\":");
        buf_put_json_str(&io, cur->usn);
        buf_puts(&io, ",\"time\":");
        buf_put_json_str(&io, cur->timestamp);
        buf_puts(&io, "}");
    }
    buf_puts(&io, "]}");

    mg_http_reply(c, 200,
                  "Content-Type: application/json\r\nCache-Control: no-store\r\n",
                  "%.*s", (int) io.len, io.buf != NULL ? (const char *) io.buf : "{}");
    mg_iobuf_free(&io);
}

/* Map RecordManager status code to an HTTP status code */
static int map_rm_status_to_http(RmStatus st, int is_create) {
    switch (st) {
        case RM_OK:
            return is_create ? 201 : 200;
        case RM_ERR_INVALID:
            return 400;
        case RM_ERR_NOT_FOUND:
            return 404;
        case RM_ERR_DUPLICATE:
        case RM_ERR_EMPTY_STACK:
            return 409;
        case RM_ERR_MEMORY:
        case RM_ERR_IO:
        default:
            return 500;
    }
}

/* Read a URL-encoded form parameter; returns 1 on success, 0 if malformed/too long */
static int read_form_field(const struct mg_str *body,
                           const char *name,
                           char *out,
                           size_t out_sz,
                           char *err,
                           size_t err_sz) {
    int rc = mg_http_get_var(body, name, out, out_sz);
    if (rc == -3) {
        snprintf(err, err_sz, "Field '%s' is invalid or exceeds maximum allowed input size.", name);
        return 0;
    }
    if (rc < 0) {
        /* Not found or empty body -> treat as empty string so C validator reports clear message */
        out[0] = '\0';
    }
    return 1;
}

static void handle_api(struct mg_connection *c, struct mg_http_message *hm, RecordManager *rm) {
    int is_get = (mg_strcasecmp(hm->method, mg_str("GET")) == 0);
    int is_post = (mg_strcasecmp(hm->method, mg_str("POST")) == 0);

    if (mg_strcmp(hm->uri, mg_str("/api/state")) == 0) {
        if (!is_get) {
            reply_json_status(c, 405, 0, "Method not allowed. Use GET for /api/state.");
            return;
        }
        reply_full_state(c, rm);
        return;
    }

    if (mg_strcmp(hm->uri, mg_str("/api/students/add")) == 0) {
        if (!is_post) {
            reply_json_status(c, 405, 0, "Method not allowed. Use POST.");
            return;
        }
        char usn[128], name[256], branch[128], sem[64], cgpa[64], msg[256];
        if (!read_form_field(&hm->body, "usn", usn, sizeof(usn), msg, sizeof(msg)) ||
            !read_form_field(&hm->body, "name", name, sizeof(name), msg, sizeof(msg)) ||
            !read_form_field(&hm->body, "branch", branch, sizeof(branch), msg, sizeof(msg)) ||
            !read_form_field(&hm->body, "semester", sem, sizeof(sem), msg, sizeof(msg)) ||
            !read_form_field(&hm->body, "cgpa", cgpa, sizeof(cgpa), msg, sizeof(msg))) {
            reply_json_status(c, 400, 0, msg);
            return;
        }
        RmStatus st = rm_add_student(rm, usn, name, branch, sem, cgpa, msg, sizeof(msg));
        reply_json_status(c, map_rm_status_to_http(st, 1), st == RM_OK, msg);
        return;
    }

    if (mg_strcmp(hm->uri, mg_str("/api/students/edit")) == 0) {
        if (!is_post) {
            reply_json_status(c, 405, 0, "Method not allowed. Use POST.");
            return;
        }
        char usn[128], name[256], branch[128], sem[64], cgpa[64], msg[256];
        if (!read_form_field(&hm->body, "usn", usn, sizeof(usn), msg, sizeof(msg)) ||
            !read_form_field(&hm->body, "name", name, sizeof(name), msg, sizeof(msg)) ||
            !read_form_field(&hm->body, "branch", branch, sizeof(branch), msg, sizeof(msg)) ||
            !read_form_field(&hm->body, "semester", sem, sizeof(sem), msg, sizeof(msg)) ||
            !read_form_field(&hm->body, "cgpa", cgpa, sizeof(cgpa), msg, sizeof(msg))) {
            reply_json_status(c, 400, 0, msg);
            return;
        }
        RmStatus st = rm_edit_student(rm, usn, name, branch, sem, cgpa, msg, sizeof(msg));
        reply_json_status(c, map_rm_status_to_http(st, 0), st == RM_OK, msg);
        return;
    }

    if (mg_strcmp(hm->uri, mg_str("/api/students/delete")) == 0) {
        if (!is_post) {
            reply_json_status(c, 405, 0, "Method not allowed. Use POST.");
            return;
        }
        char usn[128], msg[256];
        if (!read_form_field(&hm->body, "usn", usn, sizeof(usn), msg, sizeof(msg))) {
            reply_json_status(c, 400, 0, msg);
            return;
        }
        RmStatus st = rm_delete_student(rm, usn, msg, sizeof(msg));
        reply_json_status(c, map_rm_status_to_http(st, 0), st == RM_OK, msg);
        return;
    }

    if (mg_strcmp(hm->uri, mg_str("/api/undo")) == 0) {
        if (!is_post) {
            reply_json_status(c, 405, 0, "Method not allowed. Use POST.");
            return;
        }
        char msg[256];
        RmStatus st = rm_undo(rm, msg, sizeof(msg));
        reply_json_status(c, map_rm_status_to_http(st, 0), st == RM_OK, msg);
        return;
    }

    if (mg_strcmp(hm->uri, mg_str("/api/redo")) == 0) {
        if (!is_post) {
            reply_json_status(c, 405, 0, "Method not allowed. Use POST.");
            return;
        }
        char msg[256];
        RmStatus st = rm_redo(rm, msg, sizeof(msg));
        reply_json_status(c, map_rm_status_to_http(st, 0), st == RM_OK, msg);
        return;
    }

    reply_json_status(c, 404, 0, "API endpoint not found.");
}

static void http_handler(struct mg_connection *c, int ev, void *ev_data) {
    if (ev != MG_EV_HTTP_MSG) {
        return;
    }

    struct mg_http_message *hm = (struct mg_http_message *) ev_data;
    ServerContext *ctx = (ServerContext *) c->fn_data;

    if (mg_match(hm->uri, mg_str("/api/#"), NULL)) {
        handle_api(c, hm, ctx->rm);
    } else {
        struct mg_http_serve_opts opts;
        memset(&opts, 0, sizeof(opts));
        opts.root_dir = ctx->web_dir;
        opts.fs = &mg_fs_posix;
        mg_http_serve_dir(c, hm, &opts);
    }
}

int server_run(RecordManager *rm, const char *web_dir, const char *listen_url) {
    struct mg_mgr mgr;
    ServerContext ctx;
    ctx.rm = rm;
    ctx.web_dir = web_dir;

    signal(SIGINT, handle_signal);
    signal(SIGTERM, handle_signal);

    mg_mgr_init(&mgr);
    if (mg_http_listen(&mgr, listen_url, http_handler, &ctx) == NULL) {
        fprintf(stderr, "Error: Could not start server on %s\n", listen_url);
        mg_mgr_free(&mgr);
        return 1;
    }

    printf("Rewind server listening on %s\n", listen_url);
    printf("Loaded %d student(s). Press Ctrl+C to stop.\n", rm->students.count);
    fflush(stdout);

    while (s_keep_running) {
        mg_mgr_poll(&mgr, 100);
    }

    printf("\nShutting down Rewind server cleanly...\n");
    mg_mgr_free(&mgr);
    return 0;
}
