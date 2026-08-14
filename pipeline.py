#!/usr/bin/env python3
"""Nocturne Pipeline — Fully Automated with Real Agent Launches

FLOW:
  Open issue → Coder implements → Creates PR
  PR opened → Echo reviews → Wraith merges → DONE
"""

import json
import os
import time
import subprocess
import urllib.request
import threading

# ── Config ────────────────────────────────────────────────────
FORGEJO_URL = "http://localhost:3000"
FORGEJO_TOKEN = "4d8ccdf1cc9c3e4df12a00b4475f91eea2afde46"
REPO = "kornelhajto/nocturne"
BOARD_API = "http://localhost:4545"
HERMES_DIR = os.path.expanduser("~/.hermes")
POLL_INTERVAL = 30
STATE_FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), ".pipeline-state.json")

# ── Coders ────────────────────────────────────────────────────
CODERS = ["shade", "phantom", "specter"]
CODER_CREDENTIALS = {
    "shade": {"clone": "http://shade:nocturne-shade-2024@localhost:3000/kornelhajto/nocturne.git", "name": "Shade", "email": "shade@nocturne.local"},
    "phantom": {"clone": "http://phantom:nocturne-phantom-2024@localhost:3000/kornelhajto/nocturne.git", "name": "Phantom", "email": "phantom@nocturne.local"},
    "specter": {"clone": "http://specter:nocturne-specter-2024@localhost:3000/kornelhajto/nocturne.git", "name": "Specter", "email": "specter@nocturne.local"},
}

# ── Forgejo API ───────────────────────────────────────────────
def api_get(path):
    url = f"{FORGEJO_URL}/api/v1{path}"
    req = urllib.request.Request(url, headers={"Authorization": f"token {FORGEJO_TOKEN}"})
    try:
        with urllib.request.urlopen(req, timeout=10) as resp:
            return json.loads(resp.read())
    except:
        return []

def api_post(path, data):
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

def api_patch(path, data):
    url = f"{FORGEJO_URL}/api/v1{path}"
    body = json.dumps(data).encode()
    req = urllib.request.Request(url, data=body, method="PATCH", headers={
        "Authorization": f"token {FORGEJO_TOKEN}",
        "Content-Type": "application/json",
    })
    try:
        with urllib.request.urlopen(req, timeout=10) as resp:
            return json.loads(resp.read())
    except:
        return {}

def board_post(endpoint, data):
    try:
        req = urllib.request.Request(
            f"{BOARD_API}{endpoint}",
            data=json.dumps(data).encode(),
            method="POST",
            headers={"Content-Type": "application/json"}
        )
        urllib.request.urlopen(req, timeout=5)
    except:
        pass

# ── State ─────────────────────────────────────────────────────
def load_state():
    if os.path.exists(STATE_FILE):
        with open(STATE_FILE) as f:
            return json.load(f)
    return {"assigned": {}, "reviewing": {}, "merging": {}, "done": {}}

def save_state(state):
    with open(STATE_FILE, "w") as f:
        json.dump(state, f, indent=2)

# ── Agent Launchers ───────────────────────────────────────────
def launch_agent_async(prompt, agent_name):
    """Launch an agent in background using hermes chat."""
    def run():
        try:
            # Launch via hermes chat
            result = subprocess.run(
                ["hermes", "chat", "-q", prompt, "--yolo"],
                capture_output=True,
                text=True,
                timeout=600  # 10 min timeout
            )
            print(f"  ✅ {agent_name} completed: {result.stdout[:200]}")
        except Exception as e:
            print(f"  ❌ {agent_name} failed: {e}")
    
    thread = threading.Thread(target=run, daemon=True)
    thread.start()
    return thread

def get_next_coder(state):
    """Get next available coder."""
    busy = set()
    for issue_num, coder in state.get("assigned", {}).items():
        if issue_num not in state.get("done", {}):
            busy.add(coder)
    for coder in CODERS:
        if coder not in busy:
            return coder
    return None

# ── Main Loop ─────────────────────────────────────────────────
def run_pipeline():
    print("🌙 Nocturne Pipeline — Fully Automated with Real Agents")
    print("   Issues → Coders → PRs → Reviewer → Merger → DONE")
    print(f"   Polling every {POLL_INTERVAL}s\n")
    
    state = load_state()
    
    while True:
        try:
            # ── Step 1: Open issues → assign coders ──
            issues = api_get(f"/repos/{REPO}/issues?state=open&limit=20")
            if isinstance(issues, list):
                for issue in issues:
                    issue_num = issue["number"]
                    issue_title = issue["title"]
                    
                    if issue_num in state.get("assigned", {}) or issue_num in state.get("done", {}):
                        continue
                    
                    # Check if PR exists
                    prs = api_get(f"/repos/{REPO}/pulls?state=open")
                    pr_exists = any(f"#{issue_num}" in p.get("body", "") for p in (prs if isinstance(prs, list) else []))
                    if pr_exists:
                        continue
                    
                    coder = get_next_coder(state)
                    if coder:
                        print(f"📋 Open issue #{issue_num}: {issue_title[:50]}")
                        state.setdefault("assigned", {})[issue_num] = coder
                        save_state(state)
                        
                        creds = CODER_CREDENTIALS[coder]
                        branch = f"issue-{issue_num}"
                        
                        prompt = f"""You are {creds['name']}, a coder agent for Nocturne.

Implement Issue #{issue_num}: {issue_title}

1. Clone: git clone {creds['clone']} /tmp/nocturne-{coder}
2. cd /tmp/nocturne-{coder}
3. git config user.name "{creds['name']}"
4. git config user.email "{creds['email']}"
5. git checkout -b {branch}
6. Read: cat tickets/$(printf '%03d' {issue_num})-*.md
7. Implement feature (YOUR files only)
8. Build: cmake -B build && cmake --build build
9. git add YOUR_FILES && git commit -m "feat: {issue_title} (#{issue_num})"
10. git push origin {branch}
11. Create PR via API
12. Close issue via API"""
                        
                        print(f"  🔵 Launching {creds['name']} for #{issue_num}...")
                        launch_agent_async(prompt, coder)
            
            # ── Step 2: Open PRs → trigger reviewer ──
            prs = api_get(f"/repos/{REPO}/pulls?state=open")
            if isinstance(prs, list):
                for pr in prs:
                    pr_num = pr["number"]
                    pr_title = pr["title"]
                    
                    if pr_num in state.get("reviewing", {}) or pr_num in state.get("done", {}):
                        continue
                    
                    # Check for LGTM — only merge if approved
                    comments = api_get(f"/repos/{REPO}/issues/{pr_num}/comments")
                    has_lgtm = False
                    has_changes_requested = False
                    if isinstance(comments, list):
                        for c in comments:
                            body = c.get("body", "").lower()
                            if "lgtm" in body:
                                has_lgtm = True
                            if "changes requested" in body or "❌" in body or "request changes" in body:
                                has_changes_requested = True
                    
                    if has_lgtm and not has_changes_requested:
                        # Approved — trigger merger
                        if pr_num not in state.get("merging", {}):
                            print(f"📋 PR #{pr_num} APPROVED — triggering merger")
                            state.setdefault("merging", {})[pr_num] = time.time()
                            save_state(state)
                            
                            # Merge
                            result = api_post(f"/repos/{REPO}/pulls/{pr_num}/merge", {"Do": "merge"})
                            if "error" not in str(result):
                                print(f"  ✅ Merged PR #{pr_num}!")
                                api_patch(f"/repos/{REPO}/issues/{pr_num}", {"state": "closed"})
                                board_post("/api/activity", {"message": f"Wraith merged PR #{pr_num}", "agent": "wraith"})
                            else:
                                print(f"  ⚠️ Merge failed: {result}")
                            
                            state.get("merging", {}).pop(pr_num, None)
                            state.setdefault("done", {})[pr_num] = time.time()
                            save_state(state)
                    elif has_changes_requested:
                        # Changes requested — do NOT merge, notify coder
                        if pr_num not in state.get("done", {}):
                            print(f"📋 PR #{pr_num} — Changes requested, NOT merging")
                            board_post("/api/activity", {"message": f"PR #{pr_num}: Changes requested by Echo, waiting for fixes", "agent": "echo"})
                            state.setdefault("done", {})[pr_num] = time.time()
                            save_state(state)
                    else:
                        if pr_num not in state.get("reviewing", {}):
                            print(f"📋 New PR #{pr_num}: {pr_title[:50]}")
                            state.setdefault("reviewing", {})[pr_num] = time.time()
                            save_state(state)
                            
                            prompt = f"""You are Echo, the strict code reviewer for Nocturne.

Review PR #{pr_num}. Read tickets/ECHO_REVIEW_GUIDE.md first.

1. Read PR diff: curl -H "Authorization: token {FORGEJO_TOKEN}" http://localhost:3000/api/v1/repos/kornelhajto/nocturne/pulls/{pr_num}/files
2. Read changed files
3. Check: correctness, memory safety, thread safety, error handling, style, performance
4. If GOOD: curl -X POST -H "Authorization: token {FORGEJO_TOKEN}" -H "Content-Type: application/json" http://localhost:3000/api/v1/repos/kornelhajto/nocturne/issues/{pr_num}/comments -d '{{"body":"LGTM ✅ — Reviewed by Echo\\n\\n**Correctness**: pass\\n**Memory Safety**: pass\\n**Thread Safety**: pass\\n**Error Handling**: pass\\n**Style**: pass\\n**Performance**: pass"}}'
5. If ISSUES: Add comment with what to fix"""
                            
                            print(f"  🟣 Launching Echo for PR #{pr_num}...")
                            launch_agent_async(prompt, "echo")
        
        except Exception as e:
            print(f"❌ Error: {e}")
        
        time.sleep(POLL_INTERVAL)

if __name__ == "__main__":
    run_pipeline()
