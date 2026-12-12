#!/usr/bin/env python3
"""Stage 3: measure what alias-layer options would change, in memory only (the repository is not touched).

    python counterfactual.py <AIVERSE dir> [--out logs]

Variants (rules are mechanical so the numbers reproduce):
  base      catalog as is
  G         glossary: every word (>=4 chars) of a TRAIN query becomes an alias of that query's expect ids, except words
            used by train queries of >=3 different intents (generic words). 2 folds split by intent (paraphrases of one
            intent stay together); each headline row is scored once, by the glossary built from the other fold.
  Gs        G, but each word is cut to a stem: w[:max(4, len(w)-2)]
  S         stemming of existing aliases: every alias of >=6 chars also gets a[:max(4, len(a)-2)]
  W1        drop function-word aliases that come from phrases split on spaces: of не ли что can по от
  W2        W1 + generic request verbs used as aliases: можно сделать добав add what
  T4        hide hits below 4 points (no alias matched and <4 text words)
  combos    S+W1, S+W1+T4, Gs+S+W1, Gs+S+W1+T4
Writes <out>/stage3-<sha>.json and .md.
"""
import argparse, collections, hashlib, json, re, sys
from pathlib import Path
import eval_retrieval as ev
import metrics as mx

HERE = Path(__file__).resolve().parent
W1 = 'of не ли что can по от'.split()
W2 = W1 + 'можно сделать добав add what'.split()
stem = lambda w: w[:max(4, len(w) - 2)]


def make_folds(intents, seed):
    """Balanced 2-fold split by intent: intents ordered by a seeded hash, then alternated."""
    order = sorted(set(intents), key=lambda i: hashlib.sha1(f'{seed}:{i}'.encode('utf-8')).hexdigest())
    return {i: n % 2 for n, i in enumerate(order)}


def id_summary_aliases(entries):
    """H3 option: entries without keywords get their id parts and summary words (>=4 chars) as aliases."""
    out = {}
    for k, e in entries.items():
        if e['_kw0']: continue
        words = re.findall(r'[\w-]+', (e['id'].replace('-', ' ') + ' ' + e['summary']).lower())
        out[k] = sorted({w for w in words if len(w) >= 4 and w not in ('aiverse', 'with', 'from', 'that', 'this', 'into', 'their', 'when')})
    return out


def glossary(train, stemmed):
    words_by_intent = collections.defaultdict(set)
    for q in train:
        for w in re.findall(r'[\w-]+', q['query'].lower()): words_by_intent[w].add(q['intent'])
    add = collections.defaultdict(set)
    for q in train:
        for w in re.findall(r'[\w-]+', q['query'].lower()):
            if len(w) < 4 or len(words_by_intent[w]) >= 3: continue
            for x in q['expect']: add[x].add(stem(w) if stemmed else w)
    return {k: sorted(v) for k, v in add.items()}


def stem_aliases(entries):
    return {k: sorted({stem(a) for a in e['_kw0'] if len(a) >= 6} - set(e['_kw0'])) for k, e in entries.items()}


def merge(*overlays):
    out = dict(add=collections.defaultdict(list), remove=[], min_score=0)
    for o in overlays:
        for k, v in o.get('add', {}).items(): out['add'][k] += v
        out['remove'] += o.get('remove', []); out['min_score'] = max(out['min_score'], o.get('min_score', 0))
    return out


def run(cat, entries, corpus, overlay, sha):
    ev.apply_overlay(entries, overlay)
    rows = []
    for q in corpus:
        r = dict(id=q['id'], sha=sha, **{k: q[k] for k in ('level', 'lang', 'source', 'paraphrase_type', 'domain', 'seeded', 'query', 'expect', 'acceptable', 'intent')})
        r['expect_category'] = []
        r.update(ev.run_a(cat, entries, q, overlay.get('min_score', 0)))
        rows.append(r)
    return rows


def summarize(rows):
    head = [r for r in rows if r['source'] in mx.HEADLINE]
    neg = [r for r in rows if r['source'] == 'negative']
    out = dict(head=mx.stats(head), head_ru=mx.stats([r for r in head if r['lang'] == 'ru']), head_en=mx.stats([r for r in head if r['lang'] == 'en']),
               term_en=mx.stats([r for r in rows if r['source'] == 'term' and r['lang'] == 'en']),
               neg_nonempty=sum(r['n_hits'] > 0 for r in neg), neg_plan=sum(bool(r['plan_roots']) for r in neg), neg_n=len(neg))
    return out


SEEDS = range(5)


def kit_aliases(aiverse, entries):
    """H4 option: Studio's genre kits (apps/studio-native/template-kits.json). Each word (>=3 chars) of a kit id and of
    its aliases becomes an alias of the catalog entry aiverse-<package> of every package in that kit."""
    d = json.loads((aiverse / 'apps/studio-native/template-kits.json').read_text(encoding='utf-8'))
    names = collections.defaultdict(set)
    for alias, kit in d.get('aliases', {}).items(): names[kit].add(alias)
    add = collections.defaultdict(set)
    for k in d['kits']:
        words = {w for n in names[k['id']] | {k['id']} for w in n.split('-') if len(w) >= 3}
        for pkg in k['packages']:
            if 'aiverse-' + pkg in entries: add['aiverse-' + pkg] |= words
    return {k: sorted(v) for k, v in add.items()}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument('aiverse', type=Path); ap.add_argument('--out', type=Path, default=HERE / 'logs')
    a = ap.parse_args(); sys.stdout.reconfigure(encoding='utf-8')
    cat, entries = ev.load_catalog(a.aiverse); sha = ev.git_sha(a.aiverse)
    corpus = json.loads((HERE / 'retrieval_corpus.json').read_text(encoding='utf-8'))['queries']
    for e in entries.values(): e['_kw0'] = list(e['keywords'])
    S, I, K = dict(add=stem_aliases(entries)), dict(add=id_summary_aliases(entries)), dict(add=kit_aliases(a.aiverse, entries))
    head = [q for q in corpus if q['source'] in mx.HEADLINE]
    fixed = {'base': {}, 'S': S, 'W1': dict(remove=W1), 'W2': dict(remove=W2), 'T4': dict(min_score=4), 'I': I, 'K': K,
             'S+W1': merge(S, dict(remove=W1)), 'S+W1+T4': merge(S, dict(remove=W1), dict(min_score=4)), 'I+S+W1': merge(I, S, dict(remove=W1))}
    runs = {name: [run(cat, entries, corpus, o, sha)] for name, o in fixed.items()}
    glossaries = (('G', False, {}), ('Gs', True, {}), ('Gs+S+W1', True, merge(S, dict(remove=W1))), ('Gs+I+S+W1', True, merge(I, S, dict(remove=W1))))
    # held-out: each headline row is scored by the glossary of the other fold; controls by the fold-0 glossary; 5 seeds
    for gname, stemmed, extra in glossaries:
        runs[gname] = []
        for seed in SEEDS:
            folds = make_folds([q['intent'] for q in head], seed); rows = {}
            for f in (0, 1):
                train = [q for q in head if folds[q['intent']] != f and q['expect']]
                for r in run(cat, entries, corpus, merge(extra, dict(add=glossary(train, stemmed))), sha):
                    is_head = r['source'] in mx.HEADLINE
                    if (is_head and folds[r['intent']] == f) or (not is_head and f == 0): rows[r['id']] = r
            runs[gname].append([rows[q['id']] for q in corpus])
    # leave-one-query-out: glossary from every other headline row (paraphrases of the same intent stay in train); one row scored per glossary
    for gname, stemmed in (('G loo', False), ('Gs loo', True)):
        rows = {}
        for q in head:
            if not q['expect']: continue
            ev.apply_overlay(entries, dict(add=glossary([x for x in head if x['id'] != q['id'] and x['expect']], stemmed)))
            r = dict(id=q['id'], **{k: q[k] for k in ('level', 'lang', 'source', 'paraphrase_type', 'domain', 'seeded', 'query', 'expect', 'acceptable', 'intent')})
            r.update(ev.run_a(cat, entries, q)); rows[q['id']] = r
        ev.apply_overlay(entries, {})
        loo = [rows.get(q['id']) or dict(runs['base'][0][i]) for i, q in enumerate(corpus)]
        runs[gname] = [loo]
    # oracle (ceiling): glossary built from all headline rows, scored in-sample
    for gname, stemmed, extra in glossaries[:2]:
        runs[gname + ' oracle'] = [run(cat, entries, corpus, merge(extra, dict(add=glossary([q for q in head if q['expect']], stemmed))), sha)]
    base = {r['id']: r for r in runs['base'][0]}
    hit = lambda r: bool(r['rank'] and r['rank'] <= 3)
    results = {}
    for name, rowsets in runs.items():
        per = []
        for rows in rowsets:
            s = summarize(rows)
            hr = [r for r in rows if r['source'] in mx.HEADLINE and r['expect']]
            s['closed'] = sum(hit(r) and not hit(base[r['id']]) for r in hr)
            s['broken'] = sum(hit(base[r['id']]) and not hit(r) for r in hr)
            s['closed_by_class'] = dict(collections.Counter(m for r in hr if hit(r) and not hit(base[r['id']]) for m in base[r['id']]['miss']))
            per.append(s)
        results[name] = per
    mean = lambda xs: sum(xs) / len(xs)
    out = dict(sha=sha, seeds=list(SEEDS), results=results)
    (a.out / f'stage3-{sha}.json').write_text(json.dumps(out, ensure_ascii=False, indent=1), encoding='utf-8')
    n = len([q for q in head if q['expect']])
    lines = [f'## Counterfactuals, SHA `{sha}`', '',
             f'Headline rows with expect: {n}. Held-out glossary: 2 folds by intent, balanced, {len(SEEDS)} seeds: mean [min-max]. '
             'Oracle: glossary from all rows, scored on the same rows (ceiling). A difference of 2-3 queries (~2 pp) counts as the same.', '',
             '| variant | R@3 | R@12 | MRR | empty | wrong 1st | plan ⊇ expect | plan + foreign | R@3 RU | R@3 EN | term EN R@3 | closed / broken / net | negative non-empty / plan |',
             '|' + '---|' * 13]
    for name, per in results.items():
        h = lambda k, part='head': mean([s[part][k] for s in per])
        r3s = [s['head']['r3'] for s in per]
        r3 = f'{h("r3"):.0%}' + (f' [{min(r3s):.0%}–{max(r3s):.0%}]' if len(per) > 1 else '')
        c, b = mean([s['closed'] for s in per]), mean([s['broken'] for s in per])
        lines.append(f"| {name} | {r3} | {h('r12'):.0%} | {h('mrr'):.2f} | {h('empty'):.0%} | {h('false1'):.0%} | {h('plan'):.0%} | {h('planforeign'):.0%} | "
                     f"{h('r3', 'head_ru'):.0%} | {h('r3', 'head_en'):.0%} | {h('r3', 'term_en'):.0%} | {c:.1f} / {b:.1f} / {c - b:+.1f} | "
                     f"{mean([s['neg_nonempty'] for s in per]):.0f}/10 / {mean([s['neg_plan'] for s in per]):.0f}/10 |")
    lines += ['', 'Base misses closed, by class (first run of the variant; a miss can have several classes):', '']
    lines += [f'- {k}: {v[0]["closed_by_class"]}' for k, v in results.items() if k != 'base']
    (a.out / f'stage3-{sha}.md').write_text('\n'.join(lines) + '\n', encoding='utf-8')
    print('\n'.join(lines))


if __name__ == '__main__':
    main()
