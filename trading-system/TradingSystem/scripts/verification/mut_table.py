#!/usr/bin/env python3
"""Agent5：由变异结果生成复验报告 §5.5 的明细表行（Markdown 表格行，打印到标准输出）。
用法：python3 -I mut_table.py [首次结果 jsonl] [复验结果 jsonl]
缺省：同目录的 mutation-results.jsonl（首次验收）与 mutation-results-reverify.jsonl（复验）。"""
import json, os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
old_p = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "mutation-results.jsonl")
new_p = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, "mutation-results-reverify.jsonl")
old = {json.loads(l)["id"]: json.loads(l) for l in open(old_p, encoding="utf-8")}
new = [json.loads(l) for l in open(new_p, encoding="utf-8")]
EQ = {"PF06-12", "PF08-04"}
S17 = {"PF10-07", "PF10-09", "PF10-10", "PF10-12", "PF10-14", "PF10-19", "PF20-03", "PF20-10", "PF20-14", "PF07-06",
       "PF08-01", "OMS-01", "OMS-15", "OMS-18", "CON-04", "CON-08", "CON-09"}
def res(r, base):
    if r["result"] == "KILLED": return "杀死"
    if r["result"] == "SURVIVED": return "存活（等价）" if base in EQ else "**存活**"
    return r["result"]
for r in new:
    mid = r["id"]
    base = mid[:-1] if mid.startswith("PF10-10") else mid
    o = old.get(base)
    first = "—" if o is None else {"KILLED": "杀死", "SURVIVED": "存活"}.get(o["result"], o["result"])
    if base in EQ and first == "存活": first = "存活（等价）"
    desc = r["desc"].replace("|", "｜")
    ex = (r.get("failed") or [""])[0]
    print(f"| M:{mid}{' ★' if base in S17 else ''} | {r['module']} | `{r['file'].split('/')[-1]}` | {desc} | {first} | {res(r, base)} | {len(r.get('failed', []))} | {ex} |")
