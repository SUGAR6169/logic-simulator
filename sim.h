#ifndef SIM_H
#define SIM_H

#include "circuit.h"

/* Maximum inputs allowed for full 2^N truth table generation/export */
enum { MAX_TRUTH_TABLE_INPUTS = 10 };

/* Module C Function Prototypes */
int check_cycles(Circuit *c);
int evaluate_node(Node *n);
int prepare_truth_table_nodes(Circuit *c, Node ***out_inputs, Node ***out_outputs,
                              int *num_inputs, int *num_outputs);
void simulate_single_vector(Circuit *c);
int generate_truth_table(Circuit *c);

#endif /* SIM_H */
