#!/usr/bin/env python3
"""read the reference project.json scripts into readable pseudocode."""
import json
import sys
import zipfile


def dump_target(target, out):
    b = target["blocks"]
    proto_args = {}
    for k, v in b.items():
        if isinstance(v, dict) and v.get("opcode") == "procedures_prototype":
            mut = v.get("mutation", {})
            pc = mut.get("proccode", "")
            aids = json.loads(mut.get("argumentids", "[]"))
            anames = json.loads(mut.get("argumentnames", "[]"))
            proto_args[pc] = list(zip(aids, anames))

    def fmt_input(inp):
        if not isinstance(inp, list) or len(inp) < 2:
            return str(inp)
        val = inp[1]
        if isinstance(val, list):
            if val[0] in (4, 5, 6, 7, 8, 10):
                return repr(val[1])
            if val[0] in (11, 12, 13):
                return f"${val[1]}"
            return str(val)
        if isinstance(val, str) and val in b:
            return expr(val)
        return str(val)

    def expr(k):
        if not isinstance(k, str) or k not in b:
            return str(k)
        v = b[k]
        if not isinstance(v, dict):
            return str(v)
        op = v["opcode"]
        fields = {fn: fv[0] for fn, fv in v.get("fields", {}).items()}
        inputs = {in_name: fmt_input(in_val) for in_name, in_val in v.get("inputs", {}).items()}
        if op in ("argument_reporter_string_number", "argument_reporter_boolean"):
            return f"@{fields.get('VALUE')}"
        if op == "operator_add":
            return f"({inputs.get('NUM1')} + {inputs.get('NUM2')})"
        if op == "operator_subtract":
            return f"({inputs.get('NUM1')} - {inputs.get('NUM2')})"
        if op == "operator_multiply":
            return f"({inputs.get('NUM1')} * {inputs.get('NUM2')})"
        if op == "operator_divide":
            return f"({inputs.get('NUM1')} / {inputs.get('NUM2')})"
        if op == "operator_equals":
            return f"({inputs.get('OPERAND1')} == {inputs.get('OPERAND2')})"
        if op == "operator_lt":
            return f"({inputs.get('OPERAND1')} < {inputs.get('OPERAND2')})"
        if op == "operator_gt":
            return f"({inputs.get('OPERAND1')} > {inputs.get('OPERAND2')})"
        if op == "operator_and":
            return f"({inputs.get('OPERAND1')} AND {inputs.get('OPERAND2')})"
        if op == "operator_or":
            return f"({inputs.get('OPERAND1')} OR {inputs.get('OPERAND2')})"
        if op == "operator_not":
            return f"NOT({inputs.get('OPERAND')})"
        if op == "operator_join":
            return f"join({inputs.get('STRING1')}, {inputs.get('STRING2')})"
        if op == "operator_round":
            return f"round({inputs.get('NUM')})"
        if op == "operator_mathop":
            return f"{fields.get('OPERATOR')}({inputs.get('NUM')})"
        if op == "data_itemoflist":
            return f"{fields.get('LIST')}[{inputs.get('INDEX')}]"
        if op == "data_itemnumoflist":
            return f"index_of({fields.get('LIST')}, {inputs.get('ITEM')})"
        if op == "data_lengthoflist":
            return f"len({fields.get('LIST')})"
        if op == "data_listcontainsitem":
            return f"contains({fields.get('LIST')}, {inputs.get('ITEM')})"
        if op.startswith("operator_"):
            return f"{op[9:]}({', '.join(f'{k}={v}' for k,v in inputs.items())}{', ' + str(fields) if fields else ''})"
        if op.startswith("data_"):
            return f"{op[5:]}({fields.get('VARIABLE') or fields.get('LIST')}, {', '.join(f'{k}={v}' for k,v in inputs.items())})"
        return f"{op}({fields}, {inputs})"

    def walk(curr, indent=0):
        while isinstance(curr, str) and curr in b:
            node = b[curr]
            if not isinstance(node, dict):
                break
            op = node["opcode"]
            fields = {fn: fv[0] for fn, fv in node.get("fields", {}).items()}
            inp = node.get("inputs", {})
            pad = "  " * indent
            if op == "control_if":
                out.write(f"{pad}IF {fmt_input(inp.get('CONDITION'))}:\n")
                if "SUBSTACK" in inp:
                    walk(inp["SUBSTACK"][1], indent + 1)
            elif op == "control_if_else":
                out.write(f"{pad}IF {fmt_input(inp.get('CONDITION'))}:\n")
                if "SUBSTACK" in inp:
                    walk(inp["SUBSTACK"][1], indent + 1)
                out.write(f"{pad}ELSE:\n")
                if "SUBSTACK2" in inp:
                    walk(inp["SUBSTACK2"][1], indent + 1)
            elif op == "control_repeat_until":
                out.write(f"{pad}REPEAT_UNTIL {fmt_input(inp.get('CONDITION'))}:\n")
                if "SUBSTACK" in inp:
                    walk(inp["SUBSTACK"][1], indent + 1)
            elif op == "control_repeat":
                out.write(f"{pad}REPEAT {fmt_input(inp.get('TIMES'))}:\n")
                if "SUBSTACK" in inp:
                    walk(inp["SUBSTACK"][1], indent + 1)
            elif op == "control_forever":
                out.write(f"{pad}FOREVER:\n")
                if "SUBSTACK" in inp:
                    walk(inp["SUBSTACK"][1], indent + 1)
            elif op == "procedures_call":
                pc = node["mutation"]["proccode"]
                arg_pairs = proto_args.get(pc, [])
                if arg_pairs:
                    cargs = [f"{aname}={fmt_input(inp.get(aid))}" for aid, aname in arg_pairs]
                else:
                    cargs = [f"{k}={fmt_input(v)}" for k, v in inp.items()]
                out.write(f"{pad}CALL {pc} ({', '.join(cargs)})\n")
            elif op == "data_setvariableto":
                out.write(f"{pad}${fields.get('VARIABLE')} = {fmt_input(inp.get('VALUE'))}\n")
            elif op == "data_changevariableby":
                out.write(f"{pad}${fields.get('VARIABLE')} += {fmt_input(inp.get('VALUE'))}\n")
            elif op == "data_addtolist":
                out.write(f"{pad}append({fields.get('LIST')}, {fmt_input(inp.get('ITEM'))})\n")
            elif op == "data_deleteoflist":
                out.write(f"{pad}delete({fields.get('LIST')}[{fmt_input(inp.get('INDEX'))}])\n")
            elif op == "data_deletealloflist":
                out.write(f"{pad}clear({fields.get('LIST')})\n")
            elif op == "data_replaceitemoflist":
                out.write(f"{pad}{fields.get('LIST')}[{fmt_input(inp.get('INDEX'))}] = {fmt_input(inp.get('ITEM'))}\n")
            else:
                in_s = {k: fmt_input(v) for k, v in inp.items() if k not in ("SUBSTACK", "SUBSTACK2")}
                out.write(f"{pad}{op} {fields} {in_s}\n")
            curr = node.get("next")

    out.write(f"########## TARGET: {target['name']} ##########\n")
    for k, v in b.items():
        if not isinstance(v, dict):
            continue
        if v["opcode"] == "procedures_definition":
            proto = b[v["inputs"]["custom_block"][1]]
            name = proto["mutation"]["proccode"]
            args = json.loads(proto["mutation"]["argumentnames"])
            out.write(f"\n=== PROC: {name} {args} ===\n")
            walk(v.get("next"), 1)
        elif v.get("topLevel") and (v["opcode"].startswith("event_") or
                                    v["opcode"] == "control_start_as_clone"):
            fields = {fn: fv[0] for fn, fv in v.get("fields", {}).items()}
            out.write(f"\n=== EVENT: {v['opcode']} {fields} ===\n")
            walk(v.get("next"), 1)


def main():
    project = sys.argv[1] if len(sys.argv) > 1 else "the reference project"
    target_filter = sys.argv[2] if len(sys.argv) > 2 else None
    with zipfile.ZipFile(project) as z:
        project = json.loads(z.read("project.json"))
    for t in project["targets"]:
        if target_filter and t["name"] != target_filter:
            continue
        dump_target(t, sys.stdout)


if __name__ == "__main__":
    main()
