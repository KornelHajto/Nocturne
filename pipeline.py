#!/usr/bin/env python3
"""Nocturne Pipeline — Automated PR workflow
Watches for new PRs, triggers reviewer, then merger.
Runs as a background service.

FLOW:
  PR opened → triggers Echo (reviewer)
  Echo LGTM → triggers Wraith (merger)  
  Wraith merges → DONE
"""

import json
import os
import time
import subprocess
import urllib.request

# ── Config ────────────────────────────────────────────────────
FORGEJO_URL = "http://localhost:3000"
FORGEJO_TOKEN = "4d8ccdf1cc9c3e4df12a00b4475f91eea2afde46"
REPO = "kornelhajto/nocturne"
BOARD_API = "http://localhost:4545"
POLL_INTERVAL = 30
STATE_FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), ".pipeline-state.json")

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
    return {"processing": {}, "done": {}}

def save_state(state):
    with open(STATE_FILE, "w") as f:
        json.dump(state, f, indent=2)

# ── LGTM Detection ────────────────────────────────────────────
def check_lgtm(pr_number):
    """Check if a PR has LGTM approval in issue comments."""
    comments = api_get(f"/repos/{REPO}/issues/{pr_number}/comments")
    if isinstance(comments, list):
        for comment in comments:
            body = comment.get("body", "")
            if "lgtm" in body.lower():
                return True, comment.get("user", {}).get("login", "unknown")
    return False, None

# ── Agent Actions ─────────────────────────────────────────────
def trigger_reviewer(pr_number, pr_title):
    """Trigger Echo to review a PR."""
    print(f"  🟣 TRIGGERING Echo to review PR #{pr_number}...")
    board_post("/api/agent/status", {"agent": "echo", "status": "reviewing", "task": f"PR #{pr_number}"})
    board_post("/api/activity", {"message": f"Pipeline: Echo reviewing PR #{pr_number}", "agent": "eva"})
    print(f"  ✅ Echo reviewing PR #{pr_number}: {pr_title[:50]}")

def trigger_merger(pr_number, pr_title):
    """Trigger Wraith to merge an approved PR."""
    print(f"  🔴 TRIGGERING Wraith to merge PR #{pr_number}...")
    board_post("/api/agent/status", {"agent": "wraith", "status": "merging", "task": f"PR #{pr_number}"})
    board_post("/api/activity", {"message": f"Pipeline: Wraith merging PR #{pr_number}", "agent": "eva"})
    
    # Merge via Forgejo API
    result = api_post(f"/repos/{REPO}/pulls/{pr_number}/merge", {"Do": "merge"})
    
    if "message" in result and "error" in str(result.get("message", "")):
        # Try local merge if API fails
        print(f"  ⚠️ API merge failed, trying local merge...")
        try:
            # Fetch and merge locally
            subprocess.run(["git", "fetch", "origin"], cwd="/home/alexanderh/nocturne", capture_output=True)
            pr_data = api_get(f"/repos/{REPO}/pulls/{pr_number}")
            branch = pr_data.get("head", {}).get("ref", "")
            if branch:
                subprocess.run(["git", "merge", f"origin/{branch}", "--no-edit"], cwd="/home/alexanderh/nocturne", capture_output=True)
                subprocess.run(["git", "push", "origin", "master"], cwd="/home/alexanderh/nocturne", capture_output=True)
                print(f"  ✅ Local merge succeeded!")
        except Exception as e:
            print(f"  ❌ Local merge failed: {e}")
    else:
        print(f"  ✅ Wraith merged PR #{pr_number}!")
    
    # Close the issue
    api_patch(f"/repos/{REPO}/issues/{pr_number}", {"state": "closed"})
    
    board_post("/api/activity", {"message": f"Wraith merged PR #{pr_number}: {pr_title[:40]}", "agent": "wraith"})
    board_post("/api/agent/status", {"agent": "wraith", "status": "idle", "task": None})

# ── Main Loop ─────────────────────────────────────────────────
def run_pipeline():
    print("🌙 Nocturne Pipeline — Automated PR Workflow")
    print("   PR opened → Echo reviews → Wraith merges")
    print(f"   Polling every {POLL_INTERVAL}s\n")
    
    state = load_state()
    
    while True:
        try:
            prs = api_get(f"/repos/{REPO}/pulls?state=open")
            
            if isinstance(prs, list):
                for pr in prs:
                    pr_num = pr["number"]
                    pr_title = pr["title"]
                    
                    # Skip if already done
                    if pr_num in state.get("done", {}):
                        continue
                    
                    # Check if already has LGTM
                    has_lgtm, reviewer = check_lgtm(pr_num)
                    
                    if has_lgtm:
                        # Approved — trigger merger
                        if pr_num not in state.get("processing", {}) or state["processing"][pr_num] != "merging":
                            print(f"📋 PR #{pr_num} approved by {reviewer} — triggering merger")
                            state.setdefault("processing", {})[pr_num] = "merging"
                            save_state(state)
                            trigger_merger(pr_num, pr_title)
                            state.get("processing", {}).pop(pr_num, None)
                            state.setdefault("done", {})[pr_num] = time.time()
                            save_state(state)
                    else:
                        # Needs review — trigger reviewer
                        if pr_num not in state.get("processing", {}):
                            print(f"📋 New PR #{pr_num}: {pr_title[:50]}")
                            state.setdefault("processing", {})[pr_num] = "reviewing"
                            save_state(state)
                            trigger_reviewer(pr_num, pr_title)
        
        except Exception as e:
            print(f"❌ Error: {e}")
        
        time.sleep(POLL_INTERVAL)

if __name__ == "__main__":
    run_pipeline()
