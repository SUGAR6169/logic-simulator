#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include "circuit.h"
#include "file_io.h"
#include "sim.h"

/* Returns 1 if string contains any whitespace character, 0 otherwise */
static int has_whitespace(const char *s)
{
    if (s == NULL) {
        return 0;
    }
    while (*s != '\0') {
        if (isspace((unsigned char)*s)) {
            return 1;
        }
        s++;
    }
    return 0;
}

/* Safely replaces a dynamically allocated string field */
static int safe_replace_str(char **dest, const char *src)
{
    char *dup;

    if (dest == NULL) {
        return 0;
    }

    dup = my_strdup((src != NULL) ? src : "");
    if (dup == NULL) {
        printf("Error: Memory allocation failure updating string.\n");
        return 0;
    }

    free(*dest);
    *dest = dup;
    return 1;
}

/* Returns a dynamically allocated copy of filename guaranteed to end in ".txt" */
static char *ensure_txt_extension(const char *filename)
{
    size_t len;
    char *result;
    const char *ext;

    if (filename == NULL) {
        return NULL;
    }

    len = strlen(filename);
    if (len >= 4) {
        ext = filename + len - 4;
        if (ext[0] == '.' &&
            tolower((unsigned char)ext[1]) == 't' &&
            tolower((unsigned char)ext[2]) == 'x' &&
            tolower((unsigned char)ext[3]) == 't') {
            return my_strdup(filename);
        }
    }

    result = (char *)malloc(len + 5);
    if (result == NULL) {
        return NULL;
    }
    strcpy(result, filename);
    strcat(result, ".txt");
    return result;
}

/* Prompts user for (y/n) confirmation; returns 1 for yes, 0 otherwise */
static int prompt_yes_no(const char *prompt)
{
    char *line;
    char *p;
    int result;

    printf("%s", prompt);
    line = read_line_dynamic(stdin);
    if (line == NULL) {
        return 0;
    }

    p = line;
    while (*p != '\0' && isspace((unsigned char)*p)) {
        p++;
    }

    result = (*p == 'y' || *p == 'Y') ? 1 : 0;
    free(line);
    return result;
}

/* Safe strict integer reader rejecting trailing non-whitespace characters */
static int get_int_choice(int *val)
{
    char *line;
    char *p;
    char *endptr;
    long parsed;

    line = read_line_dynamic(stdin);
    if (line == NULL) {
        return 0;
    }

    p = line;
    while (*p != '\0' && isspace((unsigned char)*p)) {
        p++;
    }

    if (*p == '\0') {
        free(line);
        return 0;
    }

    parsed = strtol(p, &endptr, 10);
    if (endptr == p) {
        free(line);
        return 0;
    }

    while (*endptr != '\0' && isspace((unsigned char)*endptr)) {
        endptr++;
    }

    if (*endptr != '\0' || parsed < INT_MIN || parsed > INT_MAX) {
        free(line);
        return 0;
    }

    *val = (int)parsed;
    free(line);
    return 1;
}

/* Helper to prompt for a wire name (allows empty or '-' for unassigned, rejects spaces) */
static char *prompt_wire_name(const char *prompt_str)
{
    char *buf;

    while (1) {
        printf("%s", prompt_str);
        buf = read_line_dynamic(stdin);
        if (buf == NULL) {
            return my_strdup("-");
        }
        if (buf[0] == '\0') {
            free(buf);
            return my_strdup("-");
        }
        if (has_whitespace(buf)) {
            printf("Error: Wire names cannot contain spaces. Please try again.\n");
            free(buf);
            continue;
        }
        return buf;
    }
}

/* Helper to prompt and update an existing node's wire field during Modify */
static void prompt_wire_update(const char *label, char **wire_field)
{
    char *input_buf;

    while (1) {
        printf("Enter %s (or Enter to keep '%s'): ",
               label, (*wire_field != NULL && (*wire_field)[0] != '\0') ? *wire_field : "-");
        input_buf = read_line_dynamic(stdin);
        if (input_buf == NULL) {
            return;
        }
        if (input_buf[0] == '\0') {
            free(input_buf);
            return;
        }
        if (has_whitespace(input_buf)) {
            printf("Error: Wire names cannot contain spaces. Please try again.\n");
            free(input_buf);
            continue;
        }
        if (strcmp(input_buf, "-") == 0) {
            safe_replace_str(wire_field, "");
        } else {
            safe_replace_str(wire_field, input_buf);
        }
        free(input_buf);
        return;
    }
}

/* Submenu handler for modifying an existing node */
static void handle_modify_node(Circuit *c)
{
    char *name;
    char *input_buf;
    Node *n;
    NodeType new_type;

    printf("\nEnter node name to modify: ");
    name = read_line_dynamic(stdin);
    if (name == NULL || name[0] == '\0') {
        if (name != NULL) {
            free(name);
        }
        printf("Modification cancelled.\n");
        return;
    }

    n = circuit_find_node(c, name);
    if (n == NULL) {
        printf("Error: Node '%s' not found in circuit.\n", name);
        free(name);
        return;
    }
    free(name);

    printf("Current Node Properties:\n");
    printf("  Name: %s | Type: %s | In1: %s | In2: %s\n",
           n->name,
           nodetype_to_string(n->type),
           (n->in1_name && n->in1_name[0] != '\0') ? n->in1_name : "-",
           (n->in2_name && n->in2_name[0] != '\0') ? n->in2_name : "-");

    printf("Enter new type [INPUT, OUTPUT, AND, OR, NOT, NAND, NOR, XOR] (or Enter to keep current): ");
    input_buf = read_line_dynamic(stdin);
    if (input_buf != NULL && input_buf[0] != '\0') {
        new_type = string_to_nodetype(input_buf);
        if (new_type == NODE_UNKNOWN) {
            printf("Error: Invalid node type '%s'. Modification aborted.\n", input_buf);
            free(input_buf);
            return;
        }
        n->type = new_type;
    }
    if (input_buf != NULL) {
        free(input_buf);
    }

    if (n->type == NODE_INPUT) {
        safe_replace_str(&n->in1_name, "");
        safe_replace_str(&n->in2_name, "");
    } else if (n->type == NODE_OUTPUT || n->type == GATE_NOT) {
        prompt_wire_update("driving input In1", &n->in1_name);
        safe_replace_str(&n->in2_name, "");
    } else {
        prompt_wire_update("In1 wire", &n->in1_name);
        prompt_wire_update("In2 wire", &n->in2_name);
    }

    circuit_recount(c);
    circuit_resolve_connections(c);
    printf("Node '%s' updated successfully.\n", n->name);
}

/* Prompts for a unique, non-empty component name without spaces */
static char *prompt_new_node_name(const Circuit *c)
{
    char *name;

    while (1) {
        printf("\nEnter new node name (or Enter to cancel): ");
        name = read_line_dynamic(stdin);
        if (name == NULL || name[0] == '\0') {
            free(name);
            printf("Addition cancelled.\n");
            return NULL;
        }

        if (has_whitespace(name)) {
            printf("Error: Component names cannot contain spaces. Please try again.\n");
            free(name);
            continue;
        }

        if (circuit_find_node(c, name) != NULL) {
            printf("Error: A node named '%s' already exists. Please enter a unique name.\n", name);
            free(name);
            continue;
        }

        return name;
    }
}

/* Submenu handler for adding a new node */
static void handle_add_node(Circuit *c)
{
    char *name;
    char *type_str;
    char *in1_str;
    char *in2_str;
    NodeType type;
    Node *n;

    name = prompt_new_node_name(c);
    if (name == NULL) {
        return;
    }

    printf("Enter node type (INPUT, OUTPUT, AND, OR, NOT, NAND, NOR, XOR): ");
    type_str = read_line_dynamic(stdin);
    if (type_str == NULL || type_str[0] == '\0') {
        if (type_str != NULL) {
            free(type_str);
        }
        free(name);
        printf("Addition cancelled.\n");
        return;
    }

    type = string_to_nodetype(type_str);
    free(type_str);

    if (type == NODE_UNKNOWN) {
        printf("Error: Invalid node type specified.\n");
        free(name);
        return;
    }

    if (type == NODE_INPUT) {
        in1_str = my_strdup("-");
        in2_str = my_strdup("-");
    } else if (type == NODE_OUTPUT || type == GATE_NOT) {
        in1_str = prompt_wire_name("Enter input node name (In1): ");
        in2_str = my_strdup("-");
    } else {
        in1_str = prompt_wire_name("Enter first input node name (In1): ");
        in2_str = prompt_wire_name("Enter second input node name (In2): ");
    }

    if (in1_str == NULL || in2_str == NULL) {
        printf("Error: Memory allocation failed for wire strings.\n");
        free(name);
        free(in1_str);
        free(in2_str);
        return;
    }

    n = node_create(name, type, in1_str, in2_str);

    /* Free temporary input buffers immediately */
    free(name);
    free(in1_str);
    free(in2_str);

    if (n == NULL) {
        printf("Error: Memory allocation failed for new node.\n");
        return;
    }

    if (!circuit_add_node(c, n)) {
        printf("Error: Failed to add node to circuit.\n");
        node_free(n);
        return;
    }

    circuit_resolve_connections(c);
    printf("Node '%s' added successfully.\n", n->name);
}

/* Submenu handler for deleting an existing node */
static void handle_delete_node(Circuit *c)
{
    char *name;

    printf("\nEnter node name to delete: ");
    name = read_line_dynamic(stdin);
    if (name == NULL || name[0] == '\0') {
        if (name != NULL) {
            free(name);
        }
        printf("Deletion cancelled.\n");
        return;
    }

    if (circuit_delete_node(c, name)) {
        circuit_resolve_connections(c);
        printf("Node '%s' deleted successfully.\n", name);
    } else {
        printf("Error: Node '%s' not found.\n", name);
    }

    free(name);
}

/* Submenu handler for circuit editing */
static void handle_edit_menu(Circuit *c, char **current_filename)
{
    int edit_choice;
    int in_edit_loop;

    in_edit_loop = 1;

    while (in_edit_loop) {
        printf("\n---------------- Edit Circuit ----------------\n");
        printf(" [1] Add Node\n");
        printf(" [2] Modify Node\n");
        printf(" [3] Delete Node\n");
        printf(" [4] Clear Circuit\n");
        printf(" [0] Return to Main Menu\n");
        printf("----------------------------------------------\n");
        printf("Select edit option: ");

        if (!get_int_choice(&edit_choice)) {
            if (feof(stdin)) {
                break;
            }
            printf("Invalid selection. Please enter a number.\n");
            continue;
        }

        switch (edit_choice) {
            case 1:
                handle_add_node(c);
                break;
            case 2:
                handle_modify_node(c);
                break;
            case 3:
                handle_delete_node(c);
                break;
            case 4:
                if (prompt_yes_no("Are you sure you want to clear all circuit nodes? (y/n): ")) {
                    circuit_clear(c);
                    free(*current_filename);
                    *current_filename = NULL;
                    printf("Circuit cleared.\n");
                } else {
                    printf("Clear cancelled.\n");
                }
                break;
            case 0:
                in_edit_loop = 0;
                break;
            default:
                printf("Invalid selection. Please choose 0-4.\n");
                break;
        }
    }
}

/* Design Rule Checks (DRC): Terminal counts, wire connectivity, and cycle detection */
static void handle_validate_circuit(Circuit *c)
{
    int terminals_valid;
    int wires_valid;
    int cycle_detected;

    printf("\n=== Circuit Design Rule Checks (DRC) ===\n");

    if (c->head == NULL) {
        printf("Circuit is empty. Nothing to validate.\n");
        return;
    }

    circuit_recount(c);
    terminals_valid = 1;

    printf("1. Checking Input/Output Terminals...\n");
    if (c->input_count < 1) {
        printf("   [FAIL] Circuit must have at least 1 INPUT node.\n");
        terminals_valid = 0;
    }
    if (c->output_count < 1) {
        printf("   [FAIL] Circuit must have at least 1 OUTPUT node.\n");
        terminals_valid = 0;
    }
    if (terminals_valid) {
        printf("   [PASS] Found %d INPUT(s) and %d OUTPUT(s).\n",
               c->input_count, c->output_count);
    }

    printf("2. Checking Wire Connectivity...\n");
    wires_valid = circuit_resolve_connections(c);
    if (wires_valid) {
        printf("   [PASS] All gate and output input wires successfully resolved.\n");
    } else {
        printf("   [FAIL] One or more wires are unresolved or invalid.\n");
    }

    printf("3. Checking for Combinational Feedback Loops (Cycles)...\n");
    cycle_detected = check_cycles(c);
    if (!cycle_detected) {
        printf("   [PASS] Circuit is a valid Directed Acyclic Graph (DAG, 0 cycles).\n");
    } else {
        printf("   [FAIL] Combinational feedback loop detected in the circuit!\n");
    }

    printf("----------------------------------------\n");
    if (terminals_valid && wires_valid && !cycle_detected) {
        printf("FINAL STATUS: CIRCUIT IS VALID AND READY FOR SIMULATION.\n\n");
    } else {
        printf("FINAL STATUS: CIRCUIT IS INVALID. Please resolve errors.\n\n");
    }
}

/* Prints the status bar and main menu */
static void print_main_menu(const Circuit *c, const char *current_filename)
{
    printf("================================================================\n");
    printf("  DIGITAL LOGIC SIMULATOR\n");
    printf("  Current File: %s | Parts: %d Inputs, %d Gates, %d Outputs\n",
           (current_filename != NULL) ? current_filename : "[None]",
           c->input_count, c->gate_count, c->output_count);
    printf("================================================================\n");
    printf(" [1] Load circuit from a file\n");
    printf(" [2] Save current circuit to a file\n");
    printf(" [3] View current circuit parts and connections\n");
    printf(" [4] Edit circuit (Add, Modify, Delete, or Clear parts)\n");
    printf(" [5] Check circuit for wiring errors\n");
    printf(" [6] Test single input combination\n");
    printf(" [7] Generate full Truth Table\n");
    printf(" [0] Exit program\n");
    printf("----------------------------------------------------------------\n");
    printf("Choose an option (0-7): ");
}

int main(void)
{
    Circuit *c;
    char *current_filename;
    int choice;
    int running;
    char *filename;

    c = circuit_create();
    if (c == NULL) {
        fprintf(stderr, "Fatal Error: Memory allocation failure initializing circuit.\n");
        return 1;
    }

    current_filename = NULL;
    running = 1;

    while (running) {
        print_main_menu(c, current_filename);

        if (!get_int_choice(&choice)) {
            if (feof(stdin)) {
                break;
            }
            printf("\nInvalid choice, please try again.\n\n");
            continue;
        }

        switch (choice) {
            case 1:
                if (c->head != NULL) {
                    if (!prompt_yes_no("\nA circuit is already loaded. Overwrite it? (y/n): ")) {
                        printf("Load cancelled.\n");
                        break;
                    }
                }
                printf("\nEnter netlist filename to load: ");
                filename = read_line_dynamic(stdin);
                if (filename != NULL && filename[0] != '\0') {
                    if (load_circuit(c, filename)) {
                        safe_replace_str(&current_filename, filename);
                        printf("Circuit loaded successfully!\n");
                        circuit_print(c);
                    } else {
                        printf("Failed to load circuit from '%s'.\n", filename);
                    }
                }
                if (filename != NULL) {
                    free(filename);
                }
                break;

            case 2:
                if (c->head == NULL) {
                    printf("\nCircuit is empty. Nothing to save.\n");
                    break;
                }
                printf("\nEnter filename to save netlist (.txt added automatically): ");
                filename = read_line_dynamic(stdin);
                if (filename != NULL && filename[0] != '\0') {
                    char *save_name;
                    save_name = ensure_txt_extension(filename);
                    free(filename);
                    filename = save_name;
                    if (filename != NULL && save_circuit(c, filename)) {
                        safe_replace_str(&current_filename, filename);
                        printf("Circuit saved to '%s'.\n", filename);
                    } else {
                        printf("Failed to save circuit.\n");
                    }
                }
                if (filename != NULL) {
                    free(filename);
                }
                break;

            case 3:
                circuit_print(c);
                break;

            case 4:
                handle_edit_menu(c, &current_filename);
                break;

            case 5:
                handle_validate_circuit(c);
                break;

            case 6:
                simulate_single_vector(c);
                break;

            case 7:
                if (generate_truth_table(c)) {
                    if (prompt_yes_no("Would you like to save this Truth Table to a file? (y/n): ")) {
                        printf("Enter output filename (.txt added automatically): ");
                        filename = read_line_dynamic(stdin);
                        if (filename != NULL && filename[0] != '\0') {
                            char *save_name;
                            save_name = ensure_txt_extension(filename);
                            free(filename);
                            filename = save_name;
                            if (filename != NULL && export_txt_truth_table(c, filename)) {
                                printf("Truth table saved successfully to '%s'.\n", filename);
                            } else {
                                printf("Failed to save truth table.\n");
                            }
                        }
                        if (filename != NULL) {
                            free(filename);
                        }
                    }
                }
                break;

            case 0:
                if (prompt_yes_no("\nAre you sure you want to exit? (y/n): ")) {
                    running = 0;
                }
                break;

            default:
                printf("\nInvalid choice, please try again.\n\n");
                break;
        }
    }

    free(current_filename);
    circuit_free(c);
    printf("\nCircuit memory cleared and freed cleanly. Exiting program.\n");
    return 0;
}
