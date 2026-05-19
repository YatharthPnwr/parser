"""
bridge.py — Python HTTP bridge for the Python Syntax Analyzer.

What it does:
  1. Compiles the C project using 'make'.
  2. Starts an HTTP server on localhost:8080.
  3. Serves the UI files from the ui/ folder.
  4. On GET /analyze?file=<path>  — runs the compiler on that file, returns JSON.
  5. On POST /analyze (body = Python code) — writes code to a temp file,
     runs compiler, returns JSON.

Only uses Python standard library: subprocess, json, http.server,
urllib.parse, os, tempfile.
"""

import subprocess
import json
import os
import sys
import tempfile
from http.server import BaseHTTPRequestHandler, HTTPServer
from urllib.parse import urlparse, parse_qs

# Path to this script's directory (where the C project lives)
BASE_DIR = os.path.dirname(os.path.abspath(__file__))
COMPILER  = os.path.join(BASE_DIR, "compiler")
UI_DIR    = os.path.join(BASE_DIR, "ui")

# ── Step 1: Compile the C project ──────────────────────────────────────────────
def compile_c_project():
    """Run 'make' to compile the C compiler binary."""
    print("[Bridge] Compiling C project...")
    result = subprocess.run(
        ["make"],
        cwd=BASE_DIR,
        capture_output=True,
        text=True
    )
    if result.returncode != 0:
        print("[Bridge] Compilation FAILED:")
        print(result.stderr)
        sys.exit(1)
    print("[Bridge] Compilation successful.")


# ── Step 2: Run the compiler on a Python file ──────────────────────────────────
def run_compiler(filepath):
    """
    Execute ./compiler <filepath> and capture its JSON output from stdout.
    Returns a dict (parsed JSON) or an error dict if something goes wrong.
    """
    result = subprocess.run(
        [COMPILER, filepath],
        capture_output=True,
        text=True,
        cwd=BASE_DIR
    )
    # The compiler prints diagnostic lines to stdout before the JSON.
    # We find the JSON by looking for the first '{'.
    stdout = result.stdout
    json_start = stdout.find('{')
    if json_start == -1:
        return {
            "error": "Compiler produced no JSON output",
            "stderr": result.stderr,
            "stdout": stdout,
            "error_count": 0,
            "tokens": [],
            "symbol_table": [],
            "transformed_statements": [],
            "errors": [],
            "total_lines": 0
        }
    try:
        data = json.loads(stdout[json_start:])
        return data
    except json.JSONDecodeError as e:
        return {
            "error": f"JSON parse error: {e}",
            "raw": stdout[json_start:json_start + 500],
            "error_count": 0,
            "tokens": [],
            "symbol_table": [],
            "transformed_statements": [],
            "errors": [],
            "total_lines": 0
        }


# ── HTTP Request Handler ────────────────────────────────────────────────────────
class AnalyzerHandler(BaseHTTPRequestHandler):

    def log_message(self, format, *args):
        """Override to print cleaner logs."""
        print(f"[{self.address_string()}] {format % args}")

    def send_cors_headers(self):
        """Add CORS headers so the browser can call the API freely."""
        self.send_header("Access-Control-Allow-Origin",  "*")
        self.send_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS")
        self.send_header("Access-Control-Allow-Headers", "Content-Type")

    def do_OPTIONS(self):
        """Handle preflight CORS requests."""
        self.send_response(200)
        self.send_cors_headers()
        self.end_headers()

    def do_GET(self):
        parsed = urlparse(self.path)
        path   = parsed.path
        query  = parse_qs(parsed.query)

        # ── GET /analyze?file=<path> ──────────────────────────────────────────
        if path == "/analyze":
            filepath = query.get("file", ["input.py"])[0]
            # Resolve relative to BASE_DIR for safety
            if not os.path.isabs(filepath):
                filepath = os.path.join(BASE_DIR, filepath)

            if not os.path.exists(filepath):
                self.send_response(404)
                self.send_cors_headers()
                self.send_header("Content-Type", "application/json")
                self.end_headers()
                self.wfile.write(json.dumps({"error": "File not found"}).encode())
                return

            data = run_compiler(filepath)
            body = json.dumps(data, indent=2).encode("utf-8")

            self.send_response(200)
            self.send_cors_headers()
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return

        # ── Serve static UI files ─────────────────────────────────────────────
        # Map URL paths to files in ui/
        file_map = {
            "/":          os.path.join(UI_DIR, "index.html"),
            "/index.html": os.path.join(UI_DIR, "index.html"),
            "/style.css": os.path.join(UI_DIR, "style.css"),
            "/app.js":    os.path.join(UI_DIR, "app.js"),
        }
        content_types = {
            ".html": "text/html",
            ".css":  "text/css",
            ".js":   "application/javascript",
        }

        if path in file_map:
            filepath = file_map[path]
            if not os.path.exists(filepath):
                self.send_response(404)
                self.end_headers()
                return
            ext  = os.path.splitext(filepath)[1]
            mime = content_types.get(ext, "text/plain")

            with open(filepath, "rb") as f:
                content = f.read()

            self.send_response(200)
            self.send_cors_headers()
            self.send_header("Content-Type", mime)
            self.send_header("Content-Length", str(len(content)))
            self.end_headers()
            self.wfile.write(content)
        else:
            self.send_response(404)
            self.end_headers()
            self.wfile.write(b"Not found")

    def do_POST(self):
        parsed = urlparse(self.path)
        path   = parsed.path

        # ── POST /analyze (body = Python source code) ─────────────────────────
        if path == "/analyze":
            length      = int(self.headers.get("Content-Length", 0))
            python_code = self.rfile.read(length).decode("utf-8", errors="replace")

            # Write code to a temporary file, then run the compiler on it
            with tempfile.NamedTemporaryFile(
                    mode="w", suffix=".py",
                    dir=BASE_DIR, delete=False) as tmp:
                tmp.write(python_code)
                tmp_path = tmp.name

            try:
                data = run_compiler(tmp_path)
            finally:
                os.unlink(tmp_path)  # always clean up the temp file

            body = json.dumps(data, indent=2).encode("utf-8")

            self.send_response(200)
            self.send_cors_headers()
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
        else:
            self.send_response(404)
            self.end_headers()

# ── Entry Point ─────────────────────────────────────────────────────────────────
if __name__ == "__main__":
    compile_c_project()

    host = "localhost"
    port = 8080
    server = HTTPServer((host, port), AnalyzerHandler)
    print(f"Server running at http://{host}:{port} — Open this in your browser")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\n[Bridge] Server stopped.")
