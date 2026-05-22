#include "compiler.h"

/*
 * strip_inline_comment — remove everything from '#' onward in a copy of line.
 * Also strips trailing whitespace. Result stored in 'out'.
 */
static void strip_inline_comment(const char *line, char *out) {
    int in_str  = 0;
    char quote  = 0;
    int  i      = 0;
    int  j      = 0;

    while (line[i] != '\0') {
        char c = line[i];

        if (!in_str && (c == '"' || c == '\'')) {
            in_str = 1;
            quote  = c;
            out[j++] = c;
            i++;
            continue;
        }

        if (in_str && c == '\\') {
            /* Escape — copy both chars */
            out[j++] = c;
            i++;
            if (line[i]) out[j++] = line[i++];
            continue;
        }

        if (in_str && c == quote) {
            in_str = 0;
            out[j++] = c;
            i++;
            continue;
        }

        if (!in_str && c == '#') break; /* Rest is comment */

        out[j++] = c;
        i++;
    }

    out[j] = '\0';

    /* Strip trailing whitespace */
    while (j > 0 && (out[j-1] == ' ' || out[j-1] == '\t')) {
        out[--j] = '\0';
    }
}

/*
 * check_missing_colon — checks if a compound statement line (if/for/while/def etc.)
 * ends with a colon. If not, records a SyntaxError.
 */
void check_missing_colon(char *line, int line_no) {
    char stripped[MAX_LINE_LEN];
    char trimmed[MAX_LINE_LEN];
    int  len;
    int  i;

    /* Keywords that require a trailing colon */
    static const char *colon_keywords[] = {
        "if ", "elif ", "else", "else:", "for ", "while ",
        "def ", "class ", "try", "except", "except ", "finally",
        "with ", NULL
    };

    /* Strip comments and trailing whitespace */
    strip_inline_comment(line, stripped);

    /* Trim leading whitespace into trimmed[] for keyword detection */
    i = 0;
    while (stripped[i] == ' ' || stripped[i] == '\t') i++;
    strncpy(trimmed, stripped + i, MAX_LINE_LEN - 1);
    trimmed[MAX_LINE_LEN - 1] = '\0';

    len = (int)strlen(trimmed);
    if (len == 0) return;

    /* Check if line starts with a keyword that needs a colon */
    int needs_colon = 0;
    int k = 0;
    while (colon_keywords[k] != NULL) {
        const char *kw = colon_keywords[k];
        size_t kwlen   = strlen(kw);

        /* "else" and "try"/"except"/"finally" can stand alone */
        if (strncmp(trimmed, kw, kwlen) == 0) {
            needs_colon = 1;
            break;
        }
        k++;
    }

    if (!needs_colon) return;

    /* Check last character of stripped line */
    len = (int)strlen(stripped);
    if (len == 0 || stripped[len - 1] != ':') {
        add_error(line_no, len,
                  "SyntaxError", "Missing colon",
                  line,
                  "Add ':' at the end of this compound statement line");
    }
}

/*
 * check_bracket_balance — scan the token list for unmatched brackets.
 * Uses a character stack to match openers with closers.
 */
void check_bracket_balance() {
    /* Stack holds the opening bracket characters */
    char stack_char[MAX_TOKENS];
    int  stack_line[MAX_TOKENS];
    int  stack_col[MAX_TOKENS];
    int  top = 0;

    int i;
    for (i = 0; i < total_tokens; i++) {
        char *lex = tokens[i].lexeme;

        if (tokens[i].type == TOKEN_SEPARATOR) {
            if (lex[0] == '(' || lex[0] == '[' || lex[0] == '{') {
                /* Push opener */
                stack_char[top] = lex[0];
                stack_line[top] = tokens[i].line_no;
                stack_col[top]  = tokens[i].col_no;
                top++;
            } else if (lex[0] == ')' || lex[0] == ']' || lex[0] == '}') {
                /* Pop and check match */
                char expected;
                if (lex[0] == ')')      expected = '(';
                else if (lex[0] == ']') expected = '[';
                else                    expected = '{';

                if (top == 0) {
                    char msg[100];
                    snprintf(msg, 99, "Unexpected '%c' with no matching opener", lex[0]);
                    add_error(tokens[i].line_no, tokens[i].col_no,
                              "SyntaxError", "Unexpected closing bracket",
                              source[tokens[i].line_no - 1],
                              "Remove the extra closing bracket or add the matching opener");
                } else {
                    top--;
                    if (stack_char[top] != expected) {
                        char sug[200];
                        snprintf(sug, 199,
                                 "Expected '%c' to close '%c' opened at line %d col %d",
                                 (expected == '(' ? ')' : (expected == '[' ? ']' : '}')),
                                 stack_char[top],
                                 stack_line[top], stack_col[top]);
                        add_error(tokens[i].line_no, tokens[i].col_no,
                                  "SyntaxError", "Bracket mismatch",
                                  source[tokens[i].line_no - 1], sug);
                    }
                }
            }
        }
    }

    /* Any remaining openers in the stack are unclosed */
    while (top > 0) {
        top--;
        char sug[200];
        snprintf(sug, 199, "Add closing '%c' to match '%c' opened here",
                 (stack_char[top] == '(' ? ')' :
                  (stack_char[top] == '[' ? ']' : '}')),
                 stack_char[top]);
        add_error(stack_line[top], stack_col[top],
                  "SyntaxError", "Unclosed bracket",
                  source[stack_line[top] - 1], sug);
    }
}

/*
 * check_indentation — detect indentation errors:
 *   - Unexpected indent (indent increases without a colon-ended previous line).
 *   - Bad dedent (indent decreases to a level not seen before).
 *   - Tab/space mixing in leading whitespace.
 */
void check_indentation() {
    int indent_stack[MAX_LINES];
    int stack_top    = 0;
    indent_stack[0]  = 0;

    /* Track whether the previous non-empty line ended with ':' */
    int prev_had_colon = 0;

    int i;
    for (i = 0; i < total_lines; i++) {
        char *line = source[i];
        int   line_no = i + 1;

        /* Skip blank lines */
        if (strlen(line) == 0) continue;

        /* Check for tab/space mixing in leading whitespace */
        {
            int j      = 0;
            int has_sp = 0, has_tab = 0;
            while (line[j] == ' ' || line[j] == '\t') {
                if (line[j] == ' ')  has_sp  = 1;
                if (line[j] == '\t') has_tab = 1;
                j++;
            }
            if (has_sp && has_tab) {
                add_error(line_no, 0,
                          "TabError", "Mixed tabs and spaces",
                          line,
                          "Use only spaces (4 per level) or only tabs for indentation");
            }
        }

        /* Skip comment-only lines for indent logic */
        {
            int j = 0;
            while (line[j] == ' ' || line[j] == '\t') j++;
            if (line[j] == '#') continue;
        }

        int level = get_indent_level(line);

        if (level > indent_stack[stack_top]) {
            /* Indent increased — only valid after a colon */
            if (!prev_had_colon) {
                add_error(line_no, 0,
                          "IndentationError", "Unexpected indent",
                          line,
                          "Remove extra indentation — no colon on the previous line");
            }
            /* Push new level */
            stack_top++;
            indent_stack[stack_top] = level;
        } else if (level < indent_stack[stack_top]) {
            /* Dedent — pop until we find this level */
            while (stack_top > 0 && indent_stack[stack_top] > level) {
                stack_top--;
            }
            if (indent_stack[stack_top] != level) {
                add_error(line_no, 0,
                          "IndentationError", "Dedent does not match any outer indent level",
                          line,
                          "Fix indentation to match a previous block level");
                /* Force it onto the stack to continue analysis */
                stack_top++;
                indent_stack[stack_top] = level;
            }
        }

        /* Check if this line ends with ':' (ignoring comments/whitespace) */
        {
            char stripped[MAX_LINE_LEN];
            strip_inline_comment(line, stripped);
            int slen = (int)strlen(stripped);
            /* trim trailing spaces */
            while (slen > 0 && (stripped[slen-1] == ' ' || stripped[slen-1] == '\t'))
                slen--;
            prev_had_colon = (slen > 0 && stripped[slen - 1] == ':') ? 1 : 0;
        }
    }
}

/*
 * check_syntax_all — Phase 3 entry point.
 * Runs all three syntax checks in order.
 */
void check_syntax_all() {
    int i;
    fprintf(stderr, "[Phase 3] Running syntax analysis...\n");

    /* Check each line for missing colons */
    for (i = 0; i < total_lines; i++) {
        check_missing_colon(source[i], i + 1);
    }

    /* Check bracket matching across all tokens */
    check_bracket_balance();

    /* Check indentation consistency */
    check_indentation();

    fprintf(stderr, "[Phase 3] Syntax check complete. Errors so far: %d\n", error_count);
}
