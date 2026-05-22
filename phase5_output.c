#include "compiler.h"

/*
 * escape_for_json — copy src into dst, escaping characters that would
 * break JSON strings: double-quotes, backslashes, and control chars.
 */
static void escape_for_json(const char *src, char *dst, int dst_size) {
    int i = 0, j = 0;

    while (src[i] != '\0' && j < dst_size - 2) {
        unsigned char c = (unsigned char)src[i];

        if (c == '"') {
            if (j + 2 < dst_size) { dst[j++] = '\\'; dst[j++] = '"'; }
        } else if (c == '\\') {
            if (j + 2 < dst_size) { dst[j++] = '\\'; dst[j++] = '\\'; }
        } else if (c == '\n') {
            if (j + 2 < dst_size) { dst[j++] = '\\'; dst[j++] = 'n'; }
        } else if (c == '\r') {
            if (j + 2 < dst_size) { dst[j++] = '\\'; dst[j++] = 'r'; }
        } else if (c == '\t') {
            if (j + 2 < dst_size) { dst[j++] = '\\'; dst[j++] = 't'; }
        } else if (c < 0x20) {
            /* Other control characters — skip them */
        } else {
            dst[j++] = (char)c;
        }
        i++;
    }
    dst[j] = '\0';
}

/*
 * output_tree_node_json — recursively serialize a ParseNode as JSON.
 * indent = number of 2-space indentation levels.
 */
static void output_tree_node_json(ParseNode *node, int indent) {
    if (!node) { printf("null"); return; }

    /* Build indent string */
    char ind[128] = "";
    int k;
    for (k = 0; k < indent * 2 && k < 127; k++) ind[k] = ' ';
    ind[k] = '\0';

    char sym_esc[80], lex_esc[80];
    escape_for_json(node->symbol, sym_esc, 80);
    escape_for_json(node->lexeme, lex_esc, 80);

    printf("{\n");
    printf("%s  \"symbol\": \"%s\"", ind, sym_esc);

    if (node->is_terminal) {
        printf(",\n%s  \"lexeme\": \"%s\"", ind, lex_esc);
    }

    if (node->child_count > 0) {
        printf(",\n%s  \"children\": [\n", ind);
        int c;
        for (c = 0; c < node->child_count; c++) {
            printf("%s    ", ind);
            output_tree_node_json(node->children[c], indent + 2);
            if (c < node->child_count - 1) printf(",");
            printf("\n");
        }
        printf("%s  ]\n", ind);
    } else {
        printf("\n");
    }

    printf("%s}", ind);
}

/*
 * output_as_json — Phase 5: print all analysis results as a single
 * valid JSON object to stdout. The Python bridge reads this output.
 */
void output_as_json() {
    int i;
    char buf[120]; /* scratch buffer for kind/type escaping */

    printf("{\n");

    /* total_lines */
    printf("  \"total_lines\": %d,\n", total_lines);

    /* ---- tokens ---- */
    printf("  \"tokens\": [\n");
    for (i = 0; i < total_tokens; i++) {
        char lex_escaped[200];
        escape_for_json(tokens[i].lexeme, lex_escaped, 200);

        printf("    {\"lexeme\": \"%s\", \"type\": \"%s\", \"line\": %d, \"col\": %d}%s\n",
               lex_escaped,
               token_type_to_string(tokens[i].type),
               tokens[i].line_no,
               tokens[i].col_no,
               (i < total_tokens - 1) ? "," : "");
    }
    printf("  ],\n");

    /* ---- symbol_table ---- */
    printf("  \"symbol_table\": [\n");
    for (i = 0; i < sym_count; i++) {
        char name_escaped[120];
        escape_for_json(sym_table[i].name, name_escaped, 120);
        escape_for_json(sym_table[i].kind, buf, 60);

        printf("    {\"name\": \"%s\", \"kind\": \"%s\", \"defined_line\": %d, \"used_line\": %d}%s\n",
               name_escaped, buf,
               sym_table[i].defined_line,
               sym_table[i].used_line,
               (i < sym_count - 1) ? "," : "");
    }
    printf("  ],\n");

    /* ---- transformed_statements ---- */
    printf("  \"transformed_statements\": [\n");
    for (i = 0; i < transformed_count; i++) {
        char orig_escaped[300], trans_escaped[300];
        escape_for_json(transformed[i].original,    orig_escaped,  300);
        escape_for_json(transformed[i].transformed, trans_escaped, 300);

        printf("    {\"line\": %d, \"original\": \"%s\", \"transformed\": \"%s\"}%s\n",
               transformed[i].line_no,
               orig_escaped,
               trans_escaped,
               (i < transformed_count - 1) ? "," : "");
    }
    printf("  ],\n");

    /* ---- errors ---- */
    printf("  \"errors\": [\n");
    for (i = 0; i < error_count; i++) {
        char type_esc[100], subtype_esc[100], stmt_esc[300], sug_esc[300];
        escape_for_json(errors[i].error_type,    type_esc,    100);
        escape_for_json(errors[i].error_subtype, subtype_esc, 100);
        escape_for_json(errors[i].statement,     stmt_esc,    300);
        escape_for_json(errors[i].suggestion,    sug_esc,     300);

        printf("    {\n");
        printf("      \"line\": %d,\n",           errors[i].line_no);
        printf("      \"col\": %d,\n",            errors[i].col_no);
        printf("      \"error_type\": \"%s\",\n", type_esc);
        printf("      \"error_subtype\": \"%s\",\n", subtype_esc);
        printf("      \"statement\": \"%s\",\n",  stmt_esc);
        printf("      \"suggestion\": \"%s\"\n",  sug_esc);
        printf("    }%s\n", (i < error_count - 1) ? "," : "");
    }
    printf("  ],\n");

    /* ---- parse_trees ---- */
    printf("  \"parse_trees\": [\n");
    for (i = 0; i < parse_tree_count; i++) {
        char orig_esc[300];
        escape_for_json(parse_tree_entries[i].original, orig_esc, 300);
        printf("    {\n");
        printf("      \"line\": %d,\n", parse_tree_entries[i].line_no);
        printf("      \"original\": \"%s\",\n", orig_esc);
        printf("      \"tree\": ");
        output_tree_node_json(parse_tree_entries[i].root, 3);
        printf("\n    }%s\n", (i < parse_tree_count - 1) ? "," : "");
    }
    printf("  ],\n");

    /* ---- parsing_tables (LR(1)/LALR(1) metadata for UI display) ---- */
    printf("  \"parsing_tables\": {\n");
    printf("    \"note\": \"LR(1) = LALR(1) = SLR(1) for this grammar. See CLI output for full table.\",\n");
    printf("    \"productions\": [\n");
    static const char *prods[] = {
        "E' -> E", "E -> E + T", "E -> E - T", "E -> T",
        "T -> T * F", "T -> T / F", "T -> F",
        "F -> ( E )", "F -> ID", "F -> INT", "F -> FLOAT", "F -> STR",
        NULL
    };
    int p;
    for (p = 0; prods[p] != NULL; p++) {
        printf("      {\"id\": %d, \"rule\": \"%s\"}%s\n",
               p, prods[p], prods[p+1] ? "," : "");
    }
    printf("    ],\n");
    /* Hardcoded LR(1) action table rows as JSON for the UI */
    printf("    \"action_headers\": [\"State\",\"ID\",\"INT\",\"FLT\",\"STR\",\"+\",\"-\",\"*\",\"/\",\"(\",\")\",\"$\"],\n");
    printf("    \"action_rows\": [\n");
    static const char *arows[19][12] = {
      {"0","s5","s6","s7","s8","","","","","s4","",""},
      {"1","","","","","s9","s10","","","","","acc"},
      {"2","","","","","r3","r3","s11","s12","","r3","r3"},
      {"3","","","","","r6","r6","r6","r6","","r6","r6"},
      {"4","s5","s6","s7","s8","","","","","s4","",""},
      {"5","","","","","r8","r8","r8","r8","","r8","r8"},
      {"6","","","","","r9","r9","r9","r9","","r9","r9"},
      {"7","","","","","r10","r10","r10","r10","","r10","r10"},
      {"8","","","","","r11","r11","r11","r11","","r11","r11"},
      {"9","s5","s6","s7","s8","","","","","s4","",""},
      {"10","s5","s6","s7","s8","","","","","s4","",""},
      {"11","s5","s6","s7","s8","","","","","s4","",""},
      {"12","s5","s6","s7","s8","","","","","s4","",""},
      {"13","","","","","s9","s10","","","","s18",""},
      {"14","","","","","r1","r1","s11","s12","","r1","r1"},
      {"15","","","","","r2","r2","s11","s12","","r2","r2"},
      {"16","","","","","r4","r4","r4","r4","","r4","r4"},
      {"17","","","","","r5","r5","r5","r5","","r5","r5"},
      {"18","","","","","r7","r7","r7","r7","","r7","r7"}
    };
    int r, c;
    for (r = 0; r < 19; r++) {
        printf("      [");
        for (c = 0; c < 12; c++) {
            printf("\"%s\"%s", arows[r][c], c < 11 ? "," : "");
        }
        printf("]%s\n", r < 18 ? "," : "");
    }
    printf("    ],\n");
    printf("    \"goto_headers\": [\"State\",\"E\",\"T\",\"F\"],\n");
    printf("    \"goto_rows\": [\n");
    static const char *grows[19][4] = {
      {"0","1","2","3"},{"1","","",""},{"2","","",""},{"3","","",""},
      {"4","13","2","3"},{"5","","",""},{"6","","",""},{"7","","",""},
      {"8","","",""},{"9","","14","3"},{"10","","15","3"},
      {"11","","","16"},{"12","","","17"},{"13","","",""},
      {"14","","",""},{"15","","",""},{"16","","",""},
      {"17","","",""},{"18","","",""}
    };
    for (r = 0; r < 19; r++) {
        printf("      [\"%s\",\"%s\",\"%s\",\"%s\"]%s\n",
               grows[r][0], grows[r][1], grows[r][2], grows[r][3],
               r < 18 ? "," : "");
    }
    printf("    ],\n");

    /* State graph for the UI automaton visualisation */
    /* Nodes: id, label, type (start|accept|shift|reduce) */
    static const struct { int id; const char *label; const char *type; } snodes[] = {
        { 0, "I0\\nStart",         "start"  },
        { 1, "I1\\nE'→E",          "accept" },
        { 2, "I2\\nE→T.",          "shift"  },
        { 3, "I3\\nT→F.",          "reduce" },
        { 4, "I4\\nF→(.E)",        "shift"  },
        { 5, "I5\\nF→id.",         "reduce" },
        { 6, "I6\\nF→INT.",        "reduce" },
        { 7, "I7\\nF→FLT.",        "reduce" },
        { 8, "I8\\nF→STR.",        "reduce" },
        { 9, "I9\\nE→E+.T",        "shift"  },
        {10, "I10\\nE→E-.T",       "shift"  },
        {11, "I11\\nT→T*.F",       "shift"  },
        {12, "I12\\nT→T/.F",       "shift"  },
        {13, "I13\\nF→(E.)",       "shift"  },
        {14, "I14\\nE→E+T.",       "shift"  },
        {15, "I15\\nE→E-T.",       "shift"  },
        {16, "I16\\nT→T*F.",       "reduce" },
        {17, "I17\\nT→T/F.",       "reduce" },
        {18, "I18\\nF→(E).",       "reduce" },
        {-1, NULL, NULL}
    };
    /* Edges: from, to, label, kind (goto=non-terminal, shift=terminal) */
    static const struct { int from; int to; const char *label; const char *kind; } sedges[] = {
        {0,1,"E","goto"},{0,2,"T","goto"},{0,3,"F","goto"},
        {0,4,"(","shift"},{0,5,"id","shift"},{0,6,"INT","shift"},
        {0,7,"FLT","shift"},{0,8,"STR","shift"},
        {1,9,"+","shift"},{1,10,"-","shift"},
        {2,11,"*","shift"},{2,12,"/","shift"},
        {4,13,"E","goto"},{4,2,"T","goto"},{4,3,"F","goto"},
        {4,4,"(","shift"},{4,5,"id","shift"},{4,6,"INT","shift"},
        {4,7,"FLT","shift"},{4,8,"STR","shift"},
        {9,14,"T","goto"},{9,3,"F","goto"},{9,4,"(","shift"},
        {9,5,"id","shift"},{9,6,"INT","shift"},{9,7,"FLT","shift"},{9,8,"STR","shift"},
        {10,15,"T","goto"},{10,3,"F","goto"},{10,4,"(","shift"},
        {10,5,"id","shift"},{10,6,"INT","shift"},{10,7,"FLT","shift"},{10,8,"STR","shift"},
        {11,16,"F","goto"},{11,4,"(","shift"},{11,5,"id","shift"},
        {11,6,"INT","shift"},{11,7,"FLT","shift"},{11,8,"STR","shift"},
        {12,17,"F","goto"},{12,4,"(","shift"},{12,5,"id","shift"},
        {12,6,"INT","shift"},{12,7,"FLT","shift"},{12,8,"STR","shift"},
        {13,9,"+","shift"},{13,10,"-","shift"},{13,18,")","shift"},
        {14,11,"*","shift"},{14,12,"/","shift"},
        {15,11,"*","shift"},{15,12,"/","shift"},
        {-1,-1,NULL,NULL}
    };

    int n, e;
    printf("    \"state_nodes\": [\n");
    for (n = 0; snodes[n].id != -1; n++) {
        printf("      {\"id\":%d,\"label\":\"%s\",\"type\":\"%s\"}%s\n",
               snodes[n].id, snodes[n].label, snodes[n].type,
               snodes[n+1].id != -1 ? "," : "");
    }
    printf("    ],\n");
    printf("    \"state_edges\": [\n");
    for (e = 0; sedges[e].from != -1; e++) {
        printf("      {\"from\":%d,\"to\":%d,\"label\":\"%s\",\"kind\":\"%s\"}%s\n",
               sedges[e].from, sedges[e].to, sedges[e].label, sedges[e].kind,
               sedges[e+1].from != -1 ? "," : "");
    }
    printf("    ]\n");
    printf("  },\n");

    /* error_count (last field — no trailing comma) */
    printf("  \"error_count\": %d\n", error_count);

    printf("}\n");
}
