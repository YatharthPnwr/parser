/* app.js — Frontend logic for the Python Syntax Analyzer UI */

const API_URL = "http://localhost:8080/analyze";

/* ── Tab switching ─────────────────────────────────────────────────────── */

/**
 * switchTab — hide all panels, show the selected one,
 * and update the active styling on the tab buttons.
 */
function switchTab(tabName) {
  const panels = ["errors", "tokens", "symbols", "transformed",
                  "parsetrees", "parsingtables"];

  panels.forEach(name => {
    const panel = document.getElementById("panel-" + name);
    const btn   = document.getElementById("tab-btn-" + name);
    if (name === tabName) {
      panel.classList.add("active");
      btn.classList.add("active");
    } else {
      panel.classList.remove("active");
      btn.classList.remove("active");
    }
  });
}

/* ── Render functions ──────────────────────────────────────────────────── */

/**
 * renderErrors — build error cards in the errors panel.
 * Shows a green success message if no errors were found.
 */
function renderErrors(errors) {
  const panel = document.getElementById("panel-errors");
  panel.innerHTML = "";

  if (!errors || errors.length === 0) {
    panel.innerHTML = '<p class="no-errors">No errors found! Your code looks clean.</p>';
    return;
  }

  errors.forEach(err => {
    const safeType = (err.error_type || "Unknown").replace(/[^a-zA-Z]/g, "");

    const card = document.createElement("div");
    card.className = `error-card error-${safeType}`;

    card.innerHTML = `
      <div class="error-card-header">
        <span class="badge badge-${safeType}">${escapeHtml(err.error_type || "Error")}</span>
        <span class="subtype">${escapeHtml(err.error_subtype || "")}</span>
        <span class="location">Line ${err.line}, Col ${err.col}</span>
      </div>
      <p class="statement"><code>${escapeHtml(err.statement || "")}</code></p>
      <p class="suggestion">${escapeHtml(err.suggestion || "")}</p>
    `;

    panel.appendChild(card);
  });
}

/**
 * renderTokenTable — build an HTML table showing all tokens.
 * Columns: Line | Col | Token | Type
 */
function renderTokenTable(tokens) {
  const panel = document.getElementById("panel-tokens");
  panel.innerHTML = "";

  if (!tokens || tokens.length === 0) {
    panel.innerHTML = '<p class="placeholder-text">No tokens found.</p>';
    return;
  }

  const table = document.createElement("table");
  table.className = "data-table";

  table.innerHTML = `
    <thead>
      <tr>
        <th>Line</th>
        <th>Col</th>
        <th>Token</th>
        <th>Type</th>
      </tr>
    </thead>
  `;

  const tbody = document.createElement("tbody");

  tokens.forEach(tok => {
    const typeSafe = (tok.type || "UNKNOWN").replace(/[^a-zA-Z]/g, "");
    const tr = document.createElement("tr");
    tr.innerHTML = `
      <td>${tok.line}</td>
      <td>${tok.col}</td>
      <td>${escapeHtml(tok.lexeme || "")}</td>
      <td><span class="type-badge type-${typeSafe}">${escapeHtml(tok.type || "")}</span></td>
    `;
    tbody.appendChild(tr);
  });

  table.appendChild(tbody);
  panel.appendChild(table);
}

/**
 * renderSymbolTable — build an HTML table for all symbols.
 * Columns: Name | Kind | Defined at | Used at
 */
function renderSymbolTable(symbols) {
  const panel = document.getElementById("panel-symbols");
  panel.innerHTML = "";

  if (!symbols || symbols.length === 0) {
    panel.innerHTML = '<p class="placeholder-text">No symbols found.</p>';
    return;
  }

  const table = document.createElement("table");
  table.className = "data-table";

  table.innerHTML = `
    <thead>
      <tr>
        <th>Name</th>
        <th>Kind</th>
        <th>Defined At</th>
        <th>Used At</th>
      </tr>
    </thead>
  `;

  const tbody = document.createElement("tbody");

  symbols.forEach(sym => {
    const tr = document.createElement("tr");
    tr.innerHTML = `
      <td>${escapeHtml(sym.name || "")}</td>
      <td>${escapeHtml(sym.kind || "")}</td>
      <td>${sym.defined_line}</td>
      <td>${sym.used_line}</td>
    `;
    tbody.appendChild(tr);
  });

  table.appendChild(tbody);
  panel.appendChild(table);
}

/**
 * renderTransformed — two-column table showing original vs transformed statements.
 */
function renderTransformed(statements) {
  const panel = document.getElementById("panel-transformed");
  panel.innerHTML = "";

  if (!statements || statements.length === 0) {
    panel.innerHTML = '<p class="placeholder-text">No transformed statements.</p>';
    return;
  }

  const table = document.createElement("table");
  table.className = "data-table";

  table.innerHTML = `
    <thead>
      <tr>
        <th>Line</th>
        <th>Original</th>
        <th>Transformed</th>
      </tr>
    </thead>
  `;

  const tbody = document.createElement("tbody");

  statements.forEach(stmt => {
    const tr = document.createElement("tr");
    tr.innerHTML = `
      <td>${stmt.line}</td>
      <td class="transformed-original"><code>${escapeHtml(stmt.original || "")}</code></td>
      <td class="transformed-transformed"><code>${escapeHtml(stmt.transformed || "")}</code></td>
    `;
    tbody.appendChild(tr);
  });

  table.appendChild(tbody);
  panel.appendChild(table);
}

/* ── Parse Trees (collapsible list) ───────────────────────────────────── */

/**
 * buildTreeHtml — recursively build a nested <ul>/<li> parse tree.
 */
function buildTreeHtml(node) {
  if (!node) return '';

  const isLeaf = node.lexeme !== undefined && node.lexeme !== '';
  const label  = isLeaf
    ? `<span class="tree-terminal">${escapeHtml(node.symbol)}: <em>${escapeHtml(node.lexeme)}</em></span>`
    : `<span class="tree-nonterminal">&lt;${escapeHtml(node.symbol)}&gt;</span>`;

  if (!node.children || node.children.length === 0) {
    return `<li>${label}</li>`;
  }

  let childHtml = '';
  for (const child of node.children) {
    childHtml += buildTreeHtml(child);
  }
  return `<li>${label}<ul>${childHtml}</ul></li>`;
}

/**
 * renderParseTrees — one collapsible card per transformed statement.
 */
function renderParseTrees(trees) {
  const panel = document.getElementById('panel-parsetrees');
  panel.innerHTML = '';

  if (!trees || trees.length === 0) {
    panel.innerHTML = '<p class="placeholder-text">No parse trees available.</p>';
    return;
  }

  trees.forEach((entry, idx) => {
    const card = document.createElement('div');
    card.className = 'tree-card';

    const header = document.createElement('div');
    header.className = 'tree-card-header';
    header.innerHTML = `
      <span class="tree-line-badge">Line ${entry.line}</span>
      <code class="tree-original">${escapeHtml(entry.original || '')}</code>
      <span class="tree-toggle">&#9660;</span>
    `;

    const body = document.createElement('div');
    body.className = 'tree-card-body';

    if (entry.tree) {
      const ul = document.createElement('ul');
      ul.className = 'parse-tree-root';
      ul.innerHTML = buildTreeHtml(entry.tree);
      body.appendChild(ul);
    } else {
      body.innerHTML = '<p class="placeholder-text">No tree for this statement.</p>';
    }

    /* Toggle expand/collapse on click */
    header.addEventListener('click', () => {
      const open = body.style.display !== 'none';
      body.style.display = open ? 'none' : 'block';
      header.querySelector('.tree-toggle').innerHTML = open ? '&#9654;' : '&#9660;';
    });

    /* First card open, rest collapsed */
    if (idx > 0) {
      body.style.display = 'none';
      header.querySelector('.tree-toggle').innerHTML = '&#9654;';
    }

    card.appendChild(header);
    card.appendChild(body);
    panel.appendChild(card);
  });
}

/* ── Parsing Tables ────────────────────────────────────────────────────── */

/**
 * renderParsingTables — show LR(1)/LALR(1) grammar productions,
 * ACTION table, and GOTO table.
 */
function renderParsingTables(tables) {
  const panel = document.getElementById('panel-parsingtables');
  panel.innerHTML = '';

  if (!tables) {
    panel.innerHTML = '<p class="placeholder-text">No parsing tables available.</p>';
    return;
  }

  /* Productions */
  const prodSec = document.createElement('div');
  prodSec.innerHTML = '<h3 class="table-section-title">Grammar Productions</h3>';
  const prodList = document.createElement('ol');
  prodList.className = 'productions-list';
  prodList.start = '0';
  (tables.productions || []).forEach(p => {
    const li = document.createElement('li');
    li.textContent = p.rule;
    prodList.appendChild(li);
  });
  prodSec.appendChild(prodList);
  panel.appendChild(prodSec);

  const note = document.createElement('p');
  note.className = 'table-note';
  note.textContent = tables.note || '';
  panel.appendChild(note);

  /* ACTION table */
  panel.appendChild(buildDataTable(
    'LR(1) ACTION Table',
    tables.action_headers || [],
    tables.action_rows    || [],
    cellClass_action
  ));

  /* GOTO table */
  panel.appendChild(buildDataTable(
    'LR(1) / LALR(1) GOTO Table',
    tables.goto_headers || [],
    tables.goto_rows    || [],
    () => ''
  ));

  const lalrNote = document.createElement('p');
  lalrNote.className = 'table-note';
  lalrNote.innerHTML = '<strong>LALR(1):</strong> Identical to LR(1) for this grammar — no states share the same core, so no merging is needed.';
  panel.appendChild(lalrNote);
}

function cellClass_action(val) {
  if (!val) return 'tbl-error';
  if (val === 'acc') return 'tbl-accept';
  if (val[0] === 's') return 'tbl-shift';
  if (val[0] === 'r') return 'tbl-reduce';
  return '';
}

function buildDataTable(title, headers, rows, cellClassFn) {
  const section = document.createElement('div');
  section.innerHTML = `<h3 class="table-section-title">${escapeHtml(title)}</h3>`;

  const wrapper = document.createElement('div');
  wrapper.className = 'table-scroll';

  const table = document.createElement('table');
  table.className = 'data-table parsing-table';

  const thead = document.createElement('thead');
  const hrow  = document.createElement('tr');
  headers.forEach(h => {
    const th = document.createElement('th');
    th.textContent = h;
    hrow.appendChild(th);
  });
  thead.appendChild(hrow);
  table.appendChild(thead);

  const tbody = document.createElement('tbody');
  rows.forEach(row => {
    const tr = document.createElement('tr');
    row.forEach((cell, ci) => {
      const td = document.createElement('td');
      td.textContent = cell;
      if (ci > 0) td.className = cellClassFn(cell);
      tr.appendChild(td);
    });
    tbody.appendChild(tr);
  });
  table.appendChild(tbody);

  wrapper.appendChild(table);
  section.appendChild(wrapper);
  return section;
}

/* ── Main analysis function ─────────────────────────────────────────────── */

/**
 * renderResults — called after a successful API response.
 */
function renderResults(data) {
  renderErrors(data.errors || []);
  renderTokenTable(data.tokens || []);
  renderSymbolTable(data.symbol_table || []);
  renderTransformed(data.transformed_statements || []);
  renderParseTrees(data.parse_trees || []);
  renderParsingTables(data.parsing_tables || null);

  document.getElementById("stat-errors").textContent =
    `${data.error_count || 0} error(s) found`;
  document.getElementById("stat-tokens").textContent =
    `${(data.tokens || []).length} tokens`;
  document.getElementById("stat-symbols").textContent =
    `${(data.symbol_table || []).length} symbols`;

  document.getElementById("stats-bar").classList.remove("hidden");
  switchTab("errors");
}

/**
 * analyzeCode — POST code to bridge, render results.
 */
async function analyzeCode() {
  const code = document.getElementById("code-input").value;

  if (!code.trim()) {
    alert("Please paste some Python code first.");
    return;
  }

  document.getElementById("spinner").classList.remove("hidden");
  document.getElementById("analyze-btn").disabled = true;

  try {
    const response = await fetch(API_URL, {
      method:  "POST",
      headers: { "Content-Type": "text/plain" },
      body:    code
    });

    if (!response.ok) throw new Error(`Server error: ${response.status}`);

    const data = await response.json();
    renderResults(data);

  } catch (err) {
    document.getElementById("panel-errors").innerHTML = `
      <div class="error-card error-SyntaxError">
        <div class="error-card-header">
          <span class="badge badge-SyntaxError">Connection Error</span>
        </div>
        <p class="statement"><code>${escapeHtml(err.message)}</code></p>
        <p class="suggestion">Make sure bridge.py is running: python3 bridge.py</p>
      </div>
    `;
    switchTab("errors");
  } finally {
    document.getElementById("spinner").classList.add("hidden");
    document.getElementById("analyze-btn").disabled = false;
  }
}

/* ── Utility ──────────────────────────────────────────────────────────── */

function escapeHtml(text) {
  return String(text)
    .replace(/&/g,  "&amp;")
    .replace(/</g,  "&lt;")
    .replace(/>/g,  "&gt;")
    .replace(/"/g,  "&quot;")
    .replace(/'/g,  "&#39;");
}

/* ── Event Listeners ─────────────────────────────────────────────────── */

document.getElementById("code-input").addEventListener("keydown", function(e) {
  if (e.key === "Enter" && e.ctrlKey) {
    e.preventDefault();
    analyzeCode();
  }
});
