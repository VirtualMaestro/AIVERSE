# Skill search measurements (research, not for merge)

This folder backs the issue on how an Operator's own words reach the engine's skills and data blocks. It is shared as a
branch to make the numbers reproducible. It is not a pull request and is not meant to be merged.

## Files

| file | what it is |
|---|---|
| `retrieval_corpus.json` | 200 synthetic requests (RU/EN), each labeled with the expected skills and wizard template |
| `eval_retrieval.py` | level 1: runs the corpus through `tools/skills/catalog.py` `search()` and the plan rule; optionally the wizard's `game_make_plan` |
| `metrics.py` | turns a level-1 log into the tables used in the issue |
| `counterfactual.py` | in-memory alias variants (glossary, stemming, threshold, dropping function-word aliases); the repository is not changed |
| `l3/run_l3.py` | level 3: wizard `game_make`, then `claude -p` on the project's `WIZARD_TASK.md` with `--allowedTools mcp__aiverse`, the way Studio starts its agent |
| `l3/analyze_boss.py` | for the boss scenario: did the agent configure `encounters.bosses` or write its own Lua boss |
| `l3/scenarios.json`, `l3/scenarios-boss.json` | level-3 ideas |

## Corpus

The requests were written by isolated agents with no access to the repository, then labeled by two blind agents and
an adjudication pass. They are not real Operator messages. Sources inside the corpus:

- `generated`: 16 game ideas and 30 feature requests;
- `paraphrase`: 3 rewrites of each feature request (synonym, slang, translation);
- `topup`: feature requests for skill areas the first sources missed;
- `term`: requests in the catalog's own technical terms (control);
- `coverage`: one idea per wizard template, written while seeing the template keywords (not in the headline);
- `negative`: 10 requests for capabilities the engine does not have, each checked with `git grep`.

The headline numbers use `generated + paraphrase + topup` rows that have an expected skill (141 rows).

## Level 1 (seconds, no agent)

From this folder:

```
python eval_retrieval.py ../.. --out logs
python metrics.py logs/level1-<sha>.jsonl
python counterfactual.py ../.. --out logs
```

`eval_retrieval.py` fails if an expected id is no longer in the catalog. With `--mcp <aiversemcp>` it also runs the
wizard's `game_make_plan` for every idea; that needs the wizard templates installed (`tools/pkg/fetch_templates.py`).

## Level 3 (agent sessions, paid)

Needs a built `aiversemcp`, installed wizard templates and the `claude` CLI. Each session costs about 1-2 USD.

```
python l3/run_l3.py --mcp <aiversemcp> --engine ../.. --projects <empty folder> --scenarios l3/scenarios-boss.json --tag=-base1
python l3/run_l3.py --mcp <aiversemcp> --engine ../.. --projects <empty folder> --scenarios l3/scenarios-boss.json --tag=-rule1 \
    --append "Перед тем как писать свой Lua для механики, вызови rules_schema без пути (список блоков данных движка) и проверь, нет ли готового блока для неё. Если есть — настрой его, а не пиши Lua."
python l3/analyze_boss.py
```

The `--append` text is the one-line rule measured in the issue (in Russian, like the wizard's task text). It does not
name `encounters`.
