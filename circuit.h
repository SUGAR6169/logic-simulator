#ifndef CIRCUIT_H
#define CIRCUIT_H

/* Enumeration of node and logic gate types */
typedef enum {
    NODE_INPUT,
    NODE_OUTPUT,
    GATE_AND,
    GATE_OR,
    GATE_NOT,
    GATE_NAND,
    GATE_NOR,
    GATE_XOR,
    NODE_UNKNOWN
} NodeType;

/* Node structure representing inputs, outputs, and gates with dynamic names */
typedef struct Node {
    char *name;        /* Dynamically allocated node name */
    NodeType type;
    char *in1_name;    /* Dynamically allocated input 1 reference name */
    char *in2_name;    /* Dynamically allocated input 2 reference name */
    struct Node *in1;  /* Resolved pointer for fast simulation */
    struct Node *in2;  /* Resolved pointer for fast simulation */
    int value;         /* 0 or 1 during simulation */
    int visited;       /* 0 = unvisited, 1 = visiting, 2 = done (for DFS cycle checks) */
    struct Node *next; /* Linked list pointer for memory tracking */
} Node;

/* Circuit container holding the master linked list and summary metrics */
typedef struct {
    Node *head;
    int input_count;
    int gate_count;
    int output_count;
} Circuit;

/* Strict ANSI C90 string duplication and node memory management */
char *my_strdup(const char *s);
Node *node_create(const char *name, NodeType type, const char *in1_name, const char *in2_name);
void node_free(Node *n);

/* Module A Function Prototypes */
Circuit *circuit_create(void);
void circuit_free(Circuit *c);
void circuit_clear(Circuit *c);
int circuit_add_node(Circuit *c, Node *n);
int circuit_delete_node(Circuit *c, const char *name);
Node *circuit_find_node(const Circuit *c, const char *name);
int circuit_resolve_connections(Circuit *c);

/* Helper Prototypes */
const char *nodetype_to_string(NodeType type);
NodeType string_to_nodetype(const char *str);
void circuit_recount(Circuit *c);
void circuit_print(const Circuit *c);

#endif /* CIRCUIT_H */
