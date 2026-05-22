#include "compiler.h"

/* All Python keywords we recognize */
static const char *KEYWORDS[] = {
    "if", "else", "elif", "for", "while", "def", "class",
    "return", "import", "from", "as", "pass", "break", "continue",
    "try", "except", "finally", "with", "lambda", "yield",
    "global", "nonlocal", "del", "assert", "raise",
    "in", "not", "and", "or", "is",
    "True", "False", "None", "print",
    NULL
};

/*
 * is_keyword — check if a word is a Python keyword.
 * Returns 1 if yes, 0 if no.
 */
int is_keyword(char *word) {
    int i;
    for (i = 0; KEYWORDS[i] != NULL; i++) {
        if (strcmp(word, KEYWORDS[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

/*
 * is_separator_char — returns 1 if c is a Python separator character.
 */
int is_separator_char(char c) {
    return (c == '(' || c == ')' || c == '[' || c == ']' ||
            c == '{' || c == '}' || c == ',' || c == ':' ||
            c == ';' || c == '.');
}

/*
 * is_operator_char — returns 1 if c can be part of an operator.
 */
int is_operator_char(char c) {
    return (c == '+' || c == '-' || c == '*' || c == '/' ||
            c == '%' || c == '=' || c == '<' || c == '>' ||
            c == '!' || c == '&' || c == '|' || c == '^' ||
            c == '~' || c == '@');
}

/*
 * add_to_symbol_table — add or update an identifier in the symbol table.
 * If the name already exists, update its used_line.
 * If it's new, add a fresh entry.
 */
void add_to_symbol_table(char *name, char *kind, int line_no) {
    int i;

    /* Search for existing entry */
    for (i = 0; i < sym_count; i++) {
        if (strcmp(sym_table[i].name, name) == 0) {
            sym_table[i].used_line = line_no;
            return;
        }
    }

    /* New entry — add it if there's room */
    if (sym_count < MAX_SYMBOLS) {
        strncpy(sym_table[sym_count].name, name, 99);
        strncpy(sym_table[sym_count].kind, kind, 39);
        sym_table[sym_count].defined_line = line_no;
        sym_table[sym_count].used_line    = line_no;
        sym_count++;
    }
}

/*
 * add_token — append a token to the global tokens[] array.
 * Also sends identifiers to the symbol table.
 */
void add_token(char *lexeme, TokenType type, int line_no, int col_no) {
    if (total_tokens >= MAX_TOKENS) return;

    strncpy(tokens[total_tokens].lexeme, lexeme, 99);
    tokens[total_tokens].type    = type;
    tokens[total_tokens].line_no = line_no;
    tokens[total_tokens].col_no  = col_no;
    total_tokens++;

    /* All identifiers go into the symbol table as "variable" by default.
       Phase 4 will later refine the "kind" for functions/parameters. */
    if (type == TOKEN_IDENTIFIER) {
        add_to_symbol_table(lexeme, "variable", line_no);
    }
}

/*
 * tokenize_line — scan one source line and extract all its tokens.
 * Handles: keywords, identifiers, integers, floats, strings,
 * operators (including two-char combos), separators, comments.
 */
void tokenize_line(char *line, int line_no) {
    int i = 0;
    int len = (int)strlen(line);

    while (i < len) {
        char c = line[i];

        /* Skip spaces and tabs (but track column) */
        if (c == ' ' || c == '\t') {
            i++;
            continue;
        }

        /* Comment — everything after '#' is ignored */
        if (c == '#') {
            break;
        }

        /* Identifier or keyword — starts with letter or underscore */
        if (isalpha(c) || c == '_') {
            char word[100];
            int  wlen = 0;
            int  start_col = i;

            while (i < len && (isalnum(line[i]) || line[i] == '_')) {
                if (wlen < 99) word[wlen++] = line[i];
                i++;
            }
            word[wlen] = '\0';

            if (is_keyword(word)) {
                add_token(word, TOKEN_KEYWORD, line_no, start_col);
            } else {
                add_token(word, TOKEN_IDENTIFIER, line_no, start_col);
            }
            continue;
        }

        /* Number — integer or float */
        if (isdigit(c)) {
            char num[100];
            int  nlen = 0;
            int  start_col = i;
            int  is_float  = 0;

            while (i < len && (isdigit(line[i]) || line[i] == '.')) {
                if (line[i] == '.') {
                    /* Second dot means malformed — still collect, lexical error caught later */
                    is_float = 1;
                }
                if (nlen < 99) num[nlen++] = line[i];
                i++;
            }
            num[nlen] = '\0';

            add_token(num, is_float ? TOKEN_FLOAT : TOKEN_INTEGER, line_no, start_col);
            continue;
        }

        /* String literal — starts with " or ' */
        if (c == '"' || c == '\'') {
            char str_buf[200];
            int  slen      = 0;
            int  start_col = i;
            char quote     = c;
            int  closed    = 0;
            int  triple    = 0;

            str_buf[slen++] = c;
            i++;

            /* Check for triple quote */
            if (i + 1 < len && line[i] == quote && line[i+1] == quote) {
                str_buf[slen++] = line[i++];
                str_buf[slen++] = line[i++];
                triple = 1;
            }

            if (!triple) {
                /* Single-line single-quoted string */
                while (i < len) {
                    char sc = line[i];
                    if (sc == '\\' && i + 1 < len) {
                        /* Escape sequence — skip both chars */
                        if (slen < 198) str_buf[slen++] = sc;
                        i++;
                        if (slen < 198) str_buf[slen++] = line[i];
                        i++;
                        continue;
                    }
                    if (sc == quote) {
                        if (slen < 198) str_buf[slen++] = sc;
                        i++;
                        closed = 1;
                        break;
                    }
                    if (slen < 198) str_buf[slen++] = sc;
                    i++;
                }
            } else {
                /* Triple-quoted string — scan for closing triple */
                while (i < len) {
                    if (line[i] == quote && i + 2 < len &&
                        line[i+1] == quote && line[i+2] == quote) {
                        if (slen + 3 < 198) {
                            str_buf[slen++] = line[i];
                            str_buf[slen++] = line[i+1];
                            str_buf[slen++] = line[i+2];
                        }
                        i += 3;
                        closed = 1;
                        break;
                    }
                    if (slen < 198) str_buf[slen++] = line[i];
                    i++;
                }
            }

            str_buf[slen] = '\0';

            if (closed) {
                add_token(str_buf, TOKEN_STRING, line_no, start_col);
            } else {
                /* Unclosed string — mark as unknown so phase 4 can flag it */
                add_token(str_buf, TOKEN_UNKNOWN, line_no, start_col);
            }
            continue;
        }

        /* Operator — try two-char combos first */
        if (is_operator_char(c)) {
            int  start_col = i;
            char op[4]     = {0};

            /* Two-character operators */
            if (i + 1 < len && is_operator_char(line[i+1])) {
                op[0] = line[i];
                op[1] = line[i+1];
                op[2] = '\0';

                /* Valid two-char operators */
                if (strcmp(op, "==") == 0 || strcmp(op, "!=") == 0 ||
                    strcmp(op, "<=") == 0 || strcmp(op, ">=") == 0 ||
                    strcmp(op, "**") == 0 || strcmp(op, "//") == 0 ||
                    strcmp(op, "+=") == 0 || strcmp(op, "-=") == 0 ||
                    strcmp(op, "*=") == 0 || strcmp(op, "/=") == 0 ||
                    strcmp(op, "->") == 0) {
                    add_token(op, TOKEN_OPERATOR, line_no, start_col);
                    i += 2;
                    continue;
                }
            }

            /* Single-char operator */
            op[0] = c;
            op[1] = '\0';
            add_token(op, TOKEN_OPERATOR, line_no, start_col);
            i++;
            continue;
        }

        /* Separator character */
        if (is_separator_char(c)) {
            char sep[3] = {c, '\0'};
            add_token(sep, TOKEN_SEPARATOR, line_no, i);
            i++;
            continue;
        }

        /* Anything else is unknown */
        {
            char unk[3] = {c, '\0'};
            add_token(unk, TOKEN_UNKNOWN, line_no, i);
            i++;
        }
    }
}

/*
 * tokenize_all_lines — Phase 2 entry point.
 * Loops through every source line and calls tokenize_line().
 * Skips empty lines and comment-only lines.
 * Then generates transformed statements.
 */
void tokenize_all_lines() {
    int i;
    fprintf(stderr, "[Phase 2] Starting lexical analysis...\n");

    for (i = 0; i < total_lines; i++) {
        char *line = source[i];

        /* Skip blank lines */
        if (strlen(line) == 0) continue;

        /* Skip comment-only lines (after trimming leading spaces) */
        {
            int j = 0;
            while (line[j] == ' ' || line[j] == '\t') j++;
            if (line[j] == '#') continue;
        }

        tokenize_line(line, i + 1); /* line numbers are 1-indexed */
    }

    fprintf(stderr, "[Phase 2] Tokenized %d tokens from %d lines.\n",
           total_tokens, total_lines);

    /* Build the transformed statement table */
    generate_transformed_statements();
}

/*
 * generate_transformed_statements — for each source line, build a version
 * where identifiers → ID, integers → INT, floats → FLOAT, strings → STR.
 * Keywords and operators stay as-is.
 */
void generate_transformed_statements() {
    int line_no;

    for (line_no = 1; line_no <= total_lines; line_no++) {
        char result[256] = "";
        int  first       = 1;
        int  i;

        for (i = 0; i < total_tokens; i++) {
            if (tokens[i].line_no != line_no) continue;

            if (!first) strncat(result, " ", 255 - strlen(result));
            first = 0;

            switch (tokens[i].type) {
                case TOKEN_IDENTIFIER:
                    strncat(result, "ID", 255 - strlen(result));
                    break;
                case TOKEN_INTEGER:
                    strncat(result, "INT", 255 - strlen(result));
                    break;
                case TOKEN_FLOAT:
                    strncat(result, "FLOAT", 255 - strlen(result));
                    break;
                case TOKEN_STRING:
                    strncat(result, "STR", 255 - strlen(result));
                    break;
                default:
                    strncat(result, tokens[i].lexeme, 255 - strlen(result));
                    break;
            }
        }

        /* Only store lines that actually had tokens */
        if (strlen(result) > 0 && transformed_count < MAX_LINES) {
            transformed[transformed_count].line_no = line_no;
            strncpy(transformed[transformed_count].original,
                    source[line_no - 1], 255);
            strncpy(transformed[transformed_count].transformed, result, 255);
            transformed_count++;
        }
    }

    fprintf(stderr, "[Phase 2] Generated %d transformed statements.\n", transformed_count);
}

/*
 * print_token_table — prints all tokens in a neat formatted table.
 * Used for the lab submission printout.
 */
void print_token_table() {
    int i;
    printf("\n%-6s | %-4s | %-20s | %s\n", "LINE", "COL", "TOKEN", "TYPE");
    printf("-------|------|----------------------|------------\n");
    for (i = 0; i < total_tokens; i++) {
        printf("%-6d | %-4d | %-20s | %s\n",
               tokens[i].line_no,
               tokens[i].col_no,
               tokens[i].lexeme,
               token_type_to_string(tokens[i].type));
    }
    printf("\n");
}

/*
 * print_symbol_table — prints all symbols found in the source.
 */
void print_symbol_table() {
    int i;
    printf("\n%-20s | %-12s | %-12s | %s\n",
           "NAME", "KIND", "DEFINED LINE", "USED LINE");
    printf("---------------------|--------------|--------------|----------\n");
    for (i = 0; i < sym_count; i++) {
        printf("%-20s | %-12s | %-12d | %d\n",
               sym_table[i].name,
               sym_table[i].kind,
               sym_table[i].defined_line,
               sym_table[i].used_line);
    }
    printf("\n");
}
