#include "compiler.h"

/* ============================================================
   PARSE TREE NODE POOL
   All nodes for all statements come from one big pool.
   We never free individual nodes — the pool lives for the
   entire run, which is fine for a single-pass compiler.
   ============================================================ */
ParseNode      node_pool[MAX_NODES];
int            node_count = 0;
ParseTreeEntry parse_tree_entries[MAX_LINES];
int            parse_tree_count = 0;

/* Allocate a fresh node from the pool */
static ParseNode *new_node(const char *symbol, int is_terminal) {
    if (node_count >= MAX_NODES) return NULL;
    ParseNode *n    = &node_pool[node_count++];
    strncpy(n->symbol, symbol, 63);
    n->symbol[63]   = '\0';
    n->lexeme[0]    = '\0';
    n->child_count  = 0;
    n->is_terminal  = is_terminal;
    return n;
}

/* Add a child to a parent (up to MAX_CHILDREN) */
static void add_child(ParseNode *parent, ParseNode *child) {
    if (!parent || !child) return;
    if (parent->child_count < MAX_CHILDREN)
        parent->children[parent->child_count++] = child;
}

/* Create a terminal leaf node with a lexeme value */
static ParseNode *make_leaf(const char *symbol, const char *lexeme) {
    ParseNode *n = new_node(symbol, 1);
    if (n) { strncpy(n->lexeme, lexeme, 63); n->lexeme[63] = '\0'; }
    return n;
}

/* ============================================================
   PARSER STATE — set fresh for each transformed statement
   ============================================================ */
static Token stmt_buf[300];   /* tokens of the current statement */
static int   stmt_len;        /* number of tokens in stmt_buf */
static int   stmt_pos;        /* current read position in stmt_buf */

static TokenType cur_type() {
    if (stmt_pos >= stmt_len) return TOKEN_EOF;
    return stmt_buf[stmt_pos].type;
}

static const char *cur_lex() {
    if (stmt_pos >= stmt_len) return "$";
    return stmt_buf[stmt_pos].lexeme;
}

static void advance_tok() {
    if (stmt_pos < stmt_len) stmt_pos++;
}

/* Convenience predicates */
static int is_kw(const char *kw) {
    return cur_type() == TOKEN_KEYWORD && strcmp(cur_lex(), kw) == 0;
}
static int is_sep(char c) {
    return cur_type() == TOKEN_SEPARATOR && cur_lex()[0] == c;
}
static int is_op(const char *op) {
    return cur_type() == TOKEN_OPERATOR && strcmp(cur_lex(), op) == 0;
}

/* ============================================================
   GRAMMAR RULES — Recursive Descent Parser
   Grammar (simplified Python):

     Statement   -> AssignStmt | IfStmt | ElifStmt | ElseStmt
                  | WhileStmt | ForStmt | FuncDef | ReturnStmt
                  | PassStmt | BreakStmt | ContinueStmt
                  | ImportStmt | ExprStmt
     AssignStmt  -> ID = Expr
     IfStmt      -> if Expr :
     WhileStmt   -> while Expr :
     ForStmt     -> for ID in Expr :
     FuncDef     -> def ID ( ParamList ) :
     ReturnStmt  -> return [Expr]
     ParamList   -> epsilon | ID (, ID)*
     Expr        -> Term ((+|-|==|!=|<|>|<=|>=) Term)*
     Term        -> Factor ((*|/|//|%) Factor)*
     Factor      -> ( Expr ) | ID | INT | FLOAT | STR

   ============================================================ */

static ParseNode *parse_expr();   /* forward decl */

/* Factor -> ( Expr ) | ID | INT | FLOAT | STR | <anything> */
static ParseNode *parse_factor() {
    ParseNode *node = new_node("Factor", 0);
    if (!node) return NULL;

    if (is_sep('(')) {
        add_child(node, make_leaf("(", "("));   advance_tok();
        add_child(node, parse_expr());
        if (is_sep(')')) { add_child(node, make_leaf(")", ")")); advance_tok(); }
    } else if (cur_type() == TOKEN_IDENTIFIER) {
        /* Could be a function call: ID ( ... ) */
        const char *name = cur_lex();
        add_child(node, make_leaf("ID", name)); advance_tok();
        if (is_sep('(')) {
            /* Treat entire call as a Factor child */
            ParseNode *call = new_node("FuncCall", 0);
            add_child(call, make_leaf("(", "(")); advance_tok();
            /* Collect arguments as expressions until ')' */
            while (stmt_pos < stmt_len && !is_sep(')')) {
                add_child(call, parse_expr());
                if (is_sep(',')) { add_child(call, make_leaf(",", ",")); advance_tok(); }
            }
            if (is_sep(')')) { add_child(call, make_leaf(")", ")")); advance_tok(); }
            add_child(node, call);
        }
    } else if (cur_type() == TOKEN_INTEGER) {
        add_child(node, make_leaf("INT", cur_lex())); advance_tok();
    } else if (cur_type() == TOKEN_FLOAT) {
        add_child(node, make_leaf("FLOAT", cur_lex())); advance_tok();
    } else if (cur_type() == TOKEN_STRING || cur_type() == TOKEN_UNKNOWN) {
        add_child(node, make_leaf("STR", cur_lex())); advance_tok();
    } else if (stmt_pos < stmt_len) {
        /* Unrecognised — consume it as an error leaf so parsing continues */
        add_child(node, make_leaf("?", cur_lex())); advance_tok();
    }

    return node;
}

/* Term -> Factor ( (* | / | // | %) Factor )* */
static ParseNode *parse_term() {
    ParseNode *node = new_node("Term", 0);
    if (!node) return NULL;

    add_child(node, parse_factor());

    while (is_op("*") || is_op("/") || is_op("//") || is_op("%") ||
           is_op("**")) {
        add_child(node, make_leaf("Op", cur_lex())); advance_tok();
        add_child(node, parse_factor());
    }

    return node;
}

/* Expr -> Term ( (binary_op) Term )* */
static ParseNode *parse_expr() {
    ParseNode *node = new_node("Expr", 0);
    if (!node) return NULL;

    /* Handle unary minus/not */
    if (is_op("-") || is_op("+")) {
        add_child(node, make_leaf("UnaryOp", cur_lex())); advance_tok();
    } else if (is_kw("not")) {
        add_child(node, make_leaf("not", "not")); advance_tok();
    }

    add_child(node, parse_term());

    /* Keep consuming binary operators and their right operand */
    while (stmt_pos < stmt_len) {
        const char *op = cur_lex();
        int is_binop =
            (cur_type() == TOKEN_OPERATOR &&
             (strcmp(op, "+")  == 0 || strcmp(op, "-")  == 0 ||
              strcmp(op, "==") == 0 || strcmp(op, "!=") == 0 ||
              strcmp(op, "<")  == 0 || strcmp(op, ">")  == 0 ||
              strcmp(op, "<=") == 0 || strcmp(op, ">=") == 0)) ||
            (cur_type() == TOKEN_KEYWORD &&
             (strcmp(op, "and") == 0 || strcmp(op, "or")  == 0 ||
              strcmp(op, "in")  == 0 || strcmp(op, "is")  == 0 ||
              strcmp(op, "not") == 0));

        if (!is_binop) break;

        add_child(node, make_leaf("Op", op)); advance_tok();
        add_child(node, parse_term());
    }

    return node;
}

/* ParamList -> epsilon | ID (, ID)* */
static ParseNode *parse_paramlist() {
    ParseNode *node = new_node("ParamList", 0);
    if (!node) return NULL;

    if (cur_type() != TOKEN_IDENTIFIER) {
        add_child(node, make_leaf("epsilon", "")); /* empty param list */
        return node;
    }

    add_child(node, make_leaf("ID", cur_lex())); advance_tok();

    while (is_sep(',') && (stmt_pos + 1 < stmt_len)) {
        add_child(node, make_leaf(",", ",")); advance_tok();
        if (cur_type() == TOKEN_IDENTIFIER) {
            add_child(node, make_leaf("ID", cur_lex())); advance_tok();
        }
    }

    return node;
}

/* Statement — the top-level dispatch */
static ParseNode *parse_statement() {
    ParseNode *node = new_node("Statement", 0);
    if (!node) return NULL;

    /* if Expr : */
    if (is_kw("if")) {
        ParseNode *s = new_node("IfStmt", 0);
        add_child(s, make_leaf("if", "if")); advance_tok();
        add_child(s, parse_expr());
        if (is_sep(':')) { add_child(s, make_leaf(":", ":")); advance_tok(); }
        add_child(node, s);

    /* elif Expr : */
    } else if (is_kw("elif")) {
        ParseNode *s = new_node("ElifStmt", 0);
        add_child(s, make_leaf("elif", "elif")); advance_tok();
        add_child(s, parse_expr());
        if (is_sep(':')) { add_child(s, make_leaf(":", ":")); advance_tok(); }
        add_child(node, s);

    /* else : */
    } else if (is_kw("else")) {
        ParseNode *s = new_node("ElseStmt", 0);
        add_child(s, make_leaf("else", "else")); advance_tok();
        if (is_sep(':')) { add_child(s, make_leaf(":", ":")); advance_tok(); }
        add_child(node, s);

    /* while Expr : */
    } else if (is_kw("while")) {
        ParseNode *s = new_node("WhileStmt", 0);
        add_child(s, make_leaf("while", "while")); advance_tok();
        add_child(s, parse_expr());
        if (is_sep(':')) { add_child(s, make_leaf(":", ":")); advance_tok(); }
        add_child(node, s);

    /* for ID in Expr : */
    } else if (is_kw("for")) {
        ParseNode *s = new_node("ForStmt", 0);
        add_child(s, make_leaf("for", "for")); advance_tok();
        if (cur_type() == TOKEN_IDENTIFIER) {
            add_child(s, make_leaf("ID", cur_lex())); advance_tok();
        }
        if (is_kw("in")) { add_child(s, make_leaf("in", "in")); advance_tok(); }
        add_child(s, parse_expr());
        if (is_sep(':')) { add_child(s, make_leaf(":", ":")); advance_tok(); }
        add_child(node, s);

    /* def ID ( ParamList ) : */
    } else if (is_kw("def")) {
        ParseNode *s = new_node("FuncDef", 0);
        add_child(s, make_leaf("def", "def")); advance_tok();
        if (cur_type() == TOKEN_IDENTIFIER) {
            add_child(s, make_leaf("ID", cur_lex())); advance_tok();
        }
        if (is_sep('(')) { add_child(s, make_leaf("(", "(")); advance_tok(); }
        add_child(s, parse_paramlist());
        if (is_sep(')')) { add_child(s, make_leaf(")", ")")); advance_tok(); }
        if (is_sep(':')) { add_child(s, make_leaf(":", ":")); advance_tok(); }
        add_child(node, s);

    /* return [Expr] */
    } else if (is_kw("return")) {
        ParseNode *s = new_node("ReturnStmt", 0);
        add_child(s, make_leaf("return", "return")); advance_tok();
        if (stmt_pos < stmt_len) add_child(s, parse_expr());
        add_child(node, s);

    /* pass */
    } else if (is_kw("pass")) {
        ParseNode *s = new_node("PassStmt", 0);
        add_child(s, make_leaf("pass", "pass")); advance_tok();
        add_child(node, s);

    /* break */
    } else if (is_kw("break")) {
        ParseNode *s = new_node("BreakStmt", 0);
        add_child(s, make_leaf("break", "break")); advance_tok();
        add_child(node, s);

    /* continue */
    } else if (is_kw("continue")) {
        ParseNode *s = new_node("ContinueStmt", 0);
        add_child(s, make_leaf("continue", "continue")); advance_tok();
        add_child(node, s);

    /* import / from */
    } else if (is_kw("import") || is_kw("from")) {
        ParseNode *s = new_node("ImportStmt", 0);
        while (stmt_pos < stmt_len) {
            add_child(s, make_leaf(cur_lex(), cur_lex())); advance_tok();
        }
        add_child(node, s);

    /* ID = Expr  OR  just Expr */
    } else if (cur_type() == TOKEN_IDENTIFIER) {
        /* Look ahead: if next token is '=' it's an assignment */
        if (stmt_pos + 1 < stmt_len &&
            stmt_buf[stmt_pos + 1].type == TOKEN_OPERATOR &&
            strcmp(stmt_buf[stmt_pos + 1].lexeme, "=") == 0) {

            ParseNode *s = new_node("AssignStmt", 0);
            add_child(s, make_leaf("ID", cur_lex())); advance_tok();  /* ID */
            add_child(s, make_leaf("=",  "="));       advance_tok();  /* = */
            add_child(s, parse_expr());
            add_child(node, s);
        } else {
            ParseNode *s = new_node("ExprStmt", 0);
            add_child(s, parse_expr());
            add_child(node, s);
        }
    } else {
        ParseNode *s = new_node("ExprStmt", 0);
        add_child(s, parse_expr());
        add_child(node, s);
    }

    return node;
}

/* ============================================================
   Parse one transformed statement (identified by line number).
   Fills stmt_buf[] with that line's tokens, then runs the parser.
   ============================================================ */
static ParseNode *parse_one_line(int line_no) {
    int i, j = 0;

    /* Collect all tokens from this line into stmt_buf */
    for (i = 0; i < total_tokens && j < 299; i++) {
        if (tokens[i].line_no == line_no) {
            stmt_buf[j++] = tokens[i];
        }
    }
    stmt_len = j;
    stmt_pos = 0;

    if (stmt_len == 0) return NULL;

    return parse_statement();
}

/* ============================================================
   parse_all_statements — public entry point.
   Called from main() after tokenize_all_lines().
   Builds a parse tree for every transformed statement.
   ============================================================ */
void parse_all_statements() {
    int i;
    fprintf(stderr, "[Parser] Building parse trees for %d statements...\n",
           transformed_count);

    parse_tree_count = 0;

    for (i = 0; i < transformed_count; i++) {
        int line_no = transformed[i].line_no;
        ParseNode *root = parse_one_line(line_no);

        parse_tree_entries[parse_tree_count].line_no = line_no;
        strncpy(parse_tree_entries[parse_tree_count].original,
                transformed[i].original, 255);
        parse_tree_entries[parse_tree_count].root = root;
        parse_tree_count++;
    }

    fprintf(stderr, "[Parser] Built %d parse trees. Total nodes used: %d\n",
           parse_tree_count, node_count);
}

/* ============================================================
   print_parse_tree — print ASCII tree to stdout.
   Call with: print_parse_tree(root, "", 1);

   Example output:
     <Statement>
     +-- <AssignStmt>
         +-- [ID: x]
         +-- [=: =]
         +-- <Expr>
             +-- <Term>
                 +-- <Factor>
                     +-- [INT: 5]
   ============================================================ */
void print_parse_tree(ParseNode *node, const char *prefix, int is_last) {
    if (!node) return;

    /* Print the connector line */
    fprintf(stderr, "%s", prefix);
    fprintf(stderr, is_last ? "+-- " : "+-- ");

    /* Print the node label */
    if (node->is_terminal && node->lexeme[0] != '\0') {
        fprintf(stderr, "[%s: %s]\n", node->symbol, node->lexeme);
    } else {
        fprintf(stderr, "<%s>\n", node->symbol);
    }

    /* Build child prefix: extend with either "    " or "|   " */
    char child_prefix[512];
    snprintf(child_prefix, 511, "%s%s",
             prefix, is_last ? "    " : "|   ");

    int i;
    for (i = 0; i < node->child_count; i++) {
        print_parse_tree(node->children[i],
                         child_prefix,
                         i == node->child_count - 1);
    }
}

/* ============================================================
   generate_parsing_tables — print LR(1)/LALR(1) action and goto
   tables for the expression sub-grammar.

   Grammar:
     E' -> E               (production 0, augmented)
     E  -> E + T           (production 1)
     E  -> E - T           (production 2)
     E  -> T               (production 3)
     T  -> T * F           (production 4)
     T  -> T / F           (production 5)
     T  -> F               (production 6)
     F  -> ( E )           (production 7)
     F  -> ID              (production 8)
     F  -> INT             (production 9)
     F  -> FLOAT           (production 10)
     F  -> STR             (production 11)

   The table below is SLR(1). For this grammar, SLR(1) = LR(1) = LALR(1)
   because there are no conflicts and all LR(1) state cores are unique.

   State encoding:
     sN  = shift to state N
     rN  = reduce by production N
     acc = accept
     (blank) = error
   ============================================================ */
void generate_parsing_tables() {
    /* Grammar productions */
    static const char *productions[] = {
        "0:  E' -> E",
        "1:  E  -> E + T",
        "2:  E  -> E - T",
        "3:  E  -> T",
        "4:  T  -> T * F",
        "5:  T  -> T / F",
        "6:  T  -> F",
        "7:  F  -> ( E )",
        "8:  F  -> ID",
        "9:  F  -> INT",
        "10: F  -> FLOAT",
        "11: F  -> STR",
        NULL
    };

    /*
     * ACTION table — rows = states 0-18, cols = terminals
     * Columns: ID  INT  FLT  STR   +    -    *    /    (    )    $
     * Index:    0    1    2    3    4    5    6    7    8    9   10
     *
     * FOLLOW(E) = {$, +, -, )}
     * FOLLOW(T) = {$, +, -, ), *, /}
     * FOLLOW(F) = {$, +, -, ), *, /}
     */
    static const char *action[19][11] = {
    /*        ID     INT    FLT    STR     +      -      *      /      (      )      $    */
    /* 0 */ {"s5",  "s6",  "s7",  "s8",  "   ", "   ", "   ", "   ", "s4",  "   ", "   "},
    /* 1 */ {"   ", "   ", "   ", "   ", "s9",  "s10", "   ", "   ", "   ", "   ", "acc"},
    /* 2 */ {"   ", "   ", "   ", "   ", "r3",  "r3",  "s11", "s12", "   ", "r3",  "r3" },
    /* 3 */ {"   ", "   ", "   ", "   ", "r6",  "r6",  "r6",  "r6",  "   ", "r6",  "r6" },
    /* 4 */ {"s5",  "s6",  "s7",  "s8",  "   ", "   ", "   ", "   ", "s4",  "   ", "   "},
    /* 5 */ {"   ", "   ", "   ", "   ", "r8",  "r8",  "r8",  "r8",  "   ", "r8",  "r8" },
    /* 6 */ {"   ", "   ", "   ", "   ", "r9",  "r9",  "r9",  "r9",  "   ", "r9",  "r9" },
    /* 7 */ {"   ", "   ", "   ", "   ", "r10", "r10", "r10", "r10", "   ", "r10", "r10"},
    /* 8 */ {"   ", "   ", "   ", "   ", "r11", "r11", "r11", "r11", "   ", "r11", "r11"},
    /* 9 */ {"s5",  "s6",  "s7",  "s8",  "   ", "   ", "   ", "   ", "s4",  "   ", "   "},
    /*10 */ {"s5",  "s6",  "s7",  "s8",  "   ", "   ", "   ", "   ", "s4",  "   ", "   "},
    /*11 */ {"s5",  "s6",  "s7",  "s8",  "   ", "   ", "   ", "   ", "s4",  "   ", "   "},
    /*12 */ {"s5",  "s6",  "s7",  "s8",  "   ", "   ", "   ", "   ", "s4",  "   ", "   "},
    /*13 */ {"   ", "   ", "   ", "   ", "s9",  "s10", "   ", "   ", "   ", "s18", "   "},
    /*14 */ {"   ", "   ", "   ", "   ", "r1",  "r1",  "s11", "s12", "   ", "r1",  "r1" },
    /*15 */ {"   ", "   ", "   ", "   ", "r2",  "r2",  "s11", "s12", "   ", "r2",  "r2" },
    /*16 */ {"   ", "   ", "   ", "   ", "r4",  "r4",  "r4",  "r4",  "   ", "r4",  "r4" },
    /*17 */ {"   ", "   ", "   ", "   ", "r5",  "r5",  "r5",  "r5",  "   ", "r5",  "r5" },
    /*18 */ {"   ", "   ", "   ", "   ", "r7",  "r7",  "r7",  "r7",  "   ", "r7",  "r7" }
    };

    /* GOTO table — rows = states, cols = non-terminals E, T, F */
    static const char *go_to[19][3] = {
    /*       E      T      F   */
    /* 0 */ {"1",   "2",   "3" },
    /* 1 */ {"  ",  "  ",  "  "},
    /* 2 */ {"  ",  "  ",  "  "},
    /* 3 */ {"  ",  "  ",  "  "},
    /* 4 */ {"13",  "2",   "3" },
    /* 5 */ {"  ",  "  ",  "  "},
    /* 6 */ {"  ",  "  ",  "  "},
    /* 7 */ {"  ",  "  ",  "  "},
    /* 8 */ {"  ",  "  ",  "  "},
    /* 9 */ {"  ",  "14",  "3" },
    /*10 */ {"  ",  "15",  "3" },
    /*11 */ {"  ",  "  ",  "16"},
    /*12 */ {"  ",  "  ",  "17"},
    /*13 */ {"  ",  "  ",  "  "},
    /*14 */ {"  ",  "  ",  "  "},
    /*15 */ {"  ",  "  ",  "  "},
    /*16 */ {"  ",  "  ",  "  "},
    /*17 */ {"  ",  "  ",  "  "},
    /*18 */ {"  ",  "  ",  "  "}
    };

    int i;

    fprintf(stderr, "\n");
    fprintf(stderr, "================================================================\n");
    fprintf(stderr, " LR(1) / LALR(1) PARSING TABLES  (Expression Sub-Grammar)\n");
    fprintf(stderr, "================================================================\n\n");

    fprintf(stderr, "Grammar Productions:\n");
    for (i = 0; productions[i] != NULL; i++) {
        fprintf(stderr, "  %s\n", productions[i]);
    }

    fprintf(stderr, "\nNote: For this grammar, LR(1) = LALR(1) = SLR(1).\n");
    fprintf(stderr, "      No shift-reduce or reduce-reduce conflicts exist.\n");
    fprintf(stderr, "      All LR(1) item set cores are unique — no states to merge.\n\n");

    /* ---- ACTION TABLE ---- */
    fprintf(stderr, "ACTION TABLE:\n");
    fprintf(stderr, "+-------+------+------+------+------+------+------+------+------+------+------+------+\n");
    fprintf(stderr, "| State |  ID  | INT  | FLT  | STR  |  +   |  -   |  *   |  /   |  (   |  )   |  $   |\n");
    fprintf(stderr, "+-------+------+------+------+------+------+------+------+------+------+------+------+\n");

    for (i = 0; i < 19; i++) {
        fprintf(stderr, "|  %2d   ", i);
        int c;
        for (c = 0; c < 11; c++) {
            fprintf(stderr, "| %-4s ", action[i][c]);
        }
        fprintf(stderr, "|\n");
    }
    fprintf(stderr, "+-------+------+------+------+------+------+------+------+------+------+------+------+\n\n");

    /* ---- GOTO TABLE ---- */
    fprintf(stderr, "GOTO TABLE:\n");
    fprintf(stderr, "+-------+------+------+------+\n");
    fprintf(stderr, "| State |  E   |  T   |  F   |\n");
    fprintf(stderr, "+-------+------+------+------+\n");

    for (i = 0; i < 19; i++) {
        fprintf(stderr, "|  %2d   | %-4s | %-4s | %-4s |\n",
               i, go_to[i][0], go_to[i][1], go_to[i][2]);
    }
    fprintf(stderr, "+-------+------+------+------+\n\n");

    /* ---- LALR(1) note ---- */
    fprintf(stderr, "LALR(1) TABLE:\n");
    fprintf(stderr, "  Identical to the LR(1) table above.\n");
    fprintf(stderr, "  Reason: no two LR(1) states share the same core,\n");
    fprintf(stderr, "  so there is nothing to merge. LALR(1) = LR(1) here.\n\n");

    /* ---- Key to actions ---- */
    fprintf(stderr, "Key: sN = shift to state N | rN = reduce by production N\n");
    fprintf(stderr, "     acc = accept           | (blank) = error\n");
    fprintf(stderr, "================================================================\n\n");
}

/* ============================================================
   generate_dot_file — write the LR(1) automaton as a Graphviz
   DOT file to lr1_automaton.dot.

   How to render: dot -Tpng lr1_automaton.dot -o lr1_automaton.png
                  or open in http://dreampuf.github.io/GraphvizOnline/

   Node types / colours:
     start  (I0)  = steel blue
     accept (I1)  = green
     shift        = light yellow (has outgoing shift transitions)
     reduce       = light salmon (no outgoing shift transitions)
   ============================================================ */
void generate_dot_file(const char *filename) {
    FILE *fp = fopen(filename, "w");
    if (!fp) {
        fprintf(stderr, "[DOT] Cannot create file '%s'\n", filename);
        return;
    }

    /* All state-transition edges: {from, to, label} */
    static const struct { int from; int to; const char *label; } edges[] = {
        /* from state 0 */
        {0,  1,  "E"},
        {0,  2,  "T"},
        {0,  3,  "F"},
        {0,  4,  "("},
        {0,  5,  "id"},
        {0,  6,  "INT"},
        {0,  7,  "FLT"},
        {0,  8,  "STR"},
        /* from state 1 */
        {1,  9,  "+"},
        {1, 10,  "-"},
        /* from state 2 */
        {2, 11,  "*"},
        {2, 12,  "/"},
        /* from state 4 (mirrors state 0 for inner exprs) */
        {4, 13,  "E"},
        {4,  2,  "T"},
        {4,  3,  "F"},
        {4,  4,  "("},
        {4,  5,  "id"},
        {4,  6,  "INT"},
        {4,  7,  "FLT"},
        {4,  8,  "STR"},
        /* from state 9  (E -> E + . T) */
        {9, 14,  "T"},
        {9,  3,  "F"},
        {9,  4,  "("},
        {9,  5,  "id"},
        {9,  6,  "INT"},
        {9,  7,  "FLT"},
        {9,  8,  "STR"},
        /* from state 10 (E -> E - . T) */
        {10, 15, "T"},
        {10,  3, "F"},
        {10,  4, "("},
        {10,  5, "id"},
        {10,  6, "INT"},
        {10,  7, "FLT"},
        {10,  8, "STR"},
        /* from state 11 (T -> T * . F) */
        {11, 16, "F"},
        {11,  4, "("},
        {11,  5, "id"},
        {11,  6, "INT"},
        {11,  7, "FLT"},
        {11,  8, "STR"},
        /* from state 12 (T -> T / . F) */
        {12, 17, "F"},
        {12,  4, "("},
        {12,  5, "id"},
        {12,  6, "INT"},
        {12,  7, "FLT"},
        {12,  8, "STR"},
        /* from state 13 (F -> ( E .) */
        {13,  9, "+"},
        {13, 10, "-"},
        {13, 18, ")"},
        /* from state 14 (E -> E+T., shift * or /) */
        {14, 11, "*"},
        {14, 12, "/"},
        /* from state 15 (E -> E-T.) */
        {15, 11, "*"},
        {15, 12, "/"},
        /* sentinel */
        {-1, -1, NULL}
    };

    /* Reduction labels for pure-reduce states */
    static const struct { int state; const char *reduce_rule; } reduce_states[] = {
        { 3,  "r6: T→F"},
        { 5,  "r8: F→id"},
        { 6,  "r9: F→INT"},
        { 7,  "r10: F→FLT"},
        { 8,  "r11: F→STR"},
        {16,  "r4: T→T*F"},
        {17,  "r5: T→T/F"},
        {18,  "r7: F→(E)"},
        {-1,  NULL}
    };

    int i;

    fprintf(fp, "/* LR(1) Automaton — generated by compiler */\n");
    fprintf(fp, "digraph LR1_Automaton {\n");
    fprintf(fp, "    rankdir=LR;\n");
    fprintf(fp, "    fontname=\"Helvetica\";\n");
    fprintf(fp, "    node [fontname=\"Helvetica\", fontsize=11];\n");
    fprintf(fp, "    edge [fontname=\"Helvetica\", fontsize=10];\n\n");

    /* --- Node definitions --- */
    /* Start state */
    fprintf(fp, "    /* Start state */\n");
    fprintf(fp, "    I0 [shape=doublecircle, style=filled, fillcolor=\"#5b9bd5\","
                " fontcolor=white, label=\"I0\\nStart\"];\n\n");

    /* Accept state */
    fprintf(fp, "    /* Accept state */\n");
    fprintf(fp, "    I1 [shape=doublecircle, style=filled, fillcolor=\"#70ad47\","
                " fontcolor=white, label=\"I1\\nE\\342\\206\\222E.\\nacc on $\"];\n\n");

    /* Reduce-only states */
    fprintf(fp, "    /* Reduce states */\n");
    for (i = 0; reduce_states[i].state != -1; i++) {
        fprintf(fp, "    I%d [shape=box, style=filled, fillcolor=\"#f4b8a0\","
                    " label=\"I%d\\n%s\"];\n",
                reduce_states[i].state,
                reduce_states[i].state,
                reduce_states[i].reduce_rule);
    }
    fprintf(fp, "\n");

    /* Shift / mixed states */
    static const int shift_states[] = {2, 4, 9, 10, 11, 12, 13, 14, 15, -1};
    fprintf(fp, "    /* Shift/mixed states */\n");
    /* Labels for each shift state */
    static const char *shift_labels[] = {
        "E\\342\\206\\222T.",    /* 2 */
        "F\\342\\206\\222(.E)",  /* 4 */
        "E\\342\\206\\222E+.T",  /* 9 */
        "E\\342\\206\\222E-.T",  /* 10 */
        "T\\342\\206\\222T*.F",  /* 11 */
        "T\\342\\206\\222T/.F",  /* 12 */
        "F\\342\\206\\222(E.)",  /* 13 */
        "E\\342\\206\\222E+T.",  /* 14 */
        "E\\342\\206\\222E-T.",  /* 15 */
    };
    for (i = 0; shift_states[i] != -1; i++) {
        fprintf(fp, "    I%d [shape=ellipse, style=filled, fillcolor=\"#fff2cc\","
                    " label=\"I%d\\n%s\"];\n",
                shift_states[i], shift_states[i], shift_labels[i]);
    }
    fprintf(fp, "\n");

    /* --- Edges --- */
    fprintf(fp, "    /* Transitions */\n");
    /* Colour terminal transitions differently from non-terminal (goto) */
    /* Non-terminals: E, T, F — drawn in blue; terminals in dark gray */
    for (i = 0; edges[i].from != -1; i++) {
        int is_nonterminal =
            (strcmp(edges[i].label, "E") == 0 ||
             strcmp(edges[i].label, "T") == 0 ||
             strcmp(edges[i].label, "F") == 0);

        if (is_nonterminal) {
            fprintf(fp,
                "    I%d -> I%d [label=\"%s\", color=\"#4472c4\","
                " fontcolor=\"#4472c4\", penwidth=2.0];\n",
                edges[i].from, edges[i].to, edges[i].label);
        } else {
            fprintf(fp,
                "    I%d -> I%d [label=\"%s\", color=\"#404040\","
                " fontcolor=\"#404040\"];\n",
                edges[i].from, edges[i].to, edges[i].label);
        }
    }

    fprintf(fp, "}\n");
    fclose(fp);

    fprintf(stderr, "[DOT] Written: %s\n", filename);
    fprintf(stderr, "      Render:  dot -Tpng %s -o lr1_automaton.png\n", filename);
    fprintf(stderr, "      Online:  paste contents at dreampuf.github.io/GraphvizOnline\n");
}
