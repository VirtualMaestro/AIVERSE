"""Boss repeats (b-base*, b-rule*): did the agent configure the engine `encounters.bosses` block or write its own Lua boss?

Evidence per run, from the copied project (runs/<id>.project) and the stream:
- engine: any project .json with an `encounters` object that has `bosses`;
- own Lua: new .lua files (changes.json `added`) whose text mentions boss/enrage words;
- rules_schema calls and their `path` arguments; cost and turns from the result line.
"""
import json, re, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
RUNS = HERE / 'runs'
BOSS = re.compile(r'boss|enrage|rage|ярост|главар|phase', re.I)


def has_bosses(o):
    if isinstance(o, dict):
        e = o.get('encounters')
        if isinstance(e, dict) and e.get('bosses'): return True
        return any(has_bosses(v) for v in o.values())
    if isinstance(o, list): return any(has_bosses(v) for v in o)
    return False


def run(rid):
    proj = RUNS / f'{rid}.project'
    engine = []
    for p in proj.rglob('*.json'):
        try:
            if has_bosses(json.loads(p.read_text(encoding='utf-8'))): engine.append(str(p.relative_to(proj)))
        except (ValueError, UnicodeDecodeError): pass
    ch = json.loads((RUNS / f'{rid}.changes.json').read_text(encoding='utf-8'))
    lua = [f for f in ch['added'] if f.endswith('.lua') and BOSS.search((proj / f).read_text(encoding='utf-8', errors='replace'))]
    schema, res = [], {}
    for line in (RUNS / f'{rid}.stream.jsonl').read_text(encoding='utf-8', errors='replace').splitlines():
        try: m = json.loads(line)
        except ValueError: continue
        if m.get('type') == 'result': res = m
        if m.get('type') == 'assistant':
            for x in m['message']['content']:
                if x.get('type') == 'tool_use' and x['name'].endswith('rules_schema'):
                    schema.append((x.get('input') or {}).get('path', '<root>'))
    # the engine block decides; Lua next to it is reported but is usually presentation (notices on boss_enraged, a bar)
    verdict = 'engine' if engine else 'own-lua' if lua else 'none'
    return dict(id=rid, verdict=verdict, engine=engine, lua=lua, rules_schema=schema,
                turns=res.get('num_turns'), cost=res.get('total_cost_usd'), subtype=res.get('subtype'))


if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf-8')
    ids = sorted(p.name[:-len('.changes.json')] for p in RUNS.glob('b-*.changes.json'))
    rows = [run(i) for i in ids]
    (RUNS / 'boss-repeats.json').write_text(json.dumps(rows, ensure_ascii=False, indent=1), encoding='utf-8')
    for r in rows:
        print(f"{r['id']:10} {r['verdict']:11} schema={r['rules_schema']} lua={r['lua']} engine={r['engine']} turns={r['turns']} cost={r['cost']}")
