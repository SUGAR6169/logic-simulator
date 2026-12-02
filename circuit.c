#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "circuit.h"

/* Strict ANSI C90 string duplication helper */
char *my_strdup(const char *s)
{
    char *dup;
    size_t len;

    if (s == NULL) {
        return NULL;
    }

    len = strlen(s);
    dup = (char *)malloc(len + 1);
    if (dup == NULL) {
        return NULL;
    }
    strcpy(dup, s);
    return dup;
}

/* Explicit node deallocation: frees all dynamic name fields and the node struct */
void node_free(Node *n)
{
    if (n == NULL) {
        return;
    }
    if (n->name != NULL) {
        free(n->name);
        n->name = NULL;
    }
    if (n->in1_name != NULL) {
        free(n->in1_name);
        n->in1_name = NULL;
    }
    if (n->in2_name != NULL) {
        free(n->in2_name);
        n->in2_name = NULL;
    }
    free(n);
}

/* Case-insensitive string comparison helper in strict ANSI C90 */
static int str_iequals(const char *s1, const char *s2)
{
    while (*s1 != '\0' && *s2 != '\0') {
        if (tolower((unsigned char)*s1) != tolower((unsigned char)*s2)) {
            return 0;
        }
        s1++;
        s2++;
    }
    return (*s1 == '\0' && *s2 == '\0');
}

/* Converts NodeType enum to printable string */
const char *nodetype_to_string(NodeType type)
{
    switch (type) {
        case NODE_INPUT:  return "INPUT";
        case NODE_OUTPUT: return "OUTPUT";
        case GATE_AND:    return "AND";
        case GATE_OR:     return "OR";
        case GATE_NOT:    return "NOT";
        case GATE_NAND:   return "NAND";
        case GATE_NOR:    return "NOR";
        case GATE_XOR:    return "XOR";
        default:          return "UNKNOWN";
    }
}

/* Converts string representation to NodeType enum */
NodeType string_to_nodetype(const char *str)
{
    if (str == NULL) {
        return NODE_UNKNOWN;
    }
    if (str_iequals(str, "INPUT"))  return NODE_INPUT;
    if (str_iequals(str, "OUTPUT")) return NODE_OUTPUT;
    if (str_iequals(str, "AND"))    return GATE_AND;
    if (str_iequals(str, "OR"))     return GATE_OR;
    if (str_iequals(str, "NOT"))    return GATE_NOT;
    if (str_iequals(str, "NAND"))   return GATE_NAND;
    if (str_iequals(str, "NOR"))    return GATE_NOR;
    if (str_iequals(str, "XOR"))    return GATE_XOR;
    return NODE_UNKNOWN;
}

/* Duplicates wire name, converting NULL or "-" into "" for empty wires */
static char *dup_wire_name(const char *wire)
{
    if (wire != NULL && strcmp(wire, "-") != 0) {
        return my_strdup(wire);
    }
    return my_strdup("");
}

/* Allocates and initializes a new Node with dynamically allocated strings */
Node *node_create(const char *name, NodeType type, const char *in1_name, const char *in2_name)
{
    Node *n;

    if (name == NULL) {
        return NULL;
    }

    n = (Node *)malloc(sizeof(Node));
    if (n == NULL) {
        return NULL;
    }

    n->name = my_strdup(name);
    n->in1_name = dup_wire_name(in1_name);
    n->in2_name = dup_wire_name(in2_name);

    /* Free any partially allocated fields if any strdup failed */
    if (n->name == NULL || n->in1_name == NULL || n->in2_name == NULL) {
        free(n->name);
        free(n->in1_name);
        free(n->in2_name);
        free(n);
        return NULL;
    }

    n->type = type;
    n->in1 = NULL;
    n->in2 = NULL;
    n->value = 0;
    n->visited = 0;
    n->next = NULL;

    return n;
}

/* Allocates and initializes an empty Circuit */
Circuit *circuit_create(void)
{
    Circuit *c;

    c = (Circuit *)malloc(sizeof(Circuit));
    if (c == NULL) {
        return NULL;
    }

    c->head = NULL;
    c->input_count = 0;
    c->gate_count = 0;
    c->output_count = 0;

    return c;
}

/* Frees all nodes in the circuit and resets counts */
void circuit_clear(Circuit *c)
{
    Node *curr;
    Node *next_node;

    if (c == NULL) {
        return;
    }

    curr = c->head;
    while (curr != NULL) {
        next_node = curr->next;
        node_free(curr);
        curr = next_node;
    }

    c->head = NULL;
    c->input_count = 0;
    c->gate_count = 0;
    c->output_count = 0;
}

/* Clears circuit and frees the container itself */
void circuit_free(Circuit *c)
{
    if (c == NULL) {
        return;
    }
    circuit_clear(c);
    free(c);
}

/* Recalculates input, gate, and output counters from scratch */
void circuit_recount(Circuit *c)
{
    Node *curr;

    if (c == NULL) {
        return;
    }

    c->input_count = 0;
    c->gate_count = 0;
    c->output_count = 0;

    for (curr = c->head; curr != NULL; curr = curr->next) {
        if (curr->type == NODE_INPUT) {
            c->input_count++;
        } else if (curr->type == NODE_OUTPUT) {
            c->output_count++;
        } else if (curr->type >= GATE_AND && curr->type <= GATE_XOR) {
            c->gate_count++;
        }
    }
}

/* Finds a node by name in the circuit linked list */
Node *circuit_find_node(const Circuit *c, const char *name)
{
    Node *curr;

    if (c == NULL || name == NULL) {
        return NULL;
    }

    for (curr = c->head; curr != NULL; curr = curr->next) {
        if (strcmp(curr->name, name) == 0) {
            return curr;
        }
    }
    return NULL;
}

/* Appends a node to the tail of the circuit. Rejects duplicate names. */
int circuit_add_node(Circuit *c, Node *n)
{
    Node *curr;

    if (c == NULL || n == NULL) {
        return 0;
    }

    /* Reject duplicate names */
    if (circuit_find_node(c, n->name) != NULL) {
        return 0;
    }

    n->next = NULL;

    if (c->head == NULL) {
        c->head = n;
    } else {
        curr = c->head;
        while (curr->next != NULL) {
            curr = curr->next;
        }
        curr->next = n;
    }

    /* Update metrics */
    if (n->type == NODE_INPUT) {
        c->input_count++;
    } else if (n->type == NODE_OUTPUT) {
        c->output_count++;
    } else if (n->type >= GATE_AND && n->type <= GATE_XOR) {
        c->gate_count++;
    }

    return 1;
}

/* Unlinks and frees a node by name. Returns 1 on success, 0 if not found. */
int circuit_delete_node(Circuit *c, const char *name)
{
    Node *curr;
    Node *prev;
    Node *target;

    if (c == NULL || name == NULL || c->head == NULL) {
        return 0;
    }

    prev = NULL;
    curr = c->head;
    while (curr != NULL && strcmp(curr->name, name) != 0) {
        prev = curr;
        curr = curr->next;
    }

    if (curr == NULL) {
        return 0; /* Node not found */
    }

    target = curr;

    if (prev == NULL) {
        c->head = target->next;
    } else {
        prev->next = target->next;
    }

    /* Clear any unresolved pointers pointing to this deleted node */
    for (curr = c->head; curr != NULL; curr = curr->next) {
        if (curr->in1 == target) {
            curr->in1 = NULL;
        }
        if (curr->in2 == target) {
            curr->in2 = NULL;
        }
    }

    node_free(target);

    /* Recount nodes to keep counts accurate */
    circuit_recount(c);

    return 1;
}

/* Helper to resolve a single wire name to a non-OUTPUT node */
static int resolve_single_wire(const Circuit *c, const Node *owner,
                               const char *wire_name, const char *wire_label,
                               Node **out_ptr)
{
    Node *target;

    *out_ptr = NULL;
    if (wire_name == NULL || wire_name[0] == '\0') {
        printf("[Error] %s '%s' missing %s connection.\n",
               nodetype_to_string(owner->type), owner->name, wire_label);
        return 0;
    }

    target = circuit_find_node(c, wire_name);
    if (target == NULL) {
        printf("[Error] %s '%s' references missing %s '%s'.\n",
               nodetype_to_string(owner->type), owner->name, wire_label, wire_name);
        return 0;
    }

    if (target->type == NODE_OUTPUT) {
        printf("[Error] %s '%s' cannot connect %s to OUTPUT node '%s'.\n",
               nodetype_to_string(owner->type), owner->name, wire_label, wire_name);
        return 0;
    }

    *out_ptr = target;
    return 1;
}

/*
 * Resolves in1 and in2 pointers using circuit_find_node on in1_name and in2_name.
 * Rejects connections to missing nodes or NODE_OUTPUT nodes.
 * Returns 1 if all node inputs are properly resolved.
 * Returns 0 if any required wire is invalid.
 */
int circuit_resolve_connections(Circuit *c)
{
    Node *curr;
    int success;

    if (c == NULL) {
        return 0;
    }

    success = 1;

    /* Reset all resolved pointers first */
    for (curr = c->head; curr != NULL; curr = curr->next) {
        curr->in1 = NULL;
        curr->in2 = NULL;
    }

    for (curr = c->head; curr != NULL; curr = curr->next) {
        if (curr->type == NODE_INPUT) {
            /* Input nodes have no driver wires */
            continue;
        }

        if (curr->type == NODE_OUTPUT || curr->type == GATE_NOT) {
            if (!resolve_single_wire(c, curr, curr->in1_name, "In1", &curr->in1)) {
                success = 0;
            }
        } else if (curr->type >= GATE_AND && curr->type <= GATE_XOR) {
            if (!resolve_single_wire(c, curr, curr->in1_name, "In1", &curr->in1)) {
                success = 0;
            }
            if (!resolve_single_wire(c, curr, curr->in2_name, "In2", &curr->in2)) {
                success = 0;
            }
        }
    }

    return success;
}

/* Helper to print a specific number of dash characters for ASCII borders */
static void print_dashes(int count)
{
    int i;
    for (i = 0; i < count; i++) {
        putchar('-');
    }
}

/* Helper to print a 6-column ASCII table border */
static void print_circuit_border(int w1, int w2, int w3, int w4, int w5, int w6)
{
    int widths[6];
    int i;

    widths[0] = w1;
    widths[1] = w2;
    widths[2] = w3;
    widths[3] = w4;
    widths[4] = w5;
    widths[5] = w6;

    putchar('+');
    for (i = 0; i < 6; i++) {
        print_dashes(widths[i] + 2);
        putchar('+');
    }
    putchar('\n');
}

/* Returns display status string for a node based on its type and resolved wires */
static const char *node_status_str(const Node *curr)
{
    if (curr->type == NODE_INPUT) {
        return "Ready (IN)";
    }
    if (curr->type == NODE_OUTPUT || curr->type == GATE_NOT) {
        return (curr->in1 != NULL) ? "Resolved" : "UNRESOLVED";
    }
    return (curr->in1 != NULL && curr->in2 != NULL) ? "Resolved" : "UNRESOLVED";
}

/*
 * Prints a formatted table of all nodes and their connections.
 * Column widths are computed dynamically from actual string lengths.
 */
void circuit_print(const Circuit *c)
{
    Node *curr;
    int max_name;
    int max_type;
    int max_in1;
    int max_in2;
    int max_status;
    int max_val;
    int len;

    if (c == NULL) {
        printf("Circuit context is NULL.\n");
        return;
    }

    if (c->head == NULL) {
        printf("Circuit is currently empty (0 nodes).\n");
        return;
    }

    /* Initial widths based on column header labels */
    max_name = (int)strlen("Node Name");
    max_type = (int)strlen("Type");
    max_in1 = (int)strlen("In1 Wire");
    max_in2 = (int)strlen("In2 Wire");
    max_status = (int)strlen("Status");
    max_val = (int)strlen("Value");

    /* Dynamically determine maximum width required for each column */
    for (curr = c->head; curr != NULL; curr = curr->next) {
        len = (int)strlen(curr->name);
        if (len > max_name) {
            max_name = len;
        }

        len = (int)strlen(nodetype_to_string(curr->type));
        if (len > max_type) {
            max_type = len;
        }

        len = (curr->in1_name && curr->in1_name[0] != '\0') ? (int)strlen(curr->in1_name) : 1;
        if (len > max_in1) {
            max_in1 = len;
        }

        len = (curr->in2_name && curr->in2_name[0] != '\0') ? (int)strlen(curr->in2_name) : 1;
        if (len > max_in2) {
            max_in2 = len;
        }

        len = (int)strlen(node_status_str(curr));
        if (len > max_status) {
            max_status = len;
        }
    }

    putchar('\n');
    print_circuit_border(max_name, max_type, max_in1, max_in2, max_status, max_val);

    printf("| %-*s | %-*s | %-*s | %-*s | %-*s | %-*s |\n",
           max_name, "Node Name",
           max_type, "Type",
           max_in1, "In1 Wire",
           max_in2, "In2 Wire",
           max_status, "Status",
           max_val, "Value");

    print_circuit_border(max_name, max_type, max_in1, max_in2, max_status, max_val);

    /* Print Data Rows */
    for (curr = c->head; curr != NULL; curr = curr->next) {
        const char *in1_disp;
        const char *in2_disp;

        in1_disp = (curr->in1_name && curr->in1_name[0] != '\0') ? curr->in1_name : "-";
        in2_disp = (curr->in2_name && curr->in2_name[0] != '\0') ? curr->in2_name : "-";

        printf("| %-*s | %-*s | %-*s | %-*s | %-*s | %*d |\n",
               max_name, curr->name,
               max_type, nodetype_to_string(curr->type),
               max_in1, in1_disp,
               max_in2, in2_disp,
               max_status, node_status_str(curr),
               max_val, curr->value);
    }

    print_circuit_border(max_name, max_type, max_in1, max_in2, max_status, max_val);

    printf("Summary: %d Inputs, %d Gates, %d Outputs (Total: %d nodes)\n\n",
           c->input_count, c->gate_count, c->output_count,
           c->input_count + c->gate_count + c->output_count);
}
