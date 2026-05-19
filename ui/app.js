/* app.js — Frontend logic for the Python Syntax Analyzer UI */

const API_URL = "http://localhost:8080/analyze";

/* ── Tab switching ─────────────────────────────────────────────────────── */

/**
 * switchTab — hide all panels, show the selected one,
 * and update the active styling on the tab buttons.
 */
function switchTab(tabName) {
  const panels = ["errors", "tokens", "symbols", "transformed"];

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
 * Original: raw source line. Transformed: identifiers replaced with type labels.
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

/**
 * renderResults — called after a successful API response.
 * Updates all four panels and the stats bar.
 */
function renderResults(data) {
  renderErrors(data.errors || []);
  renderTokenTable(data.tokens || []);
  renderSymbolTable(data.symbol_table || []);
  renderTransformed(data.transformed_statements || []);

  /* Update stats bar */
  document.getElementById("stat-errors").textContent =
    `${data.error_count || 0} error(s) found`;
  document.getElementById("stat-tokens").textContent =
    `${(data.tokens || []).length} tokens`;
  document.getElementById("stat-symbols").textContent =
    `${(data.symbol_table || []).length} symbols`;

  document.getElementById("stats-bar").classList.remove("hidden");

  /* Switch to errors tab to show the most important info first */
  switchTab("errors");
}

/* ── Main analysis function ─────────────────────────────────────────────── */

/**
 * analyzeCode — POST the code from the textarea to the bridge server,
 * then render the results.
 */
async function analyzeCode() {
  const code = document.getElementById("code-input").value;

  if (!code.trim()) {
    alert("Please paste some Python code first.");
    return;
  }

  /* Show spinner, disable button */
  document.getElementById("spinner").classList.remove("hidden");
  document.getElementById("analyze-btn").disabled = true;

  try {
    const response = await fetch(API_URL, {
      method:  "POST",
      headers: { "Content-Type": "text/plain" },
      body:    code
    });

    if (!response.ok) {
      throw new Error(`Server error: ${response.status}`);
    }

    const data = await response.json();
    renderResults(data);

  } catch (err) {
    /* Show error in the errors panel */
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
    /* Always hide spinner and re-enable button */
    document.getElementById("spinner").classList.add("hidden");
    document.getElementById("analyze-btn").disabled = false;
  }
}

/* ── Utility ──────────────────────────────────────────────────────────── */

/**
 * escapeHtml — prevent XSS by escaping special HTML characters.
 */
function escapeHtml(text) {
  return String(text)
    .replace(/&/g,  "&amp;")
    .replace(/</g,  "&lt;")
    .replace(/>/g,  "&gt;")
    .replace(/"/g,  "&quot;")
    .replace(/'/g,  "&#39;");
}

/* ── Event Listeners ─────────────────────────────────────────────────── */

/* Ctrl+Enter in the textarea triggers analysis */
document.getElementById("code-input").addEventListener("keydown", function(e) {
  if (e.key === "Enter" && e.ctrlKey) {
    e.preventDefault();
    analyzeCode();
  }
});
