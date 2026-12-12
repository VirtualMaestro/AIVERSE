#!/usr/bin/env python3
"""Level 3: the Studio path end to end, without the Studio window.

    python run_l3.py --mcp <aiversemcp.exe> --engine <AIVERSE worktree> --projects <dir> [--only s1] [--max-turns 80] [--budget 6]

Per scenario: game_make over aiversemcp stdio (no editor) -> the project's WIZARD_TASK.md -> `claude -p` the way the editor
starts it (apps/editor/core/WizardAgent.cpp: cwd = project, task on stdin, --allowedTools mcp__aiverse, stream-json),
with the aiverse MCP server pointed at the same engine and project. Differences from the editor: --max-turns and a budget cap
(the editor uses 400 turns), model fixed. Writes runs/<id>.make.json, runs/<id>.stream.jsonl and a file list of the project.
"""
import argparse, json, os, shutil, subprocess, sys, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import eval_retrieval as ev


def snapshot(d):
    return {str(p.relative_to(d)).replace('\\', '/'): p.stat().st_size for p in d.rglob('*') if p.is_file()}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--mcp', type=Path, required=True); ap.add_argument('--engine', type=Path, required=True)
    ap.add_argument('--projects', type=Path, required=True); ap.add_argument('--only', default='')
    ap.add_argument('--max-turns', default='80'); ap.add_argument('--budget', default='6'); ap.add_argument('--model', default='claude-sonnet-5-5')
    ap.add_argument('--tag', default='', help='suffix for run ids (repeats)'); ap.add_argument('--append', default='', help='text appended to WIZARD_TASK.md (prompt arm)')
    ap.add_argument('--scenarios', type=Path, default=HERE / 'scenarios.json')
    a = ap.parse_args(); sys.stdout.reconfigure(encoding='utf-8')
    (HERE / 'runs').mkdir(exist_ok=True); a.projects.mkdir(parents=True, exist_ok=True)
    for s in json.loads(a.scenarios.read_text(encoding='utf-8')):
        if a.only and s['id'] not in a.only.split(','): continue
        s = dict(s, id=s['id'] + a.tag)
        stream = HERE / 'runs' / f"{s['id']}.stream.jsonl"
        if stream.exists() and '"type":"result"' in stream.read_text(encoding='utf-8', errors='replace').replace(' ', ''): print(s['id'], 'skip'); continue
        proc, tool = ev.mcp_session(a.mcp, a.engine)
        spec = dict(title=s['title'], idea=s['idea'], location=str(a.projects), verifyLevels=False, seed=0)
        plan = tool('game_make_plan', spec)
        dirs0 = {p for p in a.projects.iterdir() if p.is_dir()}
        t = time.time(); made = tool('game_make', spec); made_s = time.time() - t
        proc.stdin.close(); proc.wait(timeout=60)
        (HERE / 'runs' / f"{s['id']}.make.json").write_text(json.dumps(dict(spec=spec, plan=plan, make=made, seconds=made_s), ensure_ascii=False, indent=1), encoding='utf-8')
        new = [p for p in a.projects.iterdir() if p.is_dir() and p not in dirs0]
        if len(new) != 1: sys.exit(f"{s['id']}: expected one new project folder, got {new}")
        proj = new[0]; task = proj / 'WIZARD_TASK.md'
        if a.append: task.write_text(task.read_text(encoding='utf-8') + '\n\n' + a.append + '\n', encoding='utf-8')
        before = snapshot(proj)
        mcp_cfg = HERE / 'runs' / f"{s['id']}.mcp.json"
        mcp_cfg.write_text(json.dumps({'mcpServers': {'aiverse': {'command': str(a.mcp), 'args': ['--engine', str(a.engine), '--no-editor', '--game', str(proj)]}}}), encoding='utf-8')
        env = {k: v for k, v in os.environ.items() if not k.startswith('CLAUDE')}
        cmd = [shutil.which('claude'), '-p', '--output-format', 'stream-json', '--verbose', '--allowedTools', 'mcp__aiverse',
               '--max-turns', a.max_turns, '--max-budget-usd', a.budget, '--model', a.model,
               '--setting-sources', 'project', '--strict-mcp-config', '--mcp-config', str(mcp_cfg)]
        t = time.time()
        with open(task, encoding='utf-8') as fin, open(stream, 'w', encoding='utf-8') as out:
            p = subprocess.run(cmd, cwd=proj, env=env, stdin=fin, stdout=out, stderr=subprocess.STDOUT, timeout=7200)
        after = snapshot(proj)
        changes = dict(added=sorted(set(after) - set(before)), removed=sorted(set(before) - set(after)),
                       changed=sorted(k for k in set(after) & set(before) if after[k] != before[k]))
        (HERE / 'runs' / f"{s['id']}.changes.json").write_text(json.dumps(dict(project=proj.name, **changes), ensure_ascii=False, indent=1), encoding='utf-8')
        shutil.copytree(proj, HERE / 'runs' / f"{s['id']}.project", dirs_exist_ok=True, ignore=shutil.ignore_patterns('*.png', '*.jpg', '*.glb', '*.ogg', '*.wav', '*.ktx2'))
        print(s['id'], f'exit={p.returncode} {time.time() - t:.0f}s template={plan.get("template")}', flush=True)


if __name__ == '__main__':
    main()
