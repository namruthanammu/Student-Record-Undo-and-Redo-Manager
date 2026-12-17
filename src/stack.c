#include "stack.h"

#include <stdlib.h>

void stack_init(OpStack *stack) {
    if (stack == NULL) {
        return;
    }
    stack->top = NULL;
    stack->count = 0;
}

int stack_is_empty(const OpStack *stack) {
    return (stack == NULL || stack->top == NULL);
}

int stack_push(OpStack *stack, const Operation *op) {
    if (stack == NULL || op == NULL) {
        return 0;
    }

    StackNode *node = (StackNode *) malloc(sizeof(StackNode));
    if (node == NULL) {
        return 0;
    }

    node->op = *op;
    node->next = stack->top;
    stack->top = node;
    stack->count++;
    return 1;
}

int stack_pop(OpStack *stack, Operation *op_out) {
    if (stack_is_empty(stack)) {
        return 0;
    }

    StackNode *old_top = stack->top;
    if (op_out != NULL) {
        *op_out = old_top->op;
    }

    stack->top = old_top->next;
    free(old_top);
    stack->count--;
    return 1;
}

const Operation *stack_peek(const OpStack *stack) {
    if (stack_is_empty(stack)) {
        return NULL;
    }
    return &stack->top->op;
}

void stack_clear(OpStack *stack) {
    if (stack == NULL) {
        return;
    }

    StackNode *cur = stack->top;
    while (cur != NULL) {
        StackNode *next = cur->next;
        free(cur);
        cur = next;
    }
    stack->top = NULL;
    stack->count = 0;
}

const char *op_type_name(OpType type) {
    switch (type) {
        case OP_ADD:
            return "ADD";
        case OP_EDIT:
            return "EDIT";
        case OP_DELETE:
            return "DELETE";
        default:
            return "UNKNOWN";
    }
}
