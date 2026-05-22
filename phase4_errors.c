#include "compiler.h"

/* ============================================================
   detect_quotation_errors
   Scan each source line for unclosed or mismatched string quotes.
   TOKEN_UNKNOWN tokens that start with a quote already flagged by lexer,
   but we add a proper error message here.
   ============================================================ */
void detect_quotation_errors() {
    int i;
    for (i = 0; i < total_tokens; i++) {
        if (tokens[i].type == TOKEN_UNKNOWN) {
            char first = tokens[i].lexeme[0];
            if (first == '"' || first == '\'') {
                char sug[200];
                snprintf(sug, 199,
                         "Close the string with a matching %c quote",
                         first);
                add_error(tokens[i].line_no, tokens[i].col_no,
                          "SyntaxError", "Unclosed string literal",
                          source[tokens[i].line_no - 1], sug);
            }
        }
    }

    /* Also scan raw lines for mismatched quote styles: starts with " ends with ' */
    for (i = 0; i < total_lines; i++) {
        char *line = source[i];
        int   len  = (int)strlen(line);
        int   j    = 0;

        while (j < len) {
            if (line[j] == '"' || line[j] == '\'') {
                char open_quote = line[j];
                j++;
                while (j < len && line[j] != '"' && line[j] != '\'') {
                    if (line[j] == '\\') j++; /* skip escape */
                    j++;
                }
                if (j < len && line[j] != open_quote) {
                    /* Closing quote doesn't match opening quote */
                    add_error(i + 1, j,
                              "SyntaxError", "Mismatched quote types",
                              line,
                              "Opening and closing quotes must be the same character");
                }
                if (j < len) j++; /* skip closing quote */
            } else {
                j++;
            }
        }
    }
}

/* ============================================================
   detect_lexical_errors
   Check for non-printable characters and malformed numeric literals.
   ============================================================ */
void detect_lexical_errors() {
    int i, j;

    for (i = 0; i < total_lines; i++) {
        char *line = source[i];
        int   len  = (int)strlen(line);

        /* Check for non-printable characters */
        for (j = 0; j < len; j++) {
            unsigned char c = (unsigned char)line[j];
            if (c != '\t' && !isprint(c)) {
                add_error(i + 1, j,
                          "LexicalError", "Non-printable character",
                          line,
                          "Remove or replace the non-printable character");
            }
        }
    }

    /* Check for malformed numeric tokens like '123abc' or '1.2.3' */
    for (i = 0; i < total_tokens; i++) {
        if (tokens[i].type == TOKEN_INTEGER || tokens[i].type == TOKEN_FLOAT) {
            char *lex  = tokens[i].lexeme;
            int   dots = 0;
            int   k;

            for (k = 0; lex[k] != '\0'; k++) {
                if (lex[k] == '.') dots++;
            }

            if (dots > 1) {
                add_error(tokens[i].line_no, tokens[i].col_no,
                          "LexicalError", "Malformed float literal",
                          source[tokens[i].line_no - 1],
                          "A float can have only one decimal point");
            }
        }

        /* Check for TOKEN_UNKNOWN that looks like identifier starting with digit */
        if (tokens[i].type == TOKEN_UNKNOWN) {
            char *lex = tokens[i].lexeme;
            if (isdigit(lex[0]) && isalpha(lex[strlen(lex)-1])) {
                add_error(tokens[i].line_no, tokens[i].col_no,
                          "LexicalError", "Invalid numeric literal",
                          source[tokens[i].line_no - 1],
                          "Numeric literals cannot be immediately followed by letters");
            }
        }
    }
}

/* ============================================================
   detect_invalid_variable_names
   Check identifiers for names starting with digits, containing
   invalid chars, or clashing with keywords.
   ============================================================ */
void detect_invalid_variable_names() {
    /* Python builtins that should not be overwritten */
    static const char *builtins[] = {
        "print", "input", "len", "range", "int", "float", "str",
        "list", "dict", "set", "tuple", "type", "open", "exit",
        "sum", "max", "min", "abs", "sorted", "enumerate", NULL
    };

    int i;
    for (i = 0; i < total_tokens; i++) {
        if (tokens[i].type != TOKEN_IDENTIFIER) continue;

        char *lex = tokens[i].lexeme;

        /* Starts with a digit (shouldn't happen after good lexing, but double-check) */
        if (isdigit(lex[0])) {
            add_error(tokens[i].line_no, tokens[i].col_no,
                      "SyntaxError", "Invalid variable name (starts with digit)",
                      source[tokens[i].line_no - 1],
                      "Variable names must start with a letter or underscore");
            continue;
        }

        /* Contains invalid characters */
        int k;
        for (k = 0; lex[k] != '\0'; k++) {
            if (!isalnum(lex[k]) && lex[k] != '_') {
                add_error(tokens[i].line_no, tokens[i].col_no,
                          "SyntaxError", "Invalid character in identifier",
                          source[tokens[i].line_no - 1],
                          "Identifiers can only contain letters, digits, and underscores");
                break;
            }
        }

        /* Builtin being assigned to — check if next token is '=' */
        int j = 0;
        while (builtins[j] != NULL) {
            if (strcmp(lex, builtins[j]) == 0) {
                /* Look ahead for '=' operator */
                if (i + 1 < total_tokens &&
                    tokens[i+1].type == TOKEN_OPERATOR &&
                    strcmp(tokens[i+1].lexeme, "=") == 0) {
                    add_error(tokens[i].line_no, tokens[i].col_no,
                              "Warning", "Builtin name used as variable",
                              source[tokens[i].line_no - 1],
                              "Avoid using built-in function names as variable names");
                }
                break;
            }
            j++;
        }
    }
}

/* ============================================================
   detect_invalid_operators
   Find invalid consecutive operator pairs like '+*', '-*', '+-' etc.
   Also flag an operator with no right operand at end of line.
   ============================================================ */
void detect_invalid_operators() {
    /* Invalid two-operator combos (both binary) */
    static const char *invalid_pairs[] = {
        "+*", "/*", "-*", "+/", "-/", "*/",
        "+%", "-%", "*%", "/+", "/-",
        NULL
    };

    int i;
    for (i = 0; i + 1 < total_tokens; i++) {
        if (tokens[i].type == TOKEN_OPERATOR &&
            tokens[i+1].type == TOKEN_OPERATOR &&
            tokens[i].line_no == tokens[i+1].line_no) {

            char combo[4] = {0};
            combo[0] = tokens[i].lexeme[0];
            combo[1] = tokens[i+1].lexeme[0];
            combo[2] = '\0';

            int k = 0;
            while (invalid_pairs[k] != NULL) {
                if (strcmp(combo, invalid_pairs[k]) == 0) {
                    char sug[200];
                    snprintf(sug, 199,
                             "'%s' is not a valid operator — did you mean '%c' or '%c'?",
                             combo, combo[0], combo[1]);
                    add_error(tokens[i].line_no, tokens[i].col_no,
                              "SyntaxError", "Invalid operator sequence",
                              source[tokens[i].line_no - 1], sug);
                    break;
                }
                k++;
            }
        }

        /* Operator at end of line with no right operand */
        if (tokens[i].type == TOKEN_OPERATOR) {
            /* Check if next token is on a different line or doesn't exist */
            if (i + 1 >= total_tokens ||
                tokens[i+1].line_no != tokens[i].line_no) {
                /* Single-char binary operators that need a right operand */
                char op = tokens[i].lexeme[0];
                if (op == '+' || op == '-' || op == '*' || op == '/' ||
                    op == '%' || op == '=') {
                    add_error(tokens[i].line_no, tokens[i].col_no,
                              "SyntaxError", "Operator with no right operand",
                              source[tokens[i].line_no - 1],
                              "Complete the expression after the operator");
                }
            }
        }
    }
}

/* ============================================================
   detect_undefined_variables
   Flag identifiers used in expressions that were never assigned.
   Simple heuristic: if next token after ident is NOT '=', it's a use.
   If it never appears as an assignment target, flag it.
   ============================================================ */
void detect_undefined_variables() {
    int i;

    /* Build a quick list of all identifiers that appear on the LEFT of '=' */
    char defined[MAX_SYMBOLS][100];
    int  def_count = 0;

    /* Also consider function parameters and def names as defined */
    for (i = 0; i < total_tokens; i++) {
        if (tokens[i].type == TOKEN_KEYWORD &&
            strcmp(tokens[i].lexeme, "def") == 0) {
            /* Next token is the function name */
            if (i + 1 < total_tokens &&
                tokens[i+1].type == TOKEN_IDENTIFIER) {
                if (def_count < MAX_SYMBOLS) {
                    strncpy(defined[def_count++], tokens[i+1].lexeme, 99);
                }
            }
            /* Collect parameters inside (...) */
            int j = i + 2;
            int depth = 0;
            while (j < total_tokens) {
                if (tokens[j].type == TOKEN_SEPARATOR) {
                    if (tokens[j].lexeme[0] == '(') depth++;
                    if (tokens[j].lexeme[0] == ')') { depth--; if (depth <= 0) break; }
                }
                if (depth > 0 && tokens[j].type == TOKEN_IDENTIFIER) {
                    if (def_count < MAX_SYMBOLS)
                        strncpy(defined[def_count++], tokens[j].lexeme, 99);
                }
                j++;
            }
        }

        /* Identifier followed by '=' (assignment) */
        if (tokens[i].type == TOKEN_IDENTIFIER &&
            i + 1 < total_tokens &&
            tokens[i+1].type == TOKEN_OPERATOR &&
            strcmp(tokens[i+1].lexeme, "=") == 0) {
            if (def_count < MAX_SYMBOLS)
                strncpy(defined[def_count++], tokens[i].lexeme, 99);
        }

        /* for X in ... — X is defined */
        if (tokens[i].type == TOKEN_KEYWORD &&
            strcmp(tokens[i].lexeme, "for") == 0) {
            if (i + 1 < total_tokens && tokens[i+1].type == TOKEN_IDENTIFIER) {
                if (def_count < MAX_SYMBOLS)
                    strncpy(defined[def_count++], tokens[i+1].lexeme, 99);
            }
        }
    }

    /* Now flag identifiers used but not defined */
    static const char *always_defined[] = {
        "True", "False", "None", "print", "input", "range",
        "len", "int", "float", "str", "list", "dict", "set",
        "tuple", "type", "open", "exit", "sum", "max", "min",
        "abs", "sorted", "enumerate", "self", "cls", NULL
    };

    for (i = 0; i < total_tokens; i++) {
        if (tokens[i].type != TOKEN_IDENTIFIER) continue;

        char *lex = tokens[i].lexeme;

        /* Skip if it's being assigned to right now */
        if (i + 1 < total_tokens &&
            tokens[i+1].type == TOKEN_OPERATOR &&
            strcmp(tokens[i+1].lexeme, "=") == 0) continue;

        /* Skip if it appears after 'def', 'class', 'import', 'from', 'as' */
        if (i > 0 && tokens[i-1].type == TOKEN_KEYWORD) {
            char *prev = tokens[i-1].lexeme;
            if (strcmp(prev, "def") == 0   || strcmp(prev, "class") == 0 ||
                strcmp(prev, "import") == 0 || strcmp(prev, "from") == 0 ||
                strcmp(prev, "as") == 0     || strcmp(prev, "for") == 0)
                continue;
        }

        /* Check always-defined list */
        int always = 0;
        int k = 0;
        while (always_defined[k] != NULL) {
            if (strcmp(lex, always_defined[k]) == 0) { always = 1; break; }
            k++;
        }
        if (always) continue;

        /* Check if defined in our list */
        int found = 0;
        for (k = 0; k < def_count; k++) {
            if (strcmp(lex, defined[k]) == 0) { found = 1; break; }
        }

        if (!found) {
            add_error(tokens[i].line_no, tokens[i].col_no,
                      "NameError", "Undefined variable",
                      source[tokens[i].line_no - 1],
                      "Define this variable before using it");
        }
    }
}

/* ============================================================
   detect_duplicate_params
   For each 'def' function, collect parameter names and check duplicates.
   ============================================================ */
void detect_duplicate_params() {
    int i;

    for (i = 0; i < total_tokens; i++) {
        if (tokens[i].type != TOKEN_KEYWORD ||
            strcmp(tokens[i].lexeme, "def") != 0) continue;

        /* Collect params from (...) */
        char params[50][100];
        int  param_count = 0;
        int  j = i + 1;
        int  depth = 0;
        int  inside = 0;

        while (j < total_tokens) {
            if (tokens[j].type == TOKEN_SEPARATOR &&
                tokens[j].lexeme[0] == '(') {
                inside = 1;
                depth++;
                j++;
                continue;
            }
            if (!inside) { j++; continue; }

            if (tokens[j].type == TOKEN_SEPARATOR &&
                tokens[j].lexeme[0] == ')') {
                depth--;
                if (depth <= 0) break;
            }

            if (depth == 1 && tokens[j].type == TOKEN_IDENTIFIER) {
                if (param_count < 50)
                    strncpy(params[param_count++], tokens[j].lexeme, 99);
            }
            j++;
        }

        /* Check for duplicates in the collected params */
        int p, q;
        for (p = 0; p < param_count; p++) {
            for (q = p + 1; q < param_count; q++) {
                if (strcmp(params[p], params[q]) == 0) {
                    add_error(tokens[i].line_no, tokens[i].col_no,
                              "SyntaxError", "Duplicate parameter name",
                              source[tokens[i].line_no - 1],
                              "Each parameter in a function definition must have a unique name");
                }
            }
        }
    }
}

/* ============================================================
   detect_break_outside_loop
   Track loop depth using indentation. Flag break/continue at depth 0.
   ============================================================ */
void detect_break_outside_loop() {
    int loop_depth     = 0;
    int loop_indent[MAX_LINES];
    int loop_top       = 0;

    int i;
    for (i = 0; i < total_lines; i++) {
        char *line    = source[i];
        int   line_no = i + 1;

        /* Skip blank lines */
        if (strlen(line) == 0) continue;

        /* Skip comment-only lines */
        {
            int j = 0;
            while (line[j] == ' ' || line[j] == '\t') j++;
            if (line[j] == '#') continue;
        }

        int cur_indent = get_indent_level(line);

        /* Pop loop stack when dedenting out */
        while (loop_top > 0 && cur_indent <= loop_indent[loop_top - 1]) {
            loop_top--;
            loop_depth--;
            if (loop_depth < 0) loop_depth = 0;
        }

        /* Check if this line starts a loop */
        {
            int j = cur_indent;
            if (strncmp(line + j, "for ", 4) == 0 ||
                strncmp(line + j, "while ", 6) == 0) {
                loop_indent[loop_top++] = cur_indent;
                loop_depth++;
            }
        }

        /* Find break/continue tokens on this line */
        int t;
        for (t = 0; t < total_tokens; t++) {
            if (tokens[t].line_no != line_no) continue;
            if (tokens[t].type == TOKEN_KEYWORD &&
                (strcmp(tokens[t].lexeme, "break") == 0 ||
                 strcmp(tokens[t].lexeme, "continue") == 0)) {
                if (loop_depth == 0) {
                    char sug[200];
                    snprintf(sug, 199,
                             "'%s' can only be used inside a for or while loop",
                             tokens[t].lexeme);
                    add_error(line_no, tokens[t].col_no,
                              "SyntaxError", "break/continue outside loop",
                              line, sug);
                }
            }
        }
    }
}

/* ============================================================
   detect_division_by_zero
   Look for '/' or '//' operator immediately followed by integer 0.
   ============================================================ */
void detect_division_by_zero() {
    int i;
    for (i = 0; i + 1 < total_tokens; i++) {
        if (tokens[i].type == TOKEN_OPERATOR &&
            (strcmp(tokens[i].lexeme, "/") == 0 ||
             strcmp(tokens[i].lexeme, "//") == 0)) {

            if (tokens[i+1].type == TOKEN_INTEGER &&
                strcmp(tokens[i+1].lexeme, "0") == 0) {
                add_error(tokens[i].line_no, tokens[i].col_no,
                          "ZeroDivisionError", "Division by zero literal detected",
                          source[tokens[i].line_no - 1],
                          "Division by zero is undefined — use a non-zero divisor");
            }
        }
    }
}

/* ============================================================
   detect_unreachable_code
   After a 'return' statement, flag any code at the same indent level.
   ============================================================ */
void detect_unreachable_code() {
    int i;

    for (i = 0; i < total_tokens; i++) {
        if (tokens[i].type != TOKEN_KEYWORD ||
            strcmp(tokens[i].lexeme, "return") != 0) continue;

        int return_line   = tokens[i].line_no;
        int return_indent = get_indent_level(source[return_line - 1]);

        /* Look at subsequent lines at same indent inside the same function */
        int j;
        for (j = return_line; j < total_lines; j++) {
            char *line = source[j];
            if (strlen(line) == 0) continue;

            /* Stop at comment lines */
            {
                int k = 0;
                while (line[k] == ' ' || line[k] == '\t') k++;
                if (line[k] == '#') continue;
            }

            int ind = get_indent_level(line);

            /* If we dedented past the function level, stop */
            if (ind < return_indent) break;

            /* Same indent = unreachable code */
            if (ind == return_indent) {
                /* But stop if it's another 'def' or 'class' (new scope) */
                int k = ind;
                if (strncmp(line + k, "def ", 4) == 0  ||
                    strncmp(line + k, "class ", 6) == 0 ||
                    strncmp(line + k, "return", 6) == 0) break;

                add_error(j + 1, ind,
                          "Warning", "Unreachable code after return",
                          line,
                          "Remove or move this code — it cannot be reached after 'return'");
                break; /* Only flag the first unreachable line */
            }
        }
    }
}

/* ============================================================
   detect_missing_return_colon
   Thin check: if a 'def' line doesn't end with ':', add a note.
   (Heavy colon logic is in phase3; this catches annotation-style defs.)
   ============================================================ */
void detect_missing_return_colon() {
    int i;
    for (i = 0; i < total_tokens; i++) {
        if (tokens[i].type != TOKEN_KEYWORD ||
            strcmp(tokens[i].lexeme, "def") != 0) continue;

        /* Find the end of this line */
        int def_line = tokens[i].line_no;
        char stripped[MAX_LINE_LEN];

        /* strip_inline_comment is static in phase3; we do it inline here */
        strncpy(stripped, source[def_line - 1], MAX_LINE_LEN - 1);
        stripped[MAX_LINE_LEN - 1] = '\0';
        int slen = (int)strlen(stripped);
        while (slen > 0 && (stripped[slen-1] == ' ' || stripped[slen-1] == '\t'))
            slen--;
        stripped[slen] = '\0';

        if (slen > 0 && stripped[slen - 1] != ':') {
            /* Already caught by check_missing_colon; skip duplicate */
            (void)0;
        }
    }
}

/* ============================================================
   detect_tab_space_mixing
   Standalone scan over all lines — also called from check_indentation.
   ============================================================ */
void detect_tab_space_mixing() {
    int i;
    for (i = 0; i < total_lines; i++) {
        char *line = source[i];
        int j = 0;
        int has_sp = 0, has_tab = 0;

        while (line[j] == ' ' || line[j] == '\t') {
            if (line[j] == ' ')  has_sp  = 1;
            if (line[j] == '\t') has_tab = 1;
            j++;
        }

        if (has_sp && has_tab) {
            /* Check if already reported (avoid duplicates with phase3) */
            int already = 0;
            int e;
            for (e = 0; e < error_count; e++) {
                if (errors[e].line_no == i + 1 &&
                    strcmp(errors[e].error_subtype, "Mixed tabs and spaces") == 0) {
                    already = 1;
                    break;
                }
            }
            if (!already) {
                add_error(i + 1, 0,
                          "TabError", "Mixed tabs and spaces",
                          line,
                          "Use only spaces (4 per level) or only tabs for indentation");
            }
        }
    }
}

/* ============================================================
   detect_wrong_arg_count
   First pass: record def funcname(param_count).
   Second pass: for every call funcname(...), check arg count matches.
   ============================================================ */
void detect_wrong_arg_count() {
    /* Function definitions: name + parameter count */
    char func_name[50][100];
    int  func_params[50];
    int  func_count = 0;
    int  i;

    /* Pass 1: find all def statements and count params */
    for (i = 0; i < total_tokens; i++) {
        if (tokens[i].type != TOKEN_KEYWORD ||
            strcmp(tokens[i].lexeme, "def") != 0) continue;

        /* Next token = function name */
        if (i + 1 >= total_tokens ||
            tokens[i+1].type != TOKEN_IDENTIFIER) continue;

        if (func_count >= 50) break;

        strncpy(func_name[func_count], tokens[i+1].lexeme, 99);

        /* Count params inside (...) */
        int j     = i + 2;
        int depth = 0;
        int pcount = 0;
        int inside = 0;

        while (j < total_tokens) {
            if (tokens[j].type == TOKEN_SEPARATOR &&
                tokens[j].lexeme[0] == '(') {
                inside = 1; depth++; j++; continue;
            }
            if (!inside) { j++; continue; }
            if (tokens[j].type == TOKEN_SEPARATOR &&
                tokens[j].lexeme[0] == ')') {
                depth--;
                if (depth <= 0) break;
            }
            /* Count identifiers at depth 1 (top-level params) */
            if (depth == 1 && tokens[j].type == TOKEN_IDENTIFIER) {
                pcount++;
            }
            j++;
        }

        func_params[func_count] = pcount;
        func_count++;
    }

    /* Pass 2: find all function calls and count arguments */
    for (i = 0; i < total_tokens - 1; i++) {
        if (tokens[i].type != TOKEN_IDENTIFIER) continue;
        if (tokens[i+1].type != TOKEN_SEPARATOR ||
            tokens[i+1].lexeme[0] != '(') continue;

        /* This looks like a function call — count args */
        char *call_name = tokens[i].lexeme;
        int   j         = i + 2;
        int   depth     = 1;
        int   arg_count = 0;
        int   has_args  = 0;

        while (j < total_tokens && depth > 0) {
            if (tokens[j].type == TOKEN_SEPARATOR) {
                if (tokens[j].lexeme[0] == '(') depth++;
                if (tokens[j].lexeme[0] == ')') { depth--; continue; }
                if (depth == 1 && tokens[j].lexeme[0] == ',') {
                    arg_count++;
                    j++; continue;
                }
            }
            /* Count first non-separator token as "has arguments" */
            if (depth == 1 && tokens[j].type != TOKEN_SEPARATOR) {
                has_args = 1;
            }
            j++;
        }
        if (has_args) arg_count++; /* Add 1 for the last arg */

        /* Find matching function definition */
        int f;
        for (f = 0; f < func_count; f++) {
            if (strcmp(call_name, func_name[f]) == 0) {
                if (arg_count != func_params[f]) {
                    char sug[256];
                    snprintf(sug, 255,
                             "'%s' expects %d argument(s) but got %d",
                             call_name, func_params[f], arg_count);
                    add_error(tokens[i].line_no, tokens[i].col_no,
                              "TypeError", "Wrong number of arguments",
                              source[tokens[i].line_no - 1], sug);
                }
                break;
            }
        }
    }
}

/* ============================================================
   detect_all_errors — Phase 4 entry point.
   Runs every detector in sequence.
   ============================================================ */
void detect_all_errors() {
    fprintf(stderr, "[Phase 4] Running: detect_quotation_errors...\n");
    detect_quotation_errors();

    fprintf(stderr, "[Phase 4] Running: detect_lexical_errors...\n");
    detect_lexical_errors();

    fprintf(stderr, "[Phase 4] Running: detect_invalid_variable_names...\n");
    detect_invalid_variable_names();

    fprintf(stderr, "[Phase 4] Running: detect_invalid_operators...\n");
    detect_invalid_operators();

    fprintf(stderr, "[Phase 4] Running: detect_undefined_variables...\n");
    detect_undefined_variables();

    fprintf(stderr, "[Phase 4] Running: detect_duplicate_params...\n");
    detect_duplicate_params();

    fprintf(stderr, "[Phase 4] Running: detect_break_outside_loop...\n");
    detect_break_outside_loop();

    fprintf(stderr, "[Phase 4] Running: detect_division_by_zero...\n");
    detect_division_by_zero();

    fprintf(stderr, "[Phase 4] Running: detect_unreachable_code...\n");
    detect_unreachable_code();

    fprintf(stderr, "[Phase 4] Running: detect_missing_return_colon...\n");
    detect_missing_return_colon();

    fprintf(stderr, "[Phase 4] Running: detect_tab_space_mixing...\n");
    detect_tab_space_mixing();

    fprintf(stderr, "[Phase 4] Running: detect_wrong_arg_count...\n");
    detect_wrong_arg_count();

    fprintf(stderr, "[Phase 4] Error detection complete. Total errors: %d\n", error_count);
}
