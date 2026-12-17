#ifndef STACK_H
#define STACK_H

#include "list.h"

/* Type of reversible student operation */
typedef enum OpType {
    OP_ADD = 1,
    OP_EDIT = 2,
    OP_DELETE = 3
} OpType;

/*
 * Operation record stored on the undo and redo stacks.
 * Stores full copies of Student structs (never pointers to list nodes)
 * so records stay valid even after list nodes are freed.
 */
typedef struct Operation {
    OpType type;
    Student before;  /* Record before change (used by EDIT and DELETE) */
    Student after;   /* Record after change (used by ADD and EDIT) */
    int position;    /* 0-based position in the student list */
} Operation;

/* Node in the linked-list stack */
typedef struct StackNode {
    Operation op;
    struct StackNode *next;
} StackNode;

/* Linked-list stack with top pointer and item count */
typedef struct OpStack {
    StackNode *top;
    int count;
} OpStack;

/* Initialize an empty stack */
void stack_init(OpStack *stack);

/* Return 1 if stack has no items, 0 otherwise */
int stack_is_empty(const OpStack *stack);

/* Push a copy of op onto the top of the stack. Returns 1 on success, 0 on malloc failure. */
int stack_push(OpStack *stack, const Operation *op);

/* Pop the top operation into op_out (if non-NULL). Returns 1 on success, 0 if empty. */
int stack_pop(OpStack *stack, Operation *op_out);

/* Return pointer to the top Operation without removing it, or NULL if empty. */
const Operation *stack_peek(const OpStack *stack);

/* Free all nodes in the stack and reset it to empty */
void stack_clear(OpStack *stack);

/* Return readable label ("ADD", "EDIT", "DELETE") for an OpType */
const char *op_type_name(OpType type);

#endif /* STACK_H */
