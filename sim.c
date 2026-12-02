#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "sim.h"
#include "file_io.h"

/* Helper to safely read a strict binary digit (0 or 1) from stdin */
static int prompt_bit(const char *input_name)
{
    char *line;
    char *p;
    int val;

    while (1) {
        printf("  Enter value for %s (0 or 1): ", input_name);
        line = read_line_dynamic(stdin);
        if (line == NULL) {
            return 0;
        }

        p = line;
        while (*p != '\0' && isspace((unsigned char)*p)) {
            p++;
        }

        if (*p == '0' || *p == '1') {
            val = *p - '0';
            p++;
            while (*p != '\0' && isspace((unsigned char)*p)) {
                p++;
            }
            if (*p == '\0') {
                free(line);
                return val;
            }
        }

        free(line);

        if (feof(stdin)) {
            return 0;
        }

        printf("  [Invalid] Please enter 0 or 1.\n");
    }
}

/*
 * 3-Color DFS helper for cycle detection:
 * 0 = unvisited (WHITE)
 * 1 = visiting / on recursion stack (GRAY)
 * 2 = finished / visited (BLACK)
 * Returns 1 if a cycle is detected, 0 otherwise.
 */
static int dfs_cycle_check(Node *n)
{
    if (n == NULL) {
        return 0;
    }

    if (n->visited == 1) {
        /* Back-edge found! Feedback cycle detected */
        printf("[Cycle Error] Feedback loop detected at node '%s'!\n", n->name);
        return 1;
    }

    if (n->visited == 2) {
        /* Already explored without cycles */
        return 0;
    }

    n->visited = 1; /* Mark as visiting */

    if (n->in1 != NULL) {
        if (dfs_cycle_check(n->in1)) {
            return 1;
        }
    }

    if (n->in2 != NULL) {
        if (dfs_cycle_check(n->in2)) {
            return 1;
        }
    }

    n->visited = 2; /* Mark as done */
    return 0;
}

/*
 * Checks whether the circuit contains any combinational feedback loops.
 * Returns 1 if a cycle is found, 0 if circuit is a valid DAG.
 */
int check_cycles(Circuit *c)
{
    Node *curr;

    if (c == NULL || c->head == NULL) {
        return 0;
    }

    /* Reset visited flags */
    for (curr = c->head; curr != NULL; curr = curr->next) {
        curr->visited = 0;
    }

    /* Perform DFS from all unvisited nodes */
    for (curr = c->head; curr != NULL; curr = curr->next) {
        if (curr->visited == 0) {
            if (dfs_cycle_check(curr)) {
                return 1; /* Cycle detected */
            }
        }
    }

    return 0; /* Acyclic (valid) */
}

/*
 * Recursive evaluation function.
 * If NODE_INPUT, returns cached n->value.
 * Otherwise, recursively evaluates in1 (and in2), applies boolean logic,
 * caches the result in n->value, and returns it.
 */
int evaluate_node(Node *n)
{
    int v1;
    int v2;

    if (n == NULL) {
        return 0;
    }

    if (n->type == NODE_INPUT) {
        return n->value;
    }

    if (n->type == NODE_OUTPUT) {
        if (n->in1 != NULL) {
            n->value = evaluate_node(n->in1);
        } else {
            n->value = 0;
        }
        return n->value;
    }

    if (n->type == GATE_NOT) {
        if (n->in1 != NULL) {
            v1 = evaluate_node(n->in1);
            n->value = (!v1) ? 1 : 0;
        } else {
            n->value = 0;
        }
        return n->value;
    }

    /* 2-input logic gates */
    v1 = (n->in1 != NULL) ? evaluate_node(n->in1) : 0;
    v2 = (n->in2 != NULL) ? evaluate_node(n->in2) : 0;

    switch (n->type) {
        case GATE_AND:
            n->value = (v1 && v2) ? 1 : 0;
            break;
        case GATE_OR:
            n->value = (v1 || v2) ? 1 : 0;
            break;
        case GATE_NAND:
            n->value = !(v1 && v2) ? 1 : 0;
            break;
        case GATE_NOR:
            n->value = !(v1 || v2) ? 1 : 0;
            break;
        case GATE_XOR:
            n->value = (v1 ^ v2) ? 1 : 0;
            break;
        default:
            n->value = 0;
            break;
    }

    return n->value;
}

/*
 * Prompts user for 0/1 for each NODE_INPUT, runs evaluate_node on outputs,
 * and prints intermediate gate states and final outputs.
 */
void simulate_single_vector(Circuit *c)
{
    Node *curr;
    int max_name;
    int len;

    if (c == NULL || c->head == NULL) {
        printf("Error: Circuit is empty. Nothing to simulate.\n");
        return;
    }

    circuit_recount(c);

    if (c->input_count < 1) {
        printf("Error: Circuit must have at least 1 INPUT node.\n");
        return;
    }

    if (c->output_count < 1) {
        printf("Error: Circuit must have at least 1 OUTPUT node.\n");
        return;
    }

    if (!circuit_resolve_connections(c)) {
        printf("Error: Circuit has unresolved connections. Please resolve or validate first.\n");
        return;
    }

    if (check_cycles(c)) {
        printf("Error: Circuit contains feedback cycles. Cannot simulate.\n");
        return;
    }

    max_name = 1;
    for (curr = c->head; curr != NULL; curr = curr->next) {
        len = (int)strlen(curr->name);
        if (len > max_name) {
            max_name = len;
        }
    }

    printf("\n=== Enter Input Vector (0 or 1) ===\n");
    for (curr = c->head; curr != NULL; curr = curr->next) {
        if (curr->type == NODE_INPUT) {
            curr->value = prompt_bit(curr->name);
        }
    }

    /* Evaluate all gates and outputs */
    for (curr = c->head; curr != NULL; curr = curr->next) {
        if (curr->type != NODE_INPUT) {
            evaluate_node(curr);
        }
    }

    /* Display simulation results */
    printf("\n===================================================\n");
    printf("              SIMULATION RESULTS                   \n");
    printf("===================================================\n");

    printf("\n--- Inputs ---\n");
    for (curr = c->head; curr != NULL; curr = curr->next) {
        if (curr->type == NODE_INPUT) {
            printf("  %-*s = %d\n", max_name, curr->name, curr->value);
        }
    }

    printf("\n--- Intermediate Gates ---\n");
    for (curr = c->head; curr != NULL; curr = curr->next) {
        if (curr->type >= GATE_AND && curr->type <= GATE_XOR) {
            if (curr->type == GATE_NOT) {
                printf("  %-*s (%-4s %s) = %d\n",
                       max_name, curr->name, nodetype_to_string(curr->type),
                       curr->in1_name, curr->value);
            } else {
                printf("  %-*s (%-4s %s, %s) = %d\n",
                       max_name, curr->name, nodetype_to_string(curr->type),
                       curr->in1_name, curr->in2_name, curr->value);
            }
        }
    }

    printf("\n--- Outputs ---\n");
    for (curr = c->head; curr != NULL; curr = curr->next) {
        if (curr->type == NODE_OUTPUT) {
            printf("  %-*s (Driver: %s) = %d\n",
                   max_name, curr->name, curr->in1_name, curr->value);
        }
    }
    printf("===================================================\n\n");
}

/* Helper to print a repeated character count times */
static void print_chars(char ch, int count)
{
    int i;
    for (i = 0; i < count; i++) {
        putchar(ch);
    }
}

/* Helper to print a horizontal divider for the ASCII truth table */
static void print_table_divider(const int *in_w, int num_in,
                                const int *out_w, int num_out)
{
    int i;

    printf("+-");
    for (i = 0; i < num_in; i++) {
        print_chars('-', in_w[i] + 1);
    }
    printf("++-");
    for (i = 0; i < num_out; i++) {
        print_chars('-', out_w[i] + 1);
    }
    printf("+\n");
}

/* Helper to print a 0/1 bit centered inside a column of the given width */
static void print_centered_bit(int bit, int width)
{
    int left_pad;
    int right_pad;

    left_pad = width / 2;
    right_pad = width - left_pad - 1;
    print_chars(' ', left_pad);
    printf("%d", bit);
    print_chars(' ', right_pad);
    putchar(' ');
}

/*
 * Validates the circuit for truth-table generation/export and allocates
 * dynamic arrays of INPUT and OUTPUT node pointers.
 * Caller must free *out_inputs and *out_outputs on success (return 1).
 */
int prepare_truth_table_nodes(Circuit *c, Node ***out_inputs, Node ***out_outputs,
                              int *num_inputs, int *num_outputs)
{
    Node *curr;
    Node **inputs;
    Node **outputs;
    int in_idx;
    int out_idx;

    if (c == NULL || c->head == NULL || out_inputs == NULL || out_outputs == NULL) {
        printf("Error: Circuit is empty.\n");
        return 0;
    }

    circuit_recount(c);

    if (c->input_count < 1) {
        printf("Error: Circuit must have at least 1 INPUT node.\n");
        return 0;
    }

    if (c->output_count < 1) {
        printf("Error: Circuit must have at least 1 OUTPUT node.\n");
        return 0;
    }

    if (c->input_count > MAX_TRUTH_TABLE_INPUTS) {
        printf("Error: Number of inputs (%d) exceeds maximum allowed (%d).\n",
               c->input_count, MAX_TRUTH_TABLE_INPUTS);
        return 0;
    }

    if (!circuit_resolve_connections(c)) {
        printf("Error: Unresolved or invalid connections found. Operation aborted.\n");
        return 0;
    }

    if (check_cycles(c)) {
        printf("Error: Feedback cycles found. Operation aborted.\n");
        return 0;
    }

    inputs = (Node **)malloc((size_t)c->input_count * sizeof(Node *));
    outputs = (Node **)malloc((size_t)c->output_count * sizeof(Node *));
    if (inputs == NULL || outputs == NULL) {
        free(inputs);
        free(outputs);
        printf("Error: Memory allocation failure.\n");
        return 0;
    }

    in_idx = 0;
    out_idx = 0;
    for (curr = c->head; curr != NULL; curr = curr->next) {
        if (curr->type == NODE_INPUT && in_idx < c->input_count) {
            inputs[in_idx++] = curr;
        } else if (curr->type == NODE_OUTPUT && out_idx < c->output_count) {
            outputs[out_idx++] = curr;
        }
    }

    *out_inputs = inputs;
    *out_outputs = outputs;
    *num_inputs = in_idx;
    *num_outputs = out_idx;
    return 1;
}

/*
 * Generates full truth table for all 2^N combinations.
 * Computes dynamic column widths using strlen() of component names
 * so ASCII borders and column alignments are maintained for arbitrary name lengths.
 * Returns 1 if generated successfully, 0 if aborted.
 */
int generate_truth_table(Circuit *c)
{
    Node **inputs;
    Node **outputs;
    int *in_col_width;
    int *out_col_width;
    int num_inputs;
    int num_outputs;
    long total_rows;
    long row;
    int i;
    int bit;
    int len;

    if (!prepare_truth_table_nodes(c, &inputs, &outputs, &num_inputs, &num_outputs)) {
        return 0;
    }

    in_col_width = (int *)malloc((size_t)num_inputs * sizeof(int));
    out_col_width = (int *)malloc((size_t)num_outputs * sizeof(int));
    if (in_col_width == NULL || out_col_width == NULL) {
        free(inputs);
        free(outputs);
        free(in_col_width);
        free(out_col_width);
        printf("Error: Memory allocation failure.\n");
        return 0;
    }

    /* Compute dynamic column widths (minimum width 3 for alignment) */
    for (i = 0; i < num_inputs; i++) {
        len = (int)strlen(inputs[i]->name);
        in_col_width[i] = (len < 3) ? 3 : len;
    }
    for (i = 0; i < num_outputs; i++) {
        len = (int)strlen(outputs[i]->name);
        out_col_width[i] = (len < 3) ? 3 : len;
    }

    total_rows = 1L << num_inputs;

    printf("\nTruth Table (%d inputs, %d outputs, %ld rows):\n\n",
           num_inputs, num_outputs, total_rows);

    /* Print Header */
    printf("| ");
    for (i = 0; i < num_inputs; i++) {
        printf("%-*s ", in_col_width[i], inputs[i]->name);
    }
    printf("|| ");
    for (i = 0; i < num_outputs; i++) {
        printf("%-*s ", out_col_width[i], outputs[i]->name);
    }
    printf("|\n");

    print_table_divider(in_col_width, num_inputs, out_col_width, num_outputs);

    /* Evaluate and print all 2^N rows (MSB-first so input 0 toggles slowest) */
    for (row = 0; row < total_rows; row++) {
        printf("| ");
        for (i = 0; i < num_inputs; i++) {
            bit = (int)((row >> (num_inputs - 1 - i)) & 1L);
            inputs[i]->value = bit;
            print_centered_bit(bit, in_col_width[i]);
        }

        printf("|| ");

        for (i = 0; i < num_outputs; i++) {
            evaluate_node(outputs[i]);
            print_centered_bit(outputs[i]->value, out_col_width[i]);
        }
        printf("|\n");
    }

    print_table_divider(in_col_width, num_inputs, out_col_width, num_outputs);
    putchar('\n');

    free(inputs);
    free(outputs);
    free(in_col_width);
    free(out_col_width);
    return 1;
}
