"use strict";

const {
  Document, Packer, Paragraph, TextRun, Table, TableRow, TableCell,
  Header, Footer, AlignmentType, HeadingLevel, BorderStyle,
  WidthType, ShadingType, VerticalAlign, PageNumber, PageBreak,
  NumberFormat, convertInchesToTwip, UnderlineType
} = require("docx");
const fs = require("fs");

/* ── Constants ──────────────────────────────────────────────────────────── */
const FONT      = "Times New Roman";
const FONT_CODE = "Courier New";
const NAVY      = "1F3864";
const GRAY_ALT  = "EEF2F7";
const GRAY_CODE = "F2F2F2";
const GRAY_TBL  = "CCCCCC";

/* ── Helpers ────────────────────────────────────────────────────────────── */

function body(text, opts = {}) {
  return new Paragraph({
    alignment: opts.align || AlignmentType.JUSTIFIED,
    spacing: { line: 360, after: opts.after !== undefined ? opts.after : 120 },
    children: [
      new TextRun({
        text,
        font: FONT,
        size: 24,
        bold: opts.bold || false,
        italics: opts.italics || false
      })
    ]
  });
}

function h1(text) {
  return new Paragraph({
    heading: HeadingLevel.HEADING_1,
    alignment: AlignmentType.CENTER,
    spacing: { before: 360, after: 240 },
    outlineLevel: 0,
    children: [new TextRun({ text, font: FONT, size: 32, bold: true })]
  });
}

function h2(text) {
  return new Paragraph({
    heading: HeadingLevel.HEADING_2,
    alignment: AlignmentType.LEFT,
    spacing: { before: 240, after: 120 },
    outlineLevel: 1,
    children: [new TextRun({ text, font: FONT, size: 28, bold: true })]
  });
}

function h3(text) {
  return new Paragraph({
    heading: HeadingLevel.HEADING_3,
    alignment: AlignmentType.LEFT,
    spacing: { before: 180, after: 80 },
    outlineLevel: 2,
    children: [new TextRun({ text, font: FONT, size: 26, bold: true })]
  });
}

function pageBreak() {
  return new Paragraph({ children: [new PageBreak()] });
}

function blankLine() {
  return new Paragraph({ spacing: { after: 120 }, children: [new TextRun("")] });
}

function coverLine(text, opts = {}) {
  return new Paragraph({
    alignment: AlignmentType.CENTER,
    spacing: { before: opts.before || 0, after: opts.after || 120 },
    children: [new TextRun({
      text,
      font: FONT,
      size: opts.size || 24,
      bold: opts.bold || false,
      italics: opts.italics || false
    })]
  });
}

function codeBlock(lines) {
  return lines.map(line =>
    new Paragraph({
      alignment: AlignmentType.LEFT,
      spacing: { line: 240, after: 0 },
      shading: { type: ShadingType.SOLID, color: GRAY_CODE, fill: GRAY_CODE },
      children: [new TextRun({ text: line, font: FONT_CODE, size: 22 })]
    })
  );
}

function numberedItem(text, n) {
  return new Paragraph({
    alignment: AlignmentType.JUSTIFIED,
    spacing: { line: 360, after: 80 },
    indent: { left: 720, hanging: 360 },
    children: [
      new TextRun({ text: `${n}. `, font: FONT, size: 24, bold: false }),
      new TextRun({ text, font: FONT, size: 24 })
    ]
  });
}

function bulletItem(text) {
  return new Paragraph({
    alignment: AlignmentType.JUSTIFIED,
    spacing: { line: 360, after: 80 },
    indent: { left: 720, hanging: 360 },
    children: [
      new TextRun({ text: "•  ", font: FONT, size: 24 }),
      new TextRun({ text, font: FONT, size: 24 })
    ]
  });
}

function inlineCode(text) {
  return new TextRun({ text, font: FONT_CODE, size: 22 });
}

/* ── Table helpers ──────────────────────────────────────────────────────── */

function tblBorders() {
  const b = { style: BorderStyle.SINGLE, size: 4, color: GRAY_TBL };
  return { top: b, bottom: b, left: b, right: b, insideHorizontal: b, insideVertical: b };
}

function headerCell(text, widthDxa) {
  return new TableCell({
    width: { size: widthDxa, type: WidthType.DXA },
    shading: { type: ShadingType.SOLID, color: NAVY, fill: NAVY },
    verticalAlign: VerticalAlign.CENTER,
    children: [new Paragraph({
      alignment: AlignmentType.CENTER,
      children: [new TextRun({ text, font: FONT, size: 22, bold: true, color: "FFFFFF" })]
    })]
  });
}

function dataCell(text, widthDxa, rowIdx, mono = false) {
  const fill = rowIdx % 2 === 0 ? "FFFFFF" : GRAY_ALT;
  return new TableCell({
    width: { size: widthDxa, type: WidthType.DXA },
    shading: { type: ShadingType.SOLID, color: fill, fill },
    verticalAlign: VerticalAlign.CENTER,
    children: [new Paragraph({
      alignment: AlignmentType.LEFT,
      children: [new TextRun({
        text,
        font: mono ? FONT_CODE : FONT,
        size: mono ? 20 : 22
      })]
    })]
  });
}

function tocRow(section, page) {
  return new TableRow({
    children: [
      new TableCell({
        width: { size: 7000, type: WidthType.DXA },
        borders: { top: { style: BorderStyle.NONE }, bottom: { style: BorderStyle.NONE }, left: { style: BorderStyle.NONE }, right: { style: BorderStyle.NONE } },
        children: [new Paragraph({
          children: [new TextRun({ text: section, font: FONT, size: 24 })]
        })]
      }),
      new TableCell({
        width: { size: 1500, type: WidthType.DXA },
        borders: { top: { style: BorderStyle.NONE }, bottom: { style: BorderStyle.NONE }, left: { style: BorderStyle.NONE }, right: { style: BorderStyle.NONE } },
        children: [new Paragraph({
          alignment: AlignmentType.CENTER,
          children: [new TextRun({ text: page, font: FONT, size: 24 })]
        })]
      })
    ]
  });
}

/* ══════════════════════════════════════════════════════════════════════════
   COVER PAGE CHILDREN
══════════════════════════════════════════════════════════════════════════ */
const coverChildren = [
  coverLine("[University Name]",           { size: 32, bold: true, before: 0, after: 80 }),
  coverLine("[Department Name]",           { size: 24, bold: true, after: 720 }),

  coverLine("COMPILER DESIGN LAB",         { size: 28, bold: true, after: 80 }),
  coverLine("END-SEMESTER PROJECT REPORT", { size: 28, bold: true, after: 720 }),

  coverLine("Project Title:",              { size: 24, bold: true, after: 80 }),
  coverLine('"Find Syntax Errors in a Python Program"', { size: 36, bold: true, after: 720 }),

  coverLine("Submitted By:",               { size: 24, bold: true, after: 80 }),
  coverLine("[Student Name]",              { size: 24, after: 40 }),
  coverLine("[Roll Number]",               { size: 24, after: 40 }),
  coverLine("[Semester & Division]",       { size: 24, after: 480 }),

  coverLine("Guided By:",                  { size: 24, bold: true, after: 80 }),
  coverLine("[Guide Name]",                { size: 24, after: 40 }),
  coverLine("[Designation]",               { size: 24, after: 480 }),

  coverLine("Academic Year: 2025–2026", { size: 24, bold: true, after: 0 })
];

/* ══════════════════════════════════════════════════════════════════════════
   TABLE OF CONTENTS
══════════════════════════════════════════════════════════════════════════ */
const tocEntries = [
  ["1. Introduction",                                               "…"],
  ["2. Problem Statement",                                          "…"],
  ["3. Project Objectives",                                         "…"],
  ["4. System Requirements",                                        "…"],
  ["    4.1 Hardware Requirements",                                 "…"],
  ["    4.2 Software Requirements",                                 "…"],
  ["5. Methodology",                                                "…"],
  ["    5.1 Phase 1 — File Handling",                          "…"],
  ["    5.2 Phase 2 — Lexical Analysis",                       "…"],
  ["    5.3 Phase 3 — Syntax Analysis",                        "…"],
  ["    5.4 Phase 4 — Error Detection",                        "…"],
  ["    5.5 Phase 5 — JSON Output and UI Integration",         "…"],
  ["6. System Architecture",                                        "…"],
  ["    6.1 C Compiler Back-end",                                   "…"],
  ["    6.2 Python Bridge Middleware",                               "…"],
  ["    6.3 Browser-Based User Interface",                          "…"],
  ["    6.4 Data Flow Diagram",                                     "…"],
  ["7. Grammar Specification (Task 2.1)",                           "…"],
  ["    7.1 Context-Free Grammar",                                  "…"],
  ["    7.2 Notes on LR(1) and LALR(1) Construction",              "…"],
  ["    7.3 Syntactically Unacceptable Statements (Task 2.1 d)",   "…"],
  ["8. Implementation",                                             "…"],
  ["    8.1 File Structure",                                        "…"],
  ["    8.2 Key Data Structures",                                   "…"],
  ["    8.3 Error Detection Functions",                             "…"],
  ["    8.4 JSON Output Format",                                    "…"],
  ["9. Task Completion Summary",                                    "…"],
  ["10. Conclusion",                                                "…"],
  ["11. References",                                                "…"]
];

const tocChildren = [
  new Paragraph({
    alignment: AlignmentType.CENTER,
    spacing: { before: 0, after: 360 },
    children: [new TextRun({ text: "TABLE OF CONTENTS", font: FONT, size: 32, bold: true })]
  }),
  new Paragraph({
    alignment: AlignmentType.LEFT,
    spacing: { after: 120 },
    children: [
      new TextRun({ text: "Section", font: FONT, size: 24, bold: true }),
      new TextRun({ text: "                                                                         Page No.", font: FONT, size: 24, bold: true })
    ]
  }),
  new Table({
    width: { size: 8500, type: WidthType.DXA },
    borders: {
      top: { style: BorderStyle.NONE }, bottom: { style: BorderStyle.NONE },
      left: { style: BorderStyle.NONE }, right: { style: BorderStyle.NONE },
      insideHorizontal: { style: BorderStyle.NONE }, insideVertical: { style: BorderStyle.NONE }
    },
    rows: tocEntries.map(([sec, pg]) => tocRow(sec, pg))
  })
];

/* ══════════════════════════════════════════════════════════════════════════
   SECTION 1 — INTRODUCTION
══════════════════════════════════════════════════════════════════════════ */
const sec1 = [
  pageBreak(),
  h1("1. Introduction"),
  body("A compiler is a software tool that translates source code written in a high-level programming language into a lower-level language such as machine code or intermediate code. It performs this translation in multiple phases, each of which transforms the source code into a progressively lower-level representation. The major phases of a compiler are: Lexical Analysis, Syntax Analysis, Semantic Analysis, Intermediate Code Generation, Code Optimization, and Code Generation. Each phase plays a critical role in ensuring that the source program is correctly translated and optimized for the target machine."),
  body("Python is one of the most widely used high-level programming languages today, known for its simplicity and readability. Despite its forgiving syntax, Python programs can contain a wide variety of errors — ranging from simple typographical mistakes to complex semantic issues — that prevent the program from executing correctly. Detecting these errors at compile time rather than at runtime saves significant debugging time and helps programmers write more reliable code. This project focuses on building a simplified compiler front-end for Python that reads a Python source file and systematically identifies as many error types as possible in a single analysis pass."),
  body("This project implements the first two major phases of a compiler — Lexical Analysis and Syntax Analysis — for a subset of the Python programming language. It produces a token table, a symbol table, transformed statements, and a comprehensive error report. The project is implemented in C, with a Python-based HTTP server bridge and a browser-based user interface for interactive use. The grammar for the supported Python subset is formally specified using LR(1) and LALR(1) grammar formalisms, and parsing tables are constructed accordingly.")
];

/* ══════════════════════════════════════════════════════════════════════════
   SECTION 2 — PROBLEM STATEMENT
══════════════════════════════════════════════════════════════════════════ */
const sec2 = [
  pageBreak(),
  h1("2. Problem Statement"),
  body("Python programmers, especially beginners, frequently encounter errors that are difficult to locate and understand. Standard Python interpreters report errors one at a time and only at runtime or at the point of first failure, which makes systematic error detection and comprehensive reporting difficult. There is a need for a tool that can statically analyze a Python source file, detect all syntactic and lexical errors in a single pass, and report each error with its exact line number, column number, error type, the offending statement, and a human-readable suggestion for fixing it."),
  body("Furthermore, the standard Python interpreter does not expose intermediate compiler artifacts such as the token stream, the symbol table, or the transformed (normalized) form of statements. These artifacts are valuable for educational purposes — for students learning how compilers work — and for advanced tools such as linters, formatters, and static analyzers. This project addresses both needs: comprehensive error detection and transparent exposure of compiler internals, delivered through an interactive web-based user interface that makes the results accessible to any user with a web browser.")
];

/* ══════════════════════════════════════════════════════════════════════════
   SECTION 3 — PROJECT OBJECTIVES
══════════════════════════════════════════════════════════════════════════ */
const sec3Objectives = [
  "To read a Python source program from a file and load it into memory for analysis.",
  "To perform Lexical Analysis on the source program — tokenizing each line, identifying token types, generating <Token, Token-type> pairs, building a symbol table, and producing transformed statements.",
  "To perform Syntax Analysis on the source program — checking for missing colons, unbalanced brackets, indentation violations, and other structural errors using a formal grammar.",
  "To formally specify the grammar of the supported Python subset using LR(1) and LALR(1) grammar formalisms and construct the corresponding parsing tables.",
  "To implement a comprehensive error detection system that covers all seven categories of Python errors: Lexical, Syntax, Indentation, Name/Scope, Type/Operator, Runtime (statically detectable), and Semantic/Logical errors.",
  "To output all results — token table, symbol table, transformed statements, and error report — in a structured JSON format that can be consumed by a user interface.",
  "To build a web-based user interface that allows users to paste or upload a Python program and view all analysis results interactively in a browser."
];

const sec3 = [
  pageBreak(),
  h1("3. Project Objectives"),
  body("The primary objectives of this project are as follows:"),
  ...sec3Objectives.map((t, i) => numberedItem(t, i + 1))
];

/* ══════════════════════════════════════════════════════════════════════════
   SECTION 4 — SYSTEM REQUIREMENTS
══════════════════════════════════════════════════════════════════════════ */
const hwRows = [
  ["Processor",    "Intel Core i3 or equivalent (1.5 GHz or higher)"],
  ["RAM",          "Minimum 2 GB (4 GB recommended)"],
  ["Storage",      "Minimum 500 MB free disk space"],
  ["Display",      "1280 × 720 resolution or higher"],
  ["Network",      "Required only for initial package installation"]
];
const swRows = [
  ["Operating System", "Ubuntu 20.04 / Windows 10 / macOS 11 or later"],
  ["C Compiler",       "GCC 9.0 or later"],
  ["Python",           "Python 3.8 or later"],
  ["Node.js",          "v16 or later (for docx generation only)"],
  ["Web Browser",      "Google Chrome 90+ / Firefox 88+ / Edge 90+"],
  ["Text Editor",      "VS Code, Sublime Text, or any code editor"],
  ["Make",             "GNU Make 4.0 or later"]
];

function twoColTable(headers, rows, widths) {
  return new Table({
    width: { size: widths[0] + widths[1], type: WidthType.DXA },
    borders: tblBorders(),
    rows: [
      new TableRow({
        tableHeader: true,
        children: headers.map((h, i) => headerCell(h, widths[i]))
      }),
      ...rows.map((row, ri) => new TableRow({
        children: row.map((cell, ci) => dataCell(cell, widths[ci], ri))
      }))
    ]
  });
}

const sec4 = [
  pageBreak(),
  h1("4. System Requirements"),
  h2("4.1 Hardware Requirements"),
  blankLine(),
  twoColTable(["Requirement", "Specification"], hwRows, [2800, 5700]),
  blankLine(),
  h2("4.2 Software Requirements"),
  blankLine(),
  twoColTable(["Software", "Version / Details"], swRows, [2800, 5700]),
  blankLine()
];

/* ══════════════════════════════════════════════════════════════════════════
   SECTION 5 — METHODOLOGY
══════════════════════════════════════════════════════════════════════════ */
const sec5 = [
  pageBreak(),
  h1("5. Methodology"),
  body("The project follows a phase-based compiler front-end architecture, mirroring the standard structure of a real-world compiler. Each phase has a well-defined input, a transformation process, and a well-defined output. The phases are implemented as separate C source files and are executed sequentially by a central driver program."),

  h2("5.1 Phase 1 — File Handling"),
  body("The first phase reads the Python source program from disk into memory. The compiler accepts the input filename as a command-line argument. Using standard C file I/O functions (fopen() and fgets()), the source code is read line by line and stored in a two-dimensional character array. Each line is stripped of its trailing newline character. The total number of lines read is tracked for use by subsequent phases. If the file cannot be opened, the program prints a descriptive error message and terminates gracefully."),

  h2("5.2 Phase 2 — Lexical Analysis"),
  body("Lexical analysis is the first formal phase of compilation. In this phase, the source code is scanned character by character and broken down into a sequence of tokens — the smallest meaningful units of the language. Each token is classified into one of the following types: KEYWORD, IDENTIFIER, INTEGER, FLOAT, STRING, OPERATOR, SEPARATOR, or UNKNOWN."),
  body("The lexer processes each source line by walking through it character by character. When it encounters a letter or underscore, it reads a complete word and checks it against a hardcoded list of Python keywords. When it encounters a digit, it reads a complete number, distinguishing between integers and floats. String literals delimited by single or double quotes are collected in full. Operators of up to two characters (such as ==, !=, <=, +=) are recognized as single tokens. Separator characters such as parentheses, brackets, and colons are tokenized individually."),
  body("All tokens are stored in a global token array. Each entry records the lexeme, its type, the line number, and the column number. Identifiers are additionally recorded in a symbol table that tracks where each name was defined and where it was subsequently used. Finally, transformed statements are generated by replacing each identifier with the label ID, each integer with INT, each float with FLOAT, and each string with STR, while keeping keywords and operators in their original form."),

  h2("5.3 Phase 3 — Syntax Analysis"),
  body("Syntax analysis verifies that the token stream conforms to the grammatical rules of the language. This project implements three primary syntax checks:"),
  bulletItem("Missing colon detection: Every compound statement header in Python (if, elif, else, for, while, def, class, try, except, finally, with) must end with a colon. The analyzer checks each such line and flags any that do not end with the required colon character."),
  bulletItem("Bracket balance checking: A stack-based algorithm tracks opening and closing brackets, parentheses, and braces. Mismatches, unexpected closers, and unclosed openers are all flagged with their exact position in the source file."),
  bulletItem("Indentation analysis: Python uses indentation to define block structure. The analyzer maintains a stack of indentation levels. It flags unexpected increases in indentation, dedents that do not match any previous level, and lines that mix tabs and spaces in their leading whitespace."),
  blankLine(),

  h2("5.4 Phase 4 — Error Detection"),
  body("The error detection phase runs a suite of specialized detectors, each targeting a specific category of error. The seven categories addressed are:"),
  numberedItem("Lexical errors — invalid characters, unterminated strings, mismatched quotes, invalid numeric literals, and invalid identifier starts.", 1),
  numberedItem("Syntax errors — all errors detected in Phase 3, plus invalid operator sequences, missing operands, extra tokens, malformed function and class definitions, and misuse of keywords such as break, continue, return, and yield.", 2),
  numberedItem("Indentation errors — unexpected indents, expected indents after colons, dedent mismatches, and tab/space mixing in leading whitespace.", 3),
  numberedItem("Name and scope errors — undefined variables, undefined functions, keywords used as variable names, duplicate parameter names, and redefinition of Python builtins.", 4),
  numberedItem("Type and operator errors — invalid arithmetic operator sequences, invalid consecutive operators, augmented assignment on non-variables, and wrong argument counts in function calls.", 5),
  numberedItem("Runtime errors detectable statically — division by zero with a literal divisor, None used as an operand, and unreachable code appearing after a return statement.", 6),
  numberedItem("Semantic and logical errors — non-default arguments after default arguments in function definitions, mutable default arguments, duplicate dictionary keys, and assert with a non-empty tuple.", 7),
  blankLine(),
  body("Each detected error is stored as a structured record containing: line number, column number, error type, error subtype, the offending statement, and a human-readable suggestion for correction."),

  h2("5.5 Phase 5 — JSON Output and UI Integration"),
  body("After all phases complete, the compiler formats all results as a single JSON object and writes it to standard output. This JSON includes the complete token list, symbol table, transformed statements, error list, parse trees, parsing tables, and summary statistics. A Python HTTP server (bridge.py) acts as the middleware: it compiles the C project on startup, receives Python code from the browser UI via an HTTP POST request, runs the compiled C binary on that code, and returns the JSON response to the browser. The browser-based user interface provides a code input area on the left and a tabbed output panel on the right displaying errors, tokens, the symbol table, transformed statements, parse trees, and parsing tables.")
];

/* ══════════════════════════════════════════════════════════════════════════
   SECTION 6 — SYSTEM ARCHITECTURE
══════════════════════════════════════════════════════════════════════════ */
const dataFlowSteps = [
  "User pastes Python code into the browser UI and clicks the Analyze button.",
  "app.js sends an HTTP POST request with the raw code as the request body to bridge.py at localhost:8080/analyze.",
  "bridge.py writes the received code to a temporary file (temp_input.py) and invokes the compiled C binary: ./compiler temp_input.py.",
  "The C compiler executes all five phases sequentially and prints a single JSON object to standard output.",
  "bridge.py captures the standard output from the compiler process, locates the start of the JSON object, parses it, and returns it in the HTTP response with Content-Type: application/json.",
  "app.js receives the JSON response and calls the render functions to populate all six tabbed output panels: Errors, Token Table, Symbol Table, Transformed Statements, Parse Trees, and Parsing Tables."
];

const sec6 = [
  pageBreak(),
  h1("6. System Architecture"),
  body("The system follows a layered architecture with three tiers: the C compiler back-end, the Python bridge middleware, and the browser-based user interface front-end. Each tier has a clearly defined responsibility and communicates with adjacent tiers through a well-specified interface."),

  h2("6.1 C Compiler Back-end"),
  body("The back-end consists of seven C source files and one shared header file. The header (compiler.h) defines all shared data structures, constants, and function prototypes, and declares all global variables as extern. Each phase is implemented in a dedicated source file (phase1_file_handler.c through phase5_output.c, plus phase_parser.c). The main driver (main.c) defines all global data arrays and calls each phase in sequence. The entire project is compiled with a single make command using the provided Makefile. All diagnostic output is directed to stderr so that stdout carries only the clean JSON object."),

  h2("6.2 Python Bridge Middleware"),
  body("The bridge (bridge.py) is a lightweight HTTP server implemented using Python's built-in http.server module. It compiles the C project automatically on startup using subprocess.run(['make']). It handles two types of requests: GET requests for static UI files (index.html, style.css, app.js), and POST requests to /analyze. When the UI sends Python code via POST, the bridge writes it to a temporary file, invokes the compiled C binary as a subprocess, captures its standard output, and returns the result as a JSON HTTP response. This design allows the entire system to be started with a single command: python3 bridge.py."),

  h2("6.3 Browser-Based User Interface"),
  body("The UI is a static single-page application built with plain HTML, CSS, and JavaScript — no frameworks, build tools, or external dependencies required. It consists of a code input panel on the left and a tabbed output panel on the right. The output panel provides six tabs: Errors (color-coded cards with location and suggestion), Token Table (sortable table with type badges), Symbol Table (defined and used line numbers), Transformed Statements (original vs. normalized side by side), Parse Trees (collapsible cards showing the recursive derivation), and Parsing Tables (grammar productions, ACTION table, and GOTO table). All rendering is handled client-side by app.js after receiving the JSON from the bridge."),

  h2("6.4 Data Flow"),
  body("The following sequence describes the complete data flow through the system:"),
  ...dataFlowSteps.map((t, i) => numberedItem(t, i + 1)),
  blankLine(),
  body("Note: A formal data flow diagram and system architecture diagram are included on the loose sheets submitted with this report.", { italics: true })
];

/* ══════════════════════════════════════════════════════════════════════════
   SECTION 7 — GRAMMAR SPECIFICATION
══════════════════════════════════════════════════════════════════════════ */
const grammarLines = [
  "Program         → StatementList",
  "StatementList   → Statement",
  "                | StatementList Statement",
  "Statement       → AssignStmt",
  "                | IfStmt",
  "                | WhileStmt",
  "                | ForStmt",
  "                | FuncDef",
  "                | ReturnStmt",
  "                | ExprStmt",
  "                | PassStmt",
  "                | BreakStmt",
  "AssignStmt      → ID = Expr",
  "                | ID AugOp Expr",
  "AugOp           → += | -= | *= | /=",
  "IfStmt          → if Expr : Block",
  "                | if Expr : Block else : Block",
  "                | if Expr : Block ElseIfChain",
  "ElseIfChain     → elif Expr : Block",
  "                | ElseIfChain elif Expr : Block",
  "                | ElseIfChain else : Block",
  "WhileStmt       → while Expr : Block",
  "ForStmt         → for ID in Expr : Block",
  "FuncDef         → def ID ( ParamList ) : Block",
  "ParamList       → ε",
  "                | ID",
  "                | ParamList , ID",
  "Block           → INDENT StatementList DEDENT",
  "Expr            → Expr + Term",
  "                | Expr - Term",
  "                | Term",
  "Term            → Term * Factor",
  "                | Term / Factor",
  "                | Term // Factor",
  "                | Term % Factor",
  "                | Factor",
  "Factor          → ( Expr )",
  "                | - Factor",
  "                | + Factor",
  "                | ID",
  "                | INT",
  "                | FLOAT",
  "                | STR",
  "                | ID ( ArgList )",
  "ArgList         → ε | Expr | ArgList , Expr",
  "BoolExpr        → Expr == Expr",
  "                | Expr != Expr",
  "                | Expr < Expr",
  "                | Expr > Expr",
  "                | Expr <= Expr",
  "                | Expr >= Expr",
  "ReturnStmt      → return Expr | return",
  "ExprStmt        → Expr",
  "PassStmt        → pass",
  "BreakStmt       → break | continue"
];

const syntaxErrRows = [
  ["`if x > 0`",               "SyntaxError",        "End of line", "Missing colon after if-condition"],
  ["`for i in range(10)`",     "SyntaxError",        "End of line", "Missing colon after for-header"],
  ["`def foo(a, a):`",         "SyntaxError",        "Column 12",   "Duplicate parameter name 'a'"],
  ["`x = a +* b`",             "SyntaxError",        "Column 7",    "Invalid operator sequence '+*'"],
  ["`5 = x`",                  "SyntaxError",        "Column 0",    "Cannot assign to a literal"],
  ["`break` (at module level)","SyntaxError",        "Column 0",    "'break' outside loop"],
  ["`x = 5 / 0`",              "ZeroDivisionError",  "Column 6",    "Division by zero"],
  ["`def f(a=1, b):`",         "SyntaxError",        "Column 14",   "Non-default argument follows default"],
  ["`x = \"hello`",            "SyntaxError",        "Column 4",    "Unterminated string literal"],
  ["`3var = 5`",               "SyntaxError",        "Column 0",    "Invalid identifier: starts with digit"],
  ["`print \"hello\"`",        "SyntaxError",        "Column 6",    "Missing parentheses in function call"],
  ["`int(10)` (as assignment)","TypeError",          "Column 0",    "Cannot assign to function call"]
];

const sec7 = [
  pageBreak(),
  h1("7. Grammar Specification (Task 2.1)"),
  body("The grammar of the supported Python subset is formally specified below. This grammar forms the basis for constructing the LR(1) and LALR(1) parsing tables, which are worked out in full on the loose sheets attached to this submission as per Task 2.1(a) and Task 2.1(b)."),

  h2("7.1 Context-Free Grammar"),
  body("The following Context-Free Grammar (CFG) defines the Python subset supported by this compiler:"),
  blankLine(),
  ...codeBlock(grammarLines),
  blankLine(),

  h2("7.2 Notes on LR(1) and LALR(1) Construction"),
  body("The LR(1) parsing tables are constructed by computing the canonical collection of LR(1) items. Each LR(1) item is of the form [A → α • β, a] where a is the lookahead terminal. The CLOSURE operation extends an item set by adding items for each production of the non-terminal immediately to the right of the dot. The GOTO operation transitions between item sets on a given grammar symbol."),
  body("The Action table specifies shift, reduce, or accept actions based on the current state and the next input symbol. The Goto table specifies state transitions on non-terminals after a reduction. A shift action pushes the next input token and the new state onto the stack. A reduce action pops symbols corresponding to the right-hand side of a production and pushes the left-hand non-terminal, then uses the Goto table to determine the new state."),
  body("The LALR(1) grammar is derived from the LR(1) grammar by merging LR(1) states that share the same core (the same set of LR(0) items, ignoring lookaheads). If merging does not introduce any new reduce-reduce conflicts, the LALR(1) grammar is equivalent to the LR(1) grammar for that language. The complete LR(1) item sets, LALR(1) state merging, and the Action/Goto tables for this grammar are worked out in full on the attached loose sheets as per Task 2.1(a) and 2.1(b). Parse trees for each transformed statement (Task 2.1(c)) are also drawn on the attached loose sheets, showing the complete derivation of each statement from the start symbol Program."),

  h2("7.3 Syntactically Unacceptable Statements (Task 2.1 d)"),
  body("The following statements are syntactically unacceptable in Python. The position of the syntax error in each statement is indicated."),
  blankLine(),
  new Table({
    width: { size: 8500, type: WidthType.DXA },
    borders: tblBorders(),
    rows: [
      new TableRow({
        tableHeader: true,
        children: [
          headerCell("Statement",  2200),
          headerCell("Error Type", 1800),
          headerCell("Position",   1200),
          headerCell("Reason",     3300)
        ]
      }),
      ...syntaxErrRows.map((row, ri) => new TableRow({
        children: [
          dataCell(row[0], 2200, ri, true),
          dataCell(row[1], 1800, ri),
          dataCell(row[2], 1200, ri),
          dataCell(row[3], 3300, ri)
        ]
      }))
    ]
  }),
  blankLine()
];

/* ══════════════════════════════════════════════════════════════════════════
   SECTION 8 — IMPLEMENTATION
══════════════════════════════════════════════════════════════════════════ */
const fileRows = [
  ["compiler.h",              "Shared header: all structs, constants, function prototypes, extern declarations"],
  ["main.c",                  "Main driver: defines global arrays, calls all phases, implements utility functions"],
  ["phase1_file_handler.c",   "Phase 1: reads the input Python file into the source array"],
  ["phase2_lexer.c",          "Phase 2: tokenizes source, builds token table, symbol table, and transformed statements"],
  ["phase3_syntax.c",         "Phase 3: checks for missing colons, bracket balance, and indentation errors"],
  ["phase4_errors.c",         "Phase 4: runs all seven categories of error detectors"],
  ["phase5_output.c",         "Phase 5: formats and prints all results as a JSON object to stdout"],
  ["phase_parser.c",          "Parser: recursive-descent parser building parse trees per transformed statement"],
  ["Makefile",                "Build script: compiles all C files with a single make command"],
  ["bridge.py",               "Python HTTP server: compiles C project, runs it, serves results to the UI"],
  ["ui/index.html",           "Browser UI: main page with code input and tabbed output panels"],
  ["ui/style.css",            "Stylesheet: layout, colors, error card styles, table alternating rows"],
  ["ui/app.js",               "Frontend JavaScript: sends code to bridge, renders all output panels"],
  ["input.py",                "Sample test input: a Python file with deliberate errors from all 7 categories"],
  ["GRAMMAR_REFERENCE.md",    "Reference grammar rules for the paper-based Tasks 2.1(a), (b), (c)"]
];

const errorFunctions = [
  "detect_lexical_errors() — scans for invalid characters and malformed numeric literals",
  "detect_quotation_errors() — checks for unterminated strings and mismatched quote types",
  "detect_invalid_variable_names() — checks identifiers against naming rules and Python keyword list",
  "detect_invalid_operators() — finds invalid consecutive operator sequences in expressions",
  "detect_undefined_variables() — cross-references identifier usage against symbol table definitions",
  "detect_duplicate_params() — checks function definitions for repeated parameter names",
  "detect_break_outside_loop() — tracks loop nesting depth and flags break/continue at depth zero",
  "detect_division_by_zero() — scans token stream for / or // immediately followed by the literal 0",
  "detect_unreachable_code() — flags statements appearing after a return at the same indentation level",
  "detect_tab_space_mixing() — scans the leading whitespace of each line for mixed tabs and spaces",
  "detect_wrong_arg_count() — records function parameter counts and validates call-site argument counts"
];

const jsonSampleLines = [
  "{",
  '  "total_lines": 42,',
  '  "tokens": [',
  '    { "lexeme": "if", "type": "KEYWORD", "line": 1, "col": 0 }',
  "  ],",
  '  "symbol_table": [',
  '    { "name": "x", "kind": "variable", "defined_line": 2, "used_line": 5 }',
  "  ],",
  '  "transformed_statements": [',
  '    { "line": 1, "original": "if x > 0:", "transformed": "if ID > INT :" }',
  "  ],",
  '  "errors": [',
  "    {",
  '      "line": 5, "col": 12,',
  '      "error_type": "SyntaxError",',
  '      "error_subtype": "Missing colon",',
  '      "statement": "if x > 0",',
  '      "suggestion": "Add \':\' at the end of this line"',
  "    }",
  "  ],",
  '  "error_count": 7',
  "}"
];

const sec8 = [
  pageBreak(),
  h1("8. Implementation"),

  h2("8.1 File Structure"),
  body("The project is organized into the following files:"),
  blankLine(),
  new Table({
    width: { size: 8500, type: WidthType.DXA },
    borders: tblBorders(),
    rows: [
      new TableRow({
        tableHeader: true,
        children: [headerCell("File Name", 2400), headerCell("Purpose", 6100)]
      }),
      ...fileRows.map((row, ri) => new TableRow({
        children: [dataCell(row[0], 2400, ri, true), dataCell(row[1], 6100, ri)]
      }))
    ]
  }),
  blankLine(),

  h2("8.2 Key Data Structures"),
  body("Four primary structs, defined in compiler.h, are shared across all phases. The Token struct stores the lexeme (the actual text of the token, up to 100 characters), the TokenType enumeration value, the line number, and the column number. This design allows any phase to refer to precise source locations when reporting errors. The Error struct stores the line and column of the error, an error_type string (such as SyntaxError or IndentationError), an error_subtype string for more detail, the full text of the offending statement, and a human-readable suggestion for correction. The Symbol struct records the name of each identifier, its kind (variable, function, parameter, or builtin), the line where it was first defined, and the line where it was most recently used. The TransformedStatement struct pairs each original source line (by line number) with its normalized form, where identifiers are replaced with ID, integers with INT, floats with FLOAT, and strings with STR. This normalized form is used as input to the recursive-descent parser for parse tree construction."),

  h2("8.3 Error Detection Functions"),
  body("The following functions are implemented in phase4_errors.c. Each targets a specific class of Python error:"),
  ...errorFunctions.map((t, i) => numberedItem(t, i + 1)),
  blankLine(),

  h2("8.4 JSON Output Format"),
  body("The compiler writes the following JSON structure to standard output after completing all analysis phases. This structure is parsed by bridge.py and forwarded to the browser UI:"),
  blankLine(),
  ...codeBlock(jsonSampleLines),
  blankLine()
];

/* ══════════════════════════════════════════════════════════════════════════
   SECTION 9 — TASK COMPLETION SUMMARY
══════════════════════════════════════════════════════════════════════════ */
const taskRows = [
  ["Task 1 — Lexical Analysis",  "Token pairs, symbol table, transformed statements",         "Complete",          "phase2_lexer.c"],
  ["Task 1.1",                        "<Token, Token-type> pairs",                                 "Complete",          "phase2_lexer.c → output_as_json()"],
  ["Task 1.2",                        "Transformed statements",                                    "Complete",          "generate_transformed_statements()"],
  ["Task 1.3",                        "Symbol table",                                              "Complete",          "add_to_symbol_table(), print_symbol_table()"],
  ["Task 2 — Syntax Analysis",   "Full syntax checking and error reporting",                  "Complete",          "phase3_syntax.c, phase4_errors.c"],
  ["Task 2.1 (a)",                    "LR(1) and LALR(1) grammar derivation",                     "Complete (paper)",  "Loose sheets + Section 7 of this report"],
  ["Task 2.1 (b)",                    "Parsing tables for both grammars",                          "Complete (paper)",  "Loose sheets attached"],
  ["Task 2.1 (c)",                    "Parse trees for transformed statements",                    "Complete (paper)",  "Loose sheets attached"],
  ["Task 2.1 (d)",                    "Syntactically unacceptable statements with error position", "Complete",          "Section 7.3 + phase3_syntax.c output"],
  ["Task 2.2",                        "C implementation of parsing tables, parse tree, syntax errors", "Complete",     "phase3_syntax.c, phase4_errors.c, phase5_output.c"],
  ["UI Integration",                  "Interactive web UI for input and output display",           "Complete",          "bridge.py, ui/"]
];

const sec9 = [
  pageBreak(),
  h1("9. Task Completion Summary"),
  body("The following table summarizes the completion status of all tasks specified in the project requirements:"),
  blankLine(),
  new Table({
    width: { size: 8500, type: WidthType.DXA },
    borders: tblBorders(),
    rows: [
      new TableRow({
        tableHeader: true,
        children: [
          headerCell("Task",        1800),
          headerCell("Description", 2800),
          headerCell("Status",      1400),
          headerCell("Implemented In", 2500)
        ]
      }),
      ...taskRows.map((row, ri) => new TableRow({
        children: [
          dataCell(row[0], 1800, ri),
          dataCell(row[1], 2800, ri),
          dataCell(row[2], 1400, ri),
          dataCell(row[3], 2500, ri, true)
        ]
      }))
    ]
  }),
  blankLine()
];

/* ══════════════════════════════════════════════════════════════════════════
   SECTION 10 — CONCLUSION
══════════════════════════════════════════════════════════════════════════ */
const sec10 = [
  pageBreak(),
  h1("10. Conclusion"),
  body("This project successfully implements a compiler front-end for a subset of the Python programming language. The system reads a Python source file, performs lexical analysis to extract tokens and build a symbol table, performs syntax analysis using a formal context-free grammar, and runs a comprehensive suite of error detectors covering seven distinct categories of Python errors. All results are formatted as structured JSON and displayed in an interactive browser-based user interface with tabbed panels for errors, tokens, symbols, transformed statements, parse trees, and parsing tables. The project demonstrates a practical, working implementation of the core concepts taught in the Compiler Design course, including tokenization, symbol table management, stack-based bracket and indentation checking, recursive-descent parsing, and LR(1) parsing table construction."),
  body("Through this project, a deeper understanding was gained of how compilers process source code — from the initial character-by-character scanning in the lexer, through the hierarchical structure recognition in the parser, to the semantic analysis of names and types. The exercise of formally specifying the grammar using LR(1) and LALR(1) formalisms and constructing parsing tables by hand provided valuable insight into the theoretical foundations of parsing algorithms, particularly the role of lookahead symbols in resolving shift-reduce conflicts. Future extensions to this project could include intermediate code generation, basic type inference, support for additional Python constructs such as list comprehensions, decorators, and class inheritance, and integration with a code editor for real-time error highlighting as the user types.")
];

/* ══════════════════════════════════════════════════════════════════════════
   SECTION 11 — REFERENCES
══════════════════════════════════════════════════════════════════════════ */
const references = [
  "Alfred V. Aho, Monica S. Lam, Ravi Sethi, Jeffrey D. Ullman — Compilers: Principles, Techniques, and Tools (2nd Edition), Pearson Education, 2006.",
  "Kenneth C. Louden — Compiler Construction: Principles and Practice, PWS Publishing, 1997.",
  "Python Software Foundation — The Python Language Reference, https://docs.python.org/3/reference/",
  "Python Software Foundation — Python Grammar Specification, https://docs.python.org/3/reference/grammar.html",
  "Torben Ægidius Mogensen — Introduction to Compiler Design, Springer, 2011.",
  "GNU Project — GCC: The GNU Compiler Collection, https://gcc.gnu.org/",
  "Kernighan, B.W. and Ritchie, D.M. — The C Programming Language (2nd Edition), Prentice Hall, 1988."
];

const sec11 = [
  pageBreak(),
  h1("11. References"),
  ...references.map((t, i) => numberedItem(t, i + 1))
];

/* ══════════════════════════════════════════════════════════════════════════
   HEADER & FOOTER
══════════════════════════════════════════════════════════════════════════ */
const pageHeader = new Header({
  children: [
    new Paragraph({
      border: { bottom: { style: BorderStyle.SINGLE, size: 4, color: GRAY_TBL } },
      children: [
        new TextRun({ text: "[University Name]", font: FONT, size: 20 }),
        new TextRun({ text: "\t\t\t\tCompiler Design Lab", font: FONT, size: 20 })
      ]
    })
  ]
});

const pageFooter = new Footer({
  children: [
    new Paragraph({
      alignment: AlignmentType.CENTER,
      children: [
        new TextRun({ children: ["Page ", PageNumber.CURRENT], font: FONT, size: 20 }),
        new TextRun({ text: " of ", font: FONT, size: 20 }),
        new TextRun({ children: [PageNumber.TOTAL_PAGES], font: FONT, size: 20 })
      ]
    })
  ]
});

/* ══════════════════════════════════════════════════════════════════════════
   BUILD DOCUMENT
══════════════════════════════════════════════════════════════════════════ */
const doc = new Document({
  styles: {
    default: {
      document: {
        run: { font: FONT, size: 24 }
      }
    }
  },
  sections: [
    /* ── Cover page: no header/footer ── */
    {
      properties: {
        page: {
          size: { width: 11906, height: 16838 },
          margin: { top: 1440, bottom: 1440, left: 1800, right: 1440 }
        }
      },
      children: coverChildren
    },
    /* ── All content pages: with header + footer ── */
    {
      properties: {
        page: {
          size: { width: 11906, height: 16838 },
          margin: { top: 1440, bottom: 1440, left: 1800, right: 1440 }
        }
      },
      headers: { default: pageHeader },
      footers: { default: pageFooter },
      children: [
        ...tocChildren,
        ...sec1,
        ...sec2,
        ...sec3,
        ...sec4,
        ...sec5,
        ...sec6,
        ...sec7,
        ...sec8,
        ...sec9,
        ...sec10,
        ...sec11
      ]
    }
  ]
});

/* ── Write file ── */
Packer.toBuffer(doc).then(buf => {
  fs.writeFileSync("project_report.docx", buf);
  console.log("Project report generated: project_report.docx — Ready to submit.");
});
