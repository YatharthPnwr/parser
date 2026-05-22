#ifndef COMPILER_H
#define COMPILER_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* ============================================================
   CONSTANTS
   ============================================================ */
#define MAX_LINES     500
#define MAX_LINE_LEN  256
#define MAX_TOKENS    2000
#define MAX_ERRORS    200
#define MAX_SYMBOLS   500

/* ============================================================
   TOKEN TYPE ENUM
   Each token we extract from the source gets one of these types.
   ============================================================ */
typedef enum {
    TOKEN_KEYWORD,
    TOKEN_IDENTIFIER,
    TOKEN_INTEGER,
    TOKEN_FLOAT,
    TOKEN_STRING,
    TOKEN_OPERATOR,
    TOKEN_SEPARATOR,
    TOKEN_UNKNOWN,
    TOKEN_EOF
} TokenType;

/* ============================================================
   STRUCTS
   ============================================================ */

/* One token extracted from the source */
typedef struct {
    char lexeme[100];   /* actual text of the token */
    TokenType type;     /* what kind of token */
    int line_no;        /* which line (1-indexed) */
    int col_no;         /* which column it starts at (0-indexed) */
} Token;

/* One error found during analysis */
typedef struct {
    int line_no;
    int col_no;
    char error_type[80];    /* e.g. "SyntaxError", "IndentationError" */
    char error_subtype[80]; /* e.g. "Missing colon", "Unmatched bracket" */
    char statement[256];    /* the full line where the error occurred */
    char suggestion[256];   /* what the student should fix */
} Error;

/* One entry in the symbol table */
typedef struct {
    char name[100];
    char kind[40];      /* "variable", "function", "parameter", "builtin" */
    int defined_line;
    int used_line;
} Symbol;

/* One transformed statement (identifiers replaced with type labels) */
typedef struct {
    int line_no;
    char original[256];
    char transformed[256];
} TransformedStatement;

/* ============================================================
   PARSE TREE STRUCTS
   Used by the recursive-descent parser in phase_parser.c.
   ============================================================ */
#define MAX_CHILDREN 10
#define MAX_NODES    5000

typedef struct ParseNode {
    char  symbol[64];                       /* grammar symbol, e.g. "Expr", "ID" */
    char  lexeme[64];                       /* actual text (terminals only) */
    struct ParseNode *children[MAX_CHILDREN];
    int   child_count;
    int   is_terminal;                      /* 1 = leaf node, 0 = internal node */
} ParseNode;

/* One entry in the parse tree table — one per transformed statement */
typedef struct {
    int        line_no;
    char       original[256];
    ParseNode *root;
} ParseTreeEntry;

/* ============================================================
   GLOBAL ARRAYS — defined in main.c, declared extern here
   All phases read/write these shared globals.
   ============================================================ */
extern char source[MAX_LINES][MAX_LINE_LEN];
extern int  total_lines;

extern Token tokens[MAX_TOKENS];
extern int   total_tokens;

extern Error errors[MAX_ERRORS];
extern int   error_count;

extern Symbol sym_table[MAX_SYMBOLS];
extern int    sym_count;

extern TransformedStatement transformed[MAX_LINES];
extern int transformed_count;

/* Parse tree globals — defined in phase_parser.c */
extern ParseNode      node_pool[MAX_NODES];
extern int            node_count;
extern ParseTreeEntry parse_tree_entries[MAX_LINES];
extern int            parse_tree_count;

/* ============================================================
   FUNCTION PROTOTYPES
   ============================================================ */

/* --- Phase 1: File Handler --- */
void read_file(const char *filename);

/* --- Phase 2: Lexer --- */
void tokenize_all_lines();
void tokenize_line(char *line, int line_no);
int  is_keyword(char *word);
int  is_separator_char(char c);
int  is_operator_char(char c);
void add_token(char *lexeme, TokenType type, int line_no, int col_no);
void add_to_symbol_table(char *name, char *kind, int line_no);
void generate_transformed_statements();
void print_token_table();
void print_symbol_table();

/* --- Phase 3: Syntax Analysis --- */
void check_syntax_all();
void check_missing_colon(char *line, int line_no);
void check_bracket_balance();
void check_indentation();

/* --- Phase 4: Error Detectors --- */
void detect_all_errors();
void detect_lexical_errors();
void detect_invalid_variable_names();
void detect_invalid_operators();
void detect_undefined_variables();
void detect_duplicate_params();
void detect_break_outside_loop();
void detect_division_by_zero();
void detect_unreachable_code();
void detect_missing_return_colon();
void detect_quotation_errors();
void detect_tab_space_mixing();
void detect_wrong_arg_count();

/* --- Phase: Parser --- */
void parse_all_statements();
void print_parse_tree(ParseNode *node, const char *prefix, int is_last);
void generate_parsing_tables();
void generate_dot_file(const char *filename);

/* --- Phase 5: JSON Output --- */
void output_as_json();

/* --- Utilities (implemented in main.c) --- */
void  add_error(int line_no, int col_no, char *type, char *subtype,
                char *statement, char *suggestion);
char *token_type_to_string(TokenType t);
void  trim_whitespace(char *str);
int   get_indent_level(char *line);

#endif /* COMPILER_H */
