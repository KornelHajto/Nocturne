#!/usr/bin/env python3
"""Nocturne Board — Forgejo-integrated dashboard server
Runs on port 4545. Pulls live data from Forgejo API.
Agents use this API to report status.
"""

import json
import os
import time
from http.server import HTTPServer, SimpleHTTPRequestHandler
from urllib.parse import urlparse
import urllib.request

# ── Config ────────────────────────────────────────────────────
FORGEJO_URL = "http://localhost:3333"
FORGEJO_TOKEN = "4d8ccdf1cc9c3e4df12a00b4475f91eea2afde46"
REPO = "kornelhajto/nocturne"
DATA_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), ".board-data")

os.makedirs(DATA_DIR, exist_ok=True)

# ── Agent definitions ─────────────────────────────────────────
AGENTS = {
    "eva": {"name": "EVA", "role": "Orchestrator", "color": "#e94560", "icon": "🔴", "team": "lead"},
    "shade": {"name": "Shade", "role": "Coder #1", "color": "#3498db", "icon": "🔵", "team": "coder"},
    "phantom": {"name": "Phantom", "role": "Coder #2", "color": "#1abc9c", "icon": "🟢", "team": "coder"},
    "specter": {"name": "Specter", "role": "Coder #3", "color": "#f39c12", "icon": "🟡", "team": "coder"},
    "echo": {"name": "Echo", "role": "Reviewer", "color": "#9b59b6", "icon": "🟣", "team": "reviewer"},
    "wraith": {"name": "Wraith", "role": "Merger", "color": "#e74c3c", "icon": "🔴", "team": "merger"},
    "cipher": {"name": "Cipher", "role": "Security Scanner", "color": "#2ecc71", "icon": "🟢", "team": "security"},
}

# Clone URLs with credentials for each agent
CLONE_URLS = {
    "shade": "http://shade:nocturne-shade-2024@localhost:3333/kornelhajto/nocturne.git",
    "phantom": "http://phantom:nocturne-phantom-2024@localhost:3333/kornelhajto/nocturne.git",
    "specter": "http://specter:nocturne-specter-2024@localhost:3333/kornelhajto/nocturne.git",
    "echo": "http://echo:nocturne-echo-2024@localhost:3333/kornelhajto/nocturne.git",
    "wraith": "http://wraith:nocturne-wraith-2024@localhost:3333/kornelhajto/nocturne.git",
}

# Git identity for each agent
GIT_IDENTITIES = {
    "shade": {"name": "Shade", "email": "shade@nocturne.local"},
    "phantom": {"name": "Phantom", "email": "phantom@nocturne.local"},
    "specter": {"name": "Specter", "email": "specter@nocturne.local"},
    "echo": {"name": "Echo", "email": "echo@nocturne.local"},
    "wraith": {"name": "Wraith", "email": "wraith@nocturne.local"},
}

# Phase mapping (issue number -> phase)
PHASES = {
    1: [1, 2, 3, 4, 5, 11],
    2: [6, 8, 14, 16],
    3: [7, 9, 10, 12, 13],
    4: [15],
}

def issue_to_phase(num):
    for phase, issues in PHASES.items():
        if num in issues:
            return phase
    return 0

# ── Forgejo API ───────────────────────────────────────────────
def forgejo_get(path):
    """GET from Forgejo API."""
    url = f"{FORGEJO_URL}/api/v1{path}"
    req = urllib.request.Request(url, headers={
        "Authorization": f"token {FORGEJO_TOKEN}",
        "Accept": "application/json",
    })
    try:
        with urllib.request.urlopen(req, timeout=10) as resp:
            return json.loads(resp.read())
    except Exception as e:
        return {"error": str(e)}

def forgejo_post(path, data):
    """POST to Forgejo API."""
    url = f"{FORGEJO_URL}/api/v1{path}"
    body = json.dumps(data).encode()
    req = urllib.request.Request(url, data=body, method="POST", headers={
        "Authorization": f"token {FORGEJO_TOKEN}",
        "Content-Type": "application/json",
    })
    try:
        with urllib.request.urlopen(req, timeout=10) as resp:
            return json.loads(resp.read())
    except Exception as e:
        return {"error": str(e)}

def forgejo_patch(path, data):
    """PATCH to Forgejo API."""
    url = f"{FORGEJO_URL}/api/v1{path}"
    body = json.dumps(data).encode()
    req = urllib.request.Request(url, data=body, method="PATCH", headers={
        "Authorization": f"token {FORGEJO_TOKEN}",
        "Content-Type": "application/json",
    })
    try:
        with urllib.request.urlopen(req, timeout=10) as resp:
            return json.loads(resp.read())
    except Exception as e:
        return {"error": str(e)}

# ── Data loading ──────────────────────────────────────────────
def load_agent_data():
    """Load agent status from local file."""
    path = os.path.join(DATA_DIR, "agents.json")
    if os.path.exists(path):
        with open(path) as f:
            return json.load(f)
    # Initialize
    data = {name: {"status": "idle", "task": None, "heartbeat": None} for name in AGENTS}
    save_agent_data(data)
    return data

def save_agent_data(data):
    path = os.path.join(DATA_DIR, "agents.json")
    with open(path, "w") as f:
        json.dump(data, f, indent=2)

def load_activity():
    path = os.path.join(DATA_DIR, "activity.json")
    if os.path.exists(path):
        with open(path) as f:
            return json.load(f)
    return []

def save_activity(activity):
    path = os.path.join(DATA_DIR, "activity.json")
    with open(path, "w") as f:
        json.dump(activity[:200], f)

def add_activity(message, agent=None):
    activity = load_activity()
    activity.insert(0, {"time": time.time(), "message": message, "agent": agent})
    save_activity(activity)

# ── Build board data ──────────────────────────────────────────
def build_board():
    """Combine Forgejo data with agent status."""
    # Fetch from Forgejo
    issues = forgejo_get(f"/repos/{REPO}/issues?state=all&limit=50")
    pulls = forgejo_get(f"/repos/{REPO}/pulls?state=all&limit=50")
    runs = forgejo_get(f"/repos/{REPO}/actions/runs?limit=5")
    
    # Agent data
    agent_data = load_agent_data()
    
    # Build agent -> ticket mapping from task field
    agent_task_map = {}
    for name, info in agent_data.items():
        task = info.get("task", "")
        if task:
            # Extract ticket number from task like "#10 Fuzzing Harness"
            import re
            match = re.search(r'#(\d+)', task)
            if match:
                agent_task_map[int(match.group(1))] = name
    
    # Build agent response with team info
    agents_response = {}
    for name in AGENTS:
        identity = GIT_IDENTITIES.get(name, {})
        agents_response[name] = {
            **AGENTS[name],
            **agent_data.get(name, {}),
            "clone_url": CLONE_URLS.get(name),
            "git_name": identity.get("name"),
            "git_email": identity.get("email"),
        }
    
    # Process issues into tickets
    tickets = {}
    for issue in issues:
        num = issue.get("number", 0)
        if num < 1 or num > 16:
            continue
        # Find associated PR
        pr_info = None
        for pr in pulls:
            if pr.get("number") == num:
                pr_info = {"number": pr["number"], "merged": pr.get("merged", False), "state": pr["state"]}
                break
        
        state = issue.get("state", "open")
        merged = pr_info.get("merged", False) if pr_info else False
        has_pr = pr_info is not None
        
        # Check if an agent is actively working on this
        working_agent = agent_task_map.get(num)
        
        if merged or state == "closed":
            status = "done"
        elif state == "open" and has_pr:
            status = "review"  # Has PR, waiting for merge
        elif working_agent:
            status = "in-progress"  # Agent is working on it
        elif state == "open":
            status = "pending"  # Open issue, no PR yet = pending
        else:
            status = "pending"
        
        tickets[str(num)] = {
            "id": num,
            "title": issue.get("title", "").replace(f"[Phase {issue_to_phase(num)}] ", ""),
            "phase": issue_to_phase(num),
            "status": status,
            "agent": working_agent,
            "pr": pr_info,
            "labels": [l.get("name") for l in issue.get("labels", [])],
        }
    
    # Process CI runs
    ci_runs = []
    for run in (runs if isinstance(runs, list) else []):
        ci_runs.append({
            "id": run.get("id"),
            "title": run.get("title", "")[:50],
            "status": run.get("status"),
            "sha": run.get("commit_sha", "")[:8],
        })
    
    # Agent data
    agent_data = load_agent_data()
    
    # Activity
    activity = load_activity()[:20]
    
    return {
        "tickets": tickets,
        "agents": agents_response,
        "ci_runs": ci_runs,
        "activity": activity,
        "stats": {
            "total": len(tickets),
            "done": sum(1 for t in tickets.values() if t["status"] == "done"),
            "in_progress": sum(1 for t in tickets.values() if t["status"] == "in-progress"),
            "review": sum(1 for t in tickets.values() if t["status"] == "review"),
            "pending": sum(1 for t in tickets.values() if t["status"] == "pending"),
        },
        "updated_at": time.time(),
    }

# ── HTTP Handler ──────────────────────────────────────────────
class BoardHandler(SimpleHTTPRequestHandler):
    def do_GET(self):
        path = urlparse(self.path).path
        
        if path in ("/", "/dashboard"):
            self.serve_file("dashboard.html", "text/html")
        elif path == "/api/board":
            self.json_response(build_board())
        elif path == "/api/agents":
            data = load_agent_data()
            self.json_response({name: {**AGENTS[name], **data.get(name, {})} for name in AGENTS})
        elif path == "/api/tickets":
            board = build_board()
            self.json_response(board["tickets"])
        elif path == "/api/ci":
            board = build_board()
            self.json_response(board["ci_runs"])
        elif path == "/api/activity":
            self.json_response(load_activity()[:50])
        elif path.startswith("/api/agent/setup/"):
            name = path.split("/")[-1]
            self.json_response(self.get_agent_setup(name))
        else:
            self.send_error(404)

    def do_POST(self):
        path = urlparse(self.path).path
        body = self.read_body()
        
        if path == "/api/agent/status":
            name = body.get("agent")
            agent_data = load_agent_data()
            if name not in agent_data:
                agent_data[name] = {"status": "idle", "task": None, "heartbeat": None}
            agent_data[name]["status"] = body.get("status", "idle")
            agent_data[name]["task"] = body.get("task")
            agent_data[name]["heartbeat"] = time.time()
            save_agent_data(agent_data)
            add_activity(f"{name} → {body.get('status')}" + (f" ({body.get('task')})" if body.get("task") else ""), name)
            self.json_response({"ok": True})
        elif path == "/api/agent/heartbeat":
            name = body.get("agent")
            agent_data = load_agent_data()
            if name in agent_data:
                agent_data[name]["heartbeat"] = time.time()
                save_agent_data(agent_data)
            self.json_response({"ok": True})
        elif path == "/api/activity":
            add_activity(body.get("message", ""), body.get("agent"))
            self.json_response({"ok": True})
        else:
            self.send_error(404)

    def do_OPTIONS(self):
        self.send_response(200)
        self.send_header("Access-Control-Allow-Origin", "*")
        self.send_header("Access-Control-Allow-Methods", "GET, POST, PUT, OPTIONS")
        self.send_header("Access-Control-Allow-Headers", "Content-Type")
        self.end_headers()

    # ── Helpers ───────────────────────────────────────────────
    def read_body(self):
        length = int(self.headers.get("Content-Length", 0))
        return json.loads(self.rfile.read(length)) if length > 0 else {}

    def json_response(self, data, status=200):
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Access-Control-Allow-Origin", "*")
        self.end_headers()
        self.wfile.write(json.dumps(data).encode())

    def serve_file(self, filename, content_type):
        filepath = os.path.join(os.path.dirname(os.path.abspath(__file__)), filename)
        try:
            with open(filepath) as f:
                content = f.read()
            self.send_response(200)
            self.send_header("Content-Type", content_type)
            self.end_headers()
            self.wfile.write(content.encode())
        except FileNotFoundError:
            self.send_error(404)

    def log_message(self, format, *args):
        pass

    def get_agent_setup(self, name):
        """Get setup instructions for an agent."""
        clone_url = CLONE_URLS.get(name)
        identity = GIT_IDENTITIES.get(name, {})
        agent_info = AGENTS.get(name, {})
        
        if not clone_url:
            return {"error": "Unknown agent"}
        
        return {
            "agent": name,
            "role": agent_info.get("role"),
            "clone_command": f"git clone {clone_url} /tmp/nocturne-{name}",
            "setup_commands": [
                f"cd /tmp/nocturne-{name}",
                f'git config user.name "{identity["name"]}"',
                f'git config user.email "{identity["email"]}"',
            ],
            "push_command": f"git push origin YOUR_BRANCH",
            "note": "Commits will show as YOUR name on Forgejo",
        }

if __name__ == "__main__":
    server = HTTPServer(("0.0.0.0", 4545), BoardHandler)
    print("🌙 Nocturne Board — http://localhost:4545/dashboard")
    print("   API: http://localhost:4545/api/board")
    server.serve_forever()
