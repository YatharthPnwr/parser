# GRAMMAR REFERENCE — Compiler Design Lab

Use these grammar rules for your paper-based Task 2.1 (a), (b), (c) submissions.

---

## Simplified Python Grammar (for LR analysis)

```
Program       → StatementList

StatementList → Statement
              | StatementList Statement

Statement     → AssignStmt
              | IfStmt
              | WhileStmt
              | ForStmt
              | FuncDef
              | ReturnStmt
              | ExprStmt
              | PassStmt

AssignStmt    → ID = Expr

IfStmt        → if Expr : Block
              | if Expr : Block else : Block

WhileStmt     → while Expr : Block

ForStmt       → for ID in Expr : Block

FuncDef       → def ID ( ParamList ) : Block

Block         → INDENT StatementList DEDENT

ParamList     → ε
              | ID
              | ParamList , ID

Expr          → Expr + Term
              | Expr - Term
              | Term

Term          → Term * Factor
              | Term / Factor
              | Factor

Factor        → ( Expr )
              | ID
              | INT
              | FLOAT
              | STR

ReturnStmt    → return Expr

ExprStmt      → Expr

PassStmt      → pass
```

---

## How to Derive LR(1) Items

For **LR(1)** parsing:

1. Augment the grammar: add `Program' → . Program, $`
2. For each rule `A → α . B β, a`, compute closure by finding all rules  
   `B → . γ` with lookahead `FIRST(βa)`.
3. Compute GOTO for each item set by advancing the dot past one symbol.
4. Build the collection of all canonical LR(1) item sets (states).
5. Fill the **Action** table:
   - If `[A → α ., a]` in state I: Action[I, a] = Reduce by A → α
   - If `[A → α . a β, b]` and GOTO[I, a] = J: Action[I, a] = Shift J
   - If `[Program' → Program ., $]`: Action[I, $] = Accept
6. Fill the **Goto** table for non-terminals: Goto[I, A] = J if GOTO(I, A) = J.

---

## How to Derive LALR(1) Items

**LALR(1)** merges LR(1) states that have the same **core** (items without lookaheads):

1. Build the full LR(1) item sets.
2. Identify all states with the same core — merge them into one LALR state  
   by taking the **union** of their lookahead sets.
3. If merging creates a **reduce-reduce conflict**, the grammar is not LALR(1).
4. Build Action/Goto tables from the merged states.

> For this grammar, there are no conflicts — it is unambiguous for the given subset.

---

## Parse Tree Example

For the transformed statement `if ID > INT : INDENT ID = ID + INT DEDENT`:

```
IfStmt
├── if
├── Expr
│   └── Term
│       └── Factor (ID)
│           > 
│           Factor (INT)
├── :
└── Block
    └── INDENT
        └── StatementList
            └── AssignStmt
                ├── ID
                ├── =
                └── Expr
                    ├── Expr → Term → Factor (ID)
                    ├── +
                    └── Term → Factor (INT)
        └── DEDENT
```

---

## Terminals Summary

| Terminal | Meaning                    |
|----------|----------------------------|
| ID       | Identifier (variable name) |
| INT      | Integer literal            |
| FLOAT    | Float literal              |
| STR      | String literal             |
| INDENT   | Increase in indentation    |
| DEDENT   | Decrease in indentation    |
| $        | End of input               |

---

*This grammar covers the core subset of Python needed for the lab.  
Full Python grammar is defined in the official Python language reference.*
