#!/usr/bin/env python3
"""Level 1: run the retrieval corpus through catalog.py search()/plan rule (A) and the wizard's game_make_plan (B).

    python eval_retrieval.py <AIVERSE dir> [--corpus retrieval_corpus.json] [--mcp path/to/aiversemcp] [--out logs]
                             [--overlay overlay.json]   # counterfactual alias layer (stage 3), in memory only

Writes <out>/level1-<sha>[-<tag>].jsonl (one row per query) and .summary.json, prints the headline table.
Fails if an expect/acceptable id is not in the catalog (the author renames ids).
"""
import argparse, collections, importlib.util, json, re, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
HEADLINE = ('generated', 'paraphrase', 'topup')  # coverage was written seeing keywords; term/negative are controls


def load_catalog(aiverse):
    spec = importlib.util.spec_from_file_location('aiverse_catalog', aiverse / 'tools/skills/catalog.py')
    cat = importlib.util.module_from_spec(spec); spec.loader.exec_module(cat)
    data = json.loads((aiverse / 'skills/catalog.json').read_text(encoding='utf-8'))
    return cat, cat.validate(data)


def git_sha(aiverse):
    return subprocess.run(['git', '-C', str(aiverse), 'rev-parse', '--short=10', 'HEAD'], capture_output=True, text=True).stdout.strip()


def category(e):
    parts = (e.get('path') or '').split('/')
    return parts[1] if len(parts) > 2 and parts[0] == 'skills' else e['domain']


def classify(cat, entries, q, ranked, expect):
    """Mechanical miss class for a positive query whose expect is not in top 3. Manual classes are added later."""
    words = re.findall(r'[\w-]+', q['query'].lower())
    classes = []
    if all(not entries[x]['keywords'] for x in expect): classes.append('H3')
    stem = lambda w: w[:5] if len(w) >= 6 else w[:4]
    # H2: a query word shares a stem with an alias of an expected entry, but the engine rule did not match it
    near = [w for w in words if len(w) >= 4 and not any(w == a or (len(a) >= 4 and w.startswith(a)) for x in expect for a in entries[x]['keywords'])
            and any(len(a) >= 4 and stem(a) == stem(w) for x in expect for a in entries[x]['keywords'])]
    if near: classes.append('H2')
    top = ranked[0] if ranked else None
    if top and top[0] == 1 and top[1] not in expect: classes.append('H5')
    if not ranked: classes.append('H6-empty')
    if not classes or classes == ['H5'] or classes == ['H6-empty']: classes.append('H1')  # no lexical bridge to expect at all
    return classes, near


def apply_overlay(entries, overlay):
    """Stage 3 counterfactual, in memory only: {"add": {id: [alias]}, "remove": [alias], "min_score": n}."""
    for k, e in entries.items():
        e.setdefault('_kw0', list(e['keywords']))
        e['keywords'] = [x for x in e['_kw0'] if x not in set(overlay.get('remove', []))] + overlay.get('add', {}).get(k, [])


def run_a(cat, entries, q, min_score=0):
    hits = [h for h in cat.search(entries, q['query']) if h[0] >= min_score]
    ranked = [(s, e['id']) for s, e in hits]
    expect, ok = set(q['expect']), set(q['expect']) | set(q['acceptable'])
    rank = next((i + 1 for i, (_, k) in enumerate(ranked) if k in expect), None)
    rank_ok = next((i + 1 for i, (_, k) in enumerate(ranked) if k in ok), None)
    # tie: the expected hit shares its score with entries on the other side of the top-3 cut
    tie3 = bool(rank and len(ranked) > 3 and ranked[2][0] == ranked[3][0] and ranked[rank - 1][0] == ranked[2][0])
    roots = [k for s, k in ranked if s >= 4]
    row = dict(top=ranked[:12], n_hits=len(ranked), rank=rank, rank_ok=rank_ok, tie_at_3=tie3,
               plan_roots=roots, plan_has_expect=bool(expect & set(roots)), plan_foreign=[k for k in roots if k not in ok],
               false_first=bool(ranked) and ranked[0][1] not in ok)
    if ranked:  # why the first entry scored: (query word, alias it matched) or (word, 'text') for a 1-point hit
        e, words = entries[ranked[0][1]], re.findall(r'[\w-]+', q['query'].lower())
        tokens = set(re.findall(r'[\w-]+', (e['id'] + ' ' + e['summary']).lower()))
        row['top1_why'] = [(w, next((a for a in e['keywords'] if w == a or (len(a) >= 4 and w.startswith(a))), 'text' if w in tokens else None)) for w in words]
        row['top1_why'] = [x for x in row['top1_why'] if x[1]]
    if expect and not (rank and rank <= 3):
        row['miss'], row['near_words'] = classify(cat, entries, q, ranked, expect)
    return row


def mcp_session(exe, aiverse, extra=()):
    p = subprocess.Popen([str(exe), '--engine', str(aiverse), '--no-editor', *extra], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                         stderr=subprocess.DEVNULL, text=True, encoding='utf-8', errors='replace')
    n = [0]
    def call(method, params):
        n[0] += 1
        p.stdin.write(json.dumps({'jsonrpc': '2.0', 'id': n[0], 'method': method, 'params': params}, ensure_ascii=False) + '\n'); p.stdin.flush()
        while True:
            msg = json.loads(p.stdout.readline())
            if msg.get('id') == n[0]: return msg
    call('initialize', {'protocolVersion': '2024-11-05', 'capabilities': {}, 'clientInfo': {'name': 'eval', 'version': '1'}})
    p.stdin.write(json.dumps({'jsonrpc': '2.0', 'method': 'notifications/initialized'}) + '\n'); p.stdin.flush()
    def tool(name, args):
        r = call('tools/call', {'name': name, 'arguments': args})
        if 'error' in r: raise RuntimeError(r['error'])
        content = r['result']['content'][0]['text']
        if r['result'].get('isError'): raise RuntimeError(f'{name}: {content}')
        return json.loads(content)
    return p, tool


WIZARD_SPEC = dict(title='Eval', features=[], orientation='auto', seed=0)  # seed 0 = from title + idea


def run_b(tool, q):
    plan = tool('game_make_plan', dict(WIZARD_SPEC, idea=q['query']))
    return plan


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('aiverse', type=Path)
    ap.add_argument('--corpus', type=Path, default=HERE / 'retrieval_corpus.json')
    ap.add_argument('--mcp', type=Path)
    ap.add_argument('--out', type=Path, default=HERE / 'logs')
    ap.add_argument('--overlay', type=Path)
    ap.add_argument('--tag', default='')
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding='utf-8')
    cat, entries = load_catalog(a.aiverse)
    corpus = json.loads(a.corpus.read_text(encoding='utf-8'))['queries']
    missing = sorted({x for q in corpus for x in q['expect'] + q['acceptable'] if x not in entries})
    if missing: sys.exit('expect ids missing from catalog: ' + ', '.join(missing))
    overlay = json.loads(a.overlay.read_text(encoding='utf-8')) if a.overlay else None
    if overlay: apply_overlay(entries, overlay)
    sha = git_sha(a.aiverse)
    rows = []
    for q in corpus:
        r = dict(id=q['id'], sha=sha, **{k: q[k] for k in ('level', 'lang', 'source', 'paraphrase_type', 'domain', 'seeded', 'query', 'expect', 'acceptable', 'template')})
        r['expect_category'] = sorted({category(entries[x]) for x in q['expect']})
        r.update(run_a(cat, entries, q, (overlay or {}).get('min_score', 0)))
        rows.append(r)
    if a.mcp:
        proc, tool = mcp_session(a.mcp, a.aiverse)
        options = tool('game_make_options', {})
        wizard_ids = [t['id'] for t in options['templates']]
        if len(wizard_ids) != 24: sys.exit(f'wizard lists {len(wizard_ids)} templates, expected 24: install them (tools/pkg/fetch_templates.py)')
        for r in rows:
            if r['level'] != 'idea': continue
            p = run_b(tool, r)
            r['wizard'] = p
        proc.stdin.close(); proc.wait(timeout=30)
    a.out.mkdir(exist_ok=True)
    stem = a.out / f'level1-{sha}{"-" + a.tag if a.tag else ""}'
    stem.with_suffix('.jsonl').write_text(''.join(json.dumps(r, ensure_ascii=False) + '\n' for r in rows), encoding='utf-8')
    meta = dict(sha=sha, corpus=a.corpus.name, overlay=a.overlay.name if a.overlay else None, wizard_spec=WIZARD_SPEC if a.mcp else None,
                wizard_templates=wizard_ids if a.mcp else None, python=sys.version.split()[0])
    stem.with_suffix('.summary.json').write_text(json.dumps(dict(meta=meta, rows=len(rows)), ensure_ascii=False, indent=1), encoding='utf-8')
    print(json.dumps(meta, ensure_ascii=False))
    print(stem.with_suffix('.jsonl'))


if __name__ == '__main__':
    main()
