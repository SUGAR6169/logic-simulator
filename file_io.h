#ifndef FILE_IO_H
#define FILE_IO_H

#include <stdio.h>
#include "circuit.h"

/* Dynamic stream / token / line reader helpers (ANSI C90) */
char *read_token_dynamic(FILE *fp);
char *read_line_dynamic(FILE *fp);

/* Module B Function Prototypes */
int load_circuit(Circuit *c, const char *filename);
int save_circuit(const Circuit *c, const char *filename);
int export_txt_truth_table(Circuit *c, const char *filename);

#endif /* FILE_IO_H */
