#!/usr/bin/env python3
"""Metrics in slices from a level-1 log: python metrics.py logs/level1-<sha>.jsonl [--md out.md]

Positive rows = rows with a non-empty expect. Rank is the CLI order (score desc, then id); the CLI shows 12.
"""
import argparse, collections, json, sys
from pathlib import Path

HEADLINE = ('generated', 'paraphrase', 'topup')


def stats(rows):
    pos = [r for r in rows if r['expect']]
    n = len(pos)
    if not n: return None
    f = lambda c: sum(1 for r in pos if c(r)) / n
    return dict(n=n,
                r3=f(lambda r: r['rank'] and r['rank'] <= 3),
                r12=f(lambda r: r['rank'] and r['rank'] <= 12),
                r3ok=f(lambda r: r['rank_ok'] and r['rank_ok'] <= 3),
                mrr=sum(1 / r['rank'] for r in pos if r['rank'] and r['rank'] <= 12) / n,
                empty=f(lambda r: r['n_hits'] == 0),
                false1=f(lambda r: r['false_first']),
                plan=f(lambda r: r['plan_has_expect']),
                planforeign=f(lambda r: bool(r['plan_foreign'])),
                tie=f(lambda r: r['tie_at_3']))


COLS = [('n', 'n'), ('r3', 'R@3'), ('r12', 'R@12'), ('r3ok', 'R@3 +acc'), ('mrr', 'MRR'), ('empty', 'empty'),
        ('false1', 'wrong 1st'), ('plan', 'plan ⊇ expect'), ('planforeign', 'plan + foreign'), ('tie', 'alphabet tie')]


def table(title, groups):
    out = [f'### {title}', '', '| slice | ' + ' | '.join(c[1] for c in COLS) + ' |', '|' + '---|' * (len(COLS) + 1)]
    for name, rows in groups:
        s = stats(rows)
        if not s: continue
        out.append(f'| {name} | ' + ' | '.join(str(s[k]) if k == 'n' else (f'{s[k]:.2f}' if k == 'mrr' else f'{s[k]:.0%}') for k, _ in COLS) + ' |')
    return '\n'.join(out) + '\n'


def by(rows, key):
    g = collections.defaultdict(list)
    for r in rows: g[key(r)].append(r)
    return sorted(g.items(), key=lambda kv: (-len(kv[1]), str(kv[0])))


def report(rows):
    head = [r for r in rows if r['source'] in HEADLINE]
    parts = [table('Headline (generated + paraphrase + topup)', [
        ('all', head), ('without seeded', [r for r in head if not r['seeded']]),
        ('term EN (control)', [r for r in rows if r['source'] == 'term' and r['lang'] == 'en']),
        ('term RU', [r for r in rows if r['source'] == 'term' and r['lang'] == 'ru']),
        ('coverage (written seeing keywords)', [r for r in rows if r['source'] == 'coverage'])])]
    parts.append(table('Headline: language', by(head, lambda r: r['lang'])))
    parts.append(table('Headline: level x language', by(head, lambda r: f"{r['level']} {r['lang']}")))
    parts.append(table('Headline: source / paraphrase type', by(head, lambda r: r['paraphrase_type'] or r['source'])))
    parts.append(table('Headline: expect category', by(head, lambda r: '+'.join(r['expect_category']) or '-')))
    parts.append(table('Headline: labeled domain', by(head, lambda r: r['domain'])))
    neg = [r for r in rows if r['source'] == 'negative']
    parts.append(f'### Negatives ({len(neg)})\n\nempty result {sum(r["n_hits"] == 0 for r in neg)}/{len(neg)}; '
                 f'plan would pick roots (score >= 4) {sum(bool(r["plan_roots"]) for r in neg)}/{len(neg)}\n')
    miss = [r for r in head if r.get('miss')]
    c = collections.Counter(m for r in miss for m in r['miss'])
    parts.append(f'### R@3 miss classes, mechanical ({len(miss)} misses of {sum(1 for r in head if r["expect"])})\n\n' +
                 '\n'.join(f'- {k}: {v}' for k, v in sorted(c.items())) + '\n')
    return '\n'.join(parts)


def main():
    ap = argparse.ArgumentParser(); ap.add_argument('log', type=Path); ap.add_argument('--md', type=Path)
    a = ap.parse_args(); sys.stdout.reconfigure(encoding='utf-8')
    rows = [json.loads(l) for l in a.log.read_text(encoding='utf-8').splitlines()]
    md = f'## Level 1, search A, SHA `{rows[0]["sha"]}`\n\n' + report(rows)
    if a.md: a.md.write_text(md, encoding='utf-8')
    print(md)


if __name__ == '__main__':
    main()
