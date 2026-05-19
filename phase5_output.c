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
 * output_as_json — Phase 5: print all analysis results as a single
 * valid JSON object to stdout. The Python bridge reads this output.
 *
 * Format:
 * {
 *   "total_lines": N,
 *   "tokens": [...],
 *   "symbol_table": [...],
 *   "transformed_statements": [...],
 *   "errors": [...],
 *   "error_count": N
 * }
 */
void output_as_json() {
    int i;
    char buf[512]; /* scratch buffer for escaping */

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

    /* error_count (last field — no trailing comma) */
    printf("  \"error_count\": %d\n", error_count);

    printf("}\n");
}
