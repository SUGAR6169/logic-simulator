#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "file_io.h"
#include "sim.h"

/*
 * Appends one character to a dynamically growing buffer, doubling capacity
 * via realloc() when full. Frees *buf and returns 0 on allocation failure.
 */
static int append_char_dynamic(char **buf, size_t *cap, size_t *len, int ch)
{
    char *new_buf;

    if (*len + 1 >= *cap) {
        *cap *= 2;
        new_buf = (char *)realloc(*buf, *cap);
        if (new_buf == NULL) {
            free(*buf);
            *buf = NULL;
            return 0;
        }
        *buf = new_buf;
    }

    (*buf)[(*len)++] = (char)ch;
    return 1;
}

/*
 * Reads an arbitrary-length whitespace-delimited token from fp.
 * Automatically skips comments starting with '#' until the end of the line.
 * Returns dynamically allocated string, or NULL on EOF or error.
 */
char *read_token_dynamic(FILE *fp)
{
    char *buf;
    size_t cap;
    size_t len;
    int ch;

    if (fp == NULL) {
        return NULL;
    }

    cap = 32;
    len = 0;
    buf = (char *)malloc(cap);
    if (buf == NULL) {
        return NULL;
    }

    /* Skip leading whitespace and handle '#' comments */
    while ((ch = fgetc(fp)) != EOF) {
        if (ch == '#') {
            while ((ch = fgetc(fp)) != EOF && ch != '\n') {
                /* Consume rest of comment line */
            }
            continue;
        }
        if (!isspace((unsigned char)ch)) {
            break;
        }
    }

    if (ch == EOF) {
        free(buf);
        return NULL;
    }

    /* Store first character and read until whitespace or EOF */
    buf[len++] = (char)ch;
    while ((ch = fgetc(fp)) != EOF && !isspace((unsigned char)ch)) {
        if (!append_char_dynamic(&buf, &cap, &len, ch)) {
            return NULL;
        }
    }

    buf[len] = '\0';
    return buf;
}

/*
 * Reads an arbitrary-length line from fp, stripping '\r' for CRLF files.
 * Returns dynamically allocated string, or NULL on EOF with 0 chars read.
 */
char *read_line_dynamic(FILE *fp)
{
    char *buf;
    size_t cap;
    size_t len;
    int ch;

    if (fp == NULL) {
        return NULL;
    }

    cap = 32;
    len = 0;
    buf = (char *)malloc(cap);
    if (buf == NULL) {
        return NULL;
    }

    while ((ch = fgetc(fp)) != EOF) {
        if (ch == '\n') {
            break;
        }
        if (ch == '\r') {
            continue;
        }
        if (!append_char_dynamic(&buf, &cap, &len, ch)) {
            return NULL;
        }
    }

    if (ch == EOF && len == 0) {
        free(buf);
        return NULL;
    }

    buf[len] = '\0';
    return buf;
}

/*
 * Parses one line into up to 4 whitespace-separated tokens in-place,
 * ignoring '#' comments. Returns token count (0..4), or -1 if > 4 tokens.
 */
static int parse_netlist_line(char *line, char *tokens[4])
{
    char *p;
    int count;

    p = line;
    while (*p != '\0') {
        if (*p == '#') {
            *p = '\0';
            break;
        }
        p++;
    }

    p = line;
    count = 0;
    while (*p != '\0') {
        while (*p != '\0' && isspace((unsigned char)*p)) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        if (count >= 4) {
            return -1;
        }
        tokens[count++] = p;
        while (*p != '\0' && !isspace((unsigned char)*p)) {
            p++;
        }
        if (*p != '\0') {
            *p++ = '\0';
        }
    }

    return count;
}

/*
 * Loads circuit line-by-line from a netlist text file into a temporary
 * Circuit before swapping into c, preserving c on any error.
 * Format per line: <Name> <Type> <In1> <In2>
 * Returns 1 on success, 0 on failure.
 */
int load_circuit(Circuit *c, const char *filename)
{
    FILE *fp;
    Circuit *temp;
    char *line;
    char *tokens[4];
    int tok_count;
    int line_num;
    int loaded_count;
    NodeType type;
    Node *node;

    if (c == NULL || filename == NULL) {
        return 0;
    }

    fp = fopen(filename, "r");
    if (fp == NULL) {
        printf("Could not open file '%s'.\n", filename);
        return 0;
    }

    temp = circuit_create();
    if (temp == NULL) {
        fclose(fp);
        return 0;
    }

    line_num = 0;
    loaded_count = 0;

    while ((line = read_line_dynamic(fp)) != NULL) {
        line_num++;
        tok_count = parse_netlist_line(line, tokens);

        if (tok_count == 0) {
            free(line);
            continue;
        }

        if (tok_count != 4) {
            printf("[File Error] Line %d: expected 4 tokens (<Name> <Type> <In1> <In2>).\n",
                   line_num);
            free(line);
            circuit_free(temp);
            fclose(fp);
            return 0;
        }

        type = string_to_nodetype(tokens[1]);
        if (type == NODE_UNKNOWN) {
            printf("[File Error] Line %d: unknown node type '%s' for node '%s'.\n",
                   line_num, tokens[1], tokens[0]);
            free(line);
            circuit_free(temp);
            fclose(fp);
            return 0;
        }

        node = node_create(tokens[0], type, tokens[2], tokens[3]);
        free(line);

        if (node == NULL) {
            circuit_free(temp);
            fclose(fp);
            return 0;
        }

        if (!circuit_add_node(temp, node)) {
            printf("[File Error] Line %d: duplicate or invalid node '%s'.\n",
                   line_num, node->name);
            node_free(node);
            circuit_free(temp);
            fclose(fp);
            return 0;
        }

        loaded_count++;
    }

    fclose(fp);

    if (loaded_count == 0) {
        printf("[File Error] File '%s' contained no valid circuit nodes.\n", filename);
        circuit_free(temp);
        return 0;
    }

    /* Commit loaded circuit atomically */
    circuit_clear(c);
    c->head = temp->head;
    c->input_count = temp->input_count;
    c->gate_count = temp->gate_count;
    c->output_count = temp->output_count;
    temp->head = NULL;
    circuit_free(temp);

    /* Attempt to resolve all wire connections */
    circuit_resolve_connections(c);

    return 1;
}

/*
 * Saves circuit to a netlist text file in standard 4-column format.
 * Returns 1 on success, 0 on failure.
 */
int save_circuit(const Circuit *c, const char *filename)
{
    FILE *fp;
    Node *curr;
    const char *s1;
    const char *s2;

    if (c == NULL || filename == NULL) {
        return 0;
    }

    fp = fopen(filename, "w");
    if (fp == NULL) {
        return 0;
    }

    for (curr = c->head; curr != NULL; curr = curr->next) {
        s1 = (curr->in1_name && curr->in1_name[0] != '\0') ? curr->in1_name : "-";
        s2 = (curr->in2_name && curr->in2_name[0] != '\0') ? curr->in2_name : "-";

        fprintf(fp, "%s %s %s %s\n",
                curr->name,
                nodetype_to_string(curr->type),
                s1,
                s2);
    }

    fclose(fp);
    return 1;
}

/*
 * Generates and exports the complete 2^N truth table to a .txt file.
 * Returns 1 on success, 0 on failure.
 */
int export_txt_truth_table(Circuit *c, const char *filename)
{
    FILE *fp;
    Node **inputs;
    Node **outputs;
    int num_inputs;
    int num_outputs;
    long total_rows;
    long row;
    int i;
    int bit;

    if (filename == NULL) {
        return 0;
    }

    if (!prepare_truth_table_nodes(c, &inputs, &outputs, &num_inputs, &num_outputs)) {
        return 0;
    }

    fp = fopen(filename, "w");
    if (fp == NULL) {
        printf("[Export Error] Unable to open '%s' for writing.\n", filename);
        free(inputs);
        free(outputs);
        return 0;
    }

    /* Write header row */
    for (i = 0; i < num_inputs; i++) {
        fprintf(fp, "%s,", inputs[i]->name);
    }
    for (i = 0; i < num_outputs; i++) {
        fprintf(fp, "%s%s", outputs[i]->name, (i == num_outputs - 1) ? "\n" : ",");
    }

    /* Generate all 2^N combinations */
    total_rows = 1L << num_inputs;
    for (row = 0; row < total_rows; row++) {
        /* Apply input vector (MSB first) */
        for (i = 0; i < num_inputs; i++) {
            bit = (int)((row >> (num_inputs - 1 - i)) & 1L);
            inputs[i]->value = bit;
            fprintf(fp, "%d,", bit);
        }

        /* Evaluate outputs */
        for (i = 0; i < num_outputs; i++) {
            evaluate_node(outputs[i]);
            fprintf(fp, "%d%s", outputs[i]->value, (i == num_outputs - 1) ? "\n" : ",");
        }
    }

    fclose(fp);
    free(inputs);
    free(outputs);
    return 1;
}
