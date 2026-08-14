#!/usr/bin/env python3
"""Launch an agent to review or merge a PR.
Called by the pipeline when a PR needs attention.
"""

import json
import sys
import subprocess
import urllib.request

FORGEJO_TOKEN = "4d8ccdf1cc9c3e4df12a00b4475f91eea2afde46"
BOARD_API = "http://localhost:4545"

def launch_reviewer(pr_number):
    """Launch Echo to review a PR."""
    prompt = f"""You are Echo, the code reviewer for Nocturne antivirus engine.

YOUR TASK: Review PR #{pr_number} on Forgejo.

STEPS:
1. Read the PR diff:
   curl -H "Authorization: token {FORGEJO_TOKEN}" http://localhost:3000/api/v1/repos/kornelhajto/nocturne/pulls/{pr_number}/files

2. Read the actual changed files to understand the code.

3. Review for:
   - Correctness: Does it work as intended?
   - Style: Follows project conventions?
   - Error handling: Are errors handled properly?
   - Thread safety: Safe for concurrent use?
   - Bounds checking: No buffer overflows?

4. If the code is GOOD:
   curl -X POST -H "Authorization: token {FORGEJO_TOKEN}" -H "Content-Type: application/json" http://localhost:3000/api/v1/repos/kornelhajto/nocturne/issues/{pr_number}/comments -d '{{"body":"LGTM ✅ — Reviewed by Echo\\n\\nCode looks good. Correctness, style, and error handling all check out."}}'

5. If there are ISSUES:
   curl -X POST -H "Authorization: token {FORGEJO_TOKEN}" -H "Content-Type: application/json" http://localhost:3000/api/v1/repos/kornelhajto/nocturne/issues/{pr_number}/comments -d '{{"body":"Changes needed:\\n- Issue 1: ...\\n- Issue 2: ..."}}'

6. Update your status when done:
   curl -X POST http://localhost:4545/api/agent/status -H 'Content-Type: application/json' -d '{{"agent":"echo","status":"idle"}}'
"""
    return prompt

def launch_merger(pr_number):
    """Launch Wraith to merge a PR."""
    prompt = f"""You are Wraith, the merger agent for Nocturne antivirus engine.

YOUR TASK: Merge PR #{pr_number} on Forgejo.

STEPS:
1. Verify the PR is approved (check for LGTM comment):
   curl -H "Authorization: token {FORGEJO_TOKEN}" http://localhost:3000/api/v1/repos/kornelhajto/nocturne/issues/{pr_number}/comments

2. Merge via Forgejo API:
   curl -X POST -H "Authorization: token {FORGEJO_TOKEN}" -H "Content-Type: application/json" http://localhost:3000/api/v1/repos/kornelhajto/nocturne/pulls/{pr_number}/merge -d '{{"Do":"merge"}}'

3. Close the issue:
   curl -X PATCH -H "Authorization: token {FORGEJO_TOKEN}" -H "Content-Type: application/json" http://localhost:3000/api/v1/repos/kornelhajto/nocturne/issues/{pr_number} -d '{{"state":"closed"}}'

4. Update dashboard:
   curl -X POST http://localhost:4545/api/agent/status -H 'Content-Type: application/json' -d '{{"agent":"wraith","status":"idle"}}'
   curl -X POST http://localhost:4545/api/activity -H 'Content-Type: application/json' -d '{{"message":"Wraith merged PR #{pr_number}","agent":"wraith"}}'
"""
    return prompt

if __name__ == "__main__":
    if len(sys.argv) < 3:
        print("Usage: launch_agent.py <reviewer|merger> <pr_number>")
        sys.exit(1)
    
    action = sys.argv[1]
    pr_number = int(sys.argv[2])
    
    if action == "reviewer":
        prompt = launch_reviewer(pr_number)
        print(f"Launching Echo to review PR #{pr_number}...")
    elif action == "merger":
        prompt = launch_merger(pr_number)
        print(f"Launching Wraith to merge PR #{pr_number}...")
    else:
        print(f"Unknown action: {action}")
        sys.exit(1)
    
    # Write prompt to file for the agent
    prompt_file = f"/tmp/agent-pr-{pr_number}-{action}.md"
    with open(prompt_file, "w") as f:
        f.write(prompt)
    
    print(f"Prompt saved to: {prompt_file}")
    print("Agent will be launched by the orchestrator.")
