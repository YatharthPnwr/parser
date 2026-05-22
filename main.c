#include "compiler.h"

/* ============================================================
   GLOBAL ARRAYS — shared across all phases.
   Declared here, extern'd in compiler.h.
   ============================================================ */
char source[MAX_LINES][MAX_LINE_LEN];
int  total_lines = 0;

Token tokens[MAX_TOKENS];
int   total_tokens = 0;

Error errors[MAX_ERRORS];
int   error_count = 0;

Symbol sym_table[MAX_SYMBOLS];
int    sym_count = 0;

TransformedStatement transformed[MAX_LINES];
int transformed_count = 0;

/* ============================================================
   UTILITY FUNCTIONS
   ============================================================ */

/*
 * add_error — append an error to the global errors[] array.
 * Silently drops errors if we hit MAX_ERRORS.
 */
void add_error(int line_no, int col_no, char *type, char *subtype,
               char *statement, char *suggestion) {
    if (error_count >= MAX_ERRORS) return;

    errors[error_count].line_no = line_no;
    errors[error_count].col_no  = col_no;
    strncpy(errors[error_count].error_type,    type,       79);
    strncpy(errors[error_count].error_subtype, subtype,    79);
    strncpy(errors[error_count].statement,     statement, 255);
    strncpy(errors[error_count].suggestion,    suggestion, 255);
    error_count++;
}

/*
 * token_type_to_string — convert a TokenType enum value to its string name.
 */
char *token_type_to_string(TokenType t) {
    switch (t) {
        case TOKEN_KEYWORD:    return "KEYWORD";
        case TOKEN_IDENTIFIER: return "IDENTIFIER";
        case TOKEN_INTEGER:    return "INTEGER";
        case TOKEN_FLOAT:      return "FLOAT";
        case TOKEN_STRING:     return "STRING";
        case TOKEN_OPERATOR:   return "OPERATOR";
        case TOKEN_SEPARATOR:  return "SEPARATOR";
        case TOKEN_UNKNOWN:    return "UNKNOWN";
        case TOKEN_EOF:        return "EOF";
        default:               return "UNKNOWN";
    }
}

/*
 * trim_whitespace — remove leading and trailing spaces/tabs in-place.
 */
void trim_whitespace(char *str) {
    int start = 0, end;

    while (str[start] == ' ' || str[start] == '\t') start++;

    /* Shift left */
    if (start > 0) {
        int i = 0;
        while (str[start + i] != '\0') {
            str[i] = str[start + i];
            i++;
        }
        str[i] = '\0';
    }

    /* Strip trailing whitespace */
    end = (int)strlen(str) - 1;
    while (end >= 0 && (str[end] == ' ' || str[end] == '\t')) {
        str[end--] = '\0';
    }
}

/*
 * get_indent_level — count leading spaces.
 * Each tab counts as 4 spaces (Python convention).
 */
int get_indent_level(char *line) {
    int level = 0;
    int i     = 0;

    while (line[i] == ' ' || line[i] == '\t') {
        if (line[i] == '\t') level += 4;
        else                  level += 1;
        i++;
    }

    return level;
}

/* ============================================================
   MAIN — calls all 5 phases in order.
   Usage: ./compiler <python_file>
   ============================================================ */
int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <python_file>\n", argv[0]);
        fprintf(stderr, "Example: %s input.py\n", argv[0]);
        return 1;
    }

    /* Phase 1: Read source file */
    read_file(argv[1]);

    /* Phase 2: Tokenize, build symbol table, generate transformed statements */
    tokenize_all_lines();

    /* Phase 3: Syntax analysis — colons, brackets, indentation */
    check_syntax_all();

    /* Phase 4: Detect all 7 categories of errors */
    detect_all_errors();

    /* Phase: Parser — build parse trees for every transformed statement */
    parse_all_statements();

    /* Print parsing tables and generate DOT file (both to stderr/file) */
    fprintf(stderr, "\n");
    generate_parsing_tables();
    generate_dot_file("lr1_automaton.dot");

    /* Phase 5: Output everything as JSON to stdout */
    output_as_json();

    return 0;
}
