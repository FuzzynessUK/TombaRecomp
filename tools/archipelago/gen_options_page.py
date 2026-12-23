"""Writes tools/archipelago/options_page/index.html, the GitHub Pages options page.

Reads the option classes in tomba_recomp/options.py (with ast: Archipelago is
not imported), the recommended values in Tomba!.yaml and the mod manifests, and
fills them into options_page/template.html. Run it again after changing any of
those, then copy index.html to the gh-pages branch.

    python -I tools/archipelago/gen_options_page.py
"""
import ast
import json
import os
import re
import sys
import tomllib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
WORLD = os.path.join(HERE, "tomba_recomp")
YAML = os.path.join(HERE, "Tomba!.yaml")
PAGE = os.path.join(HERE, "options_page")
GAME_NAME = __import__("json").load(open(os.path.join(WORLD, "archipelago.json"), encoding="utf-8"))["game"]
MOD_DIRS = [
    os.path.join(ROOT, "mods", "preloaded", "packages"),
    os.path.join(ROOT, "psxrecomp", "mods", "builtin", "packages"),
]

# ---------------------------------------------------------------- options

GROUPS = [
    ("Game Options", ["progression_balancing", "accessibility", "god_mode", "deathlink", "status_alteration"]),
    ("Open World", ["open_world", "open_world_exceptions"]),
    ("Start and Travel", ["start_with_baron", "start_with_parasol", "keep_blackjack", "warp_indoors",
                          "bell_warp", "fast_motocross_retry"]),
    ("Checks", ["cleared_event_rewards", "optional_randomized", "bonus_chests_randomized",
                "chick_randomized", "furious_tornado_randomized", "leaf_butterflies_randomized",
                "archipelago_sprites", "entrance_randomization"]),
    ("Requirements", ["chick_amount", "chicks_required", "bunk_flowers_required",
                      "leaf_butterflies_required", "leaf_butterfly_spawn_chance"]),
]

# Titles where the apworld's display_name reads badly on a form.
TITLES = {
    "deathlink": "Death Link",
    "keep_blackjack": "Keep Blackjack",
    "status_alteration": "Random Status Alteration",
    "fast_motocross_retry": "Faster Motocross Retry",
    "entrance_randomization": "Entrance Randomization",
    "optional_randomized": "Optional Items Randomized",
    "bonus_chests_randomized": "Bonus Chests Randomized",
    "chick_randomized": "Chicks Randomized",
    "furious_tornado_randomized": "Furious Tornado Randomized",
    "cleared_event_rewards": "Cleared Event Rewards",
    "chick_amount": "Chick Amount",
    "start_with_baron": "Start with Baron",
    "warp_indoors": "Warp Inside Buildings",
    "archipelago_sprites": "Archipelago Sprites",
    "leaf_butterflies_randomized": "Leaf Butterflies Randomized",
}


def literal(node):
    try:
        return ast.literal_eval(node)
    except Exception:
        return None


def read_classes(path):
    tree = ast.parse(open(path, encoding="utf-8").read())
    classes, fields = {}, []
    for node in tree.body:
        if not isinstance(node, ast.ClassDef):
            continue
        info = {"bases": [b.id for b in node.bases if isinstance(b, ast.Name)],
                "doc": ast.get_docstring(node) or "", "attrs": {}, "order": []}
        for item in node.body:
            if isinstance(item, ast.Assign) and isinstance(item.targets[0], ast.Name):
                name = item.targets[0].id
                info["attrs"][name] = literal(item.value)
                info["order"].append(name)
            elif isinstance(item, ast.AnnAssign) and isinstance(item.target, ast.Name):
                fields.append((item.target.id, item.annotation.id))
        classes[node.name] = info
    return classes, fields


def clean_doc(doc):
    lines = doc.strip("\n").split("\n")
    # Progression balancing carries a banner about mods: the page has a Mods tab.
    if lines and lines[0].startswith("===="):
        end = next((i for i in range(1, len(lines)) if lines[i].startswith("====")), -1)
        lines = lines[end + 1:]
    while lines and not lines[0].strip():
        lines.pop(0)
    return "\n".join(l.rstrip() for l in lines).strip()


def label(name):
    return name.replace("_", " ").capitalize()


def recommended(path):
    """The highest-weighted value of each option in the Tomba!: section."""
    values, key, best = {}, None, -1
    in_game = False
    for raw in open(path, encoding="utf-8"):
        line = raw.rstrip("\r\n")
        if line and not line.startswith((" ", "#")):
            in_game = line.strip() == GAME_NAME + ":"
            continue
        if not in_game:
            continue
        m = re.match(r"^  (\w+):\s*(.*)$", line)
        if m:
            key, best = m.group(1), -1
            rest = m.group(2).split("#")[0].strip()
            if rest:
                values[key] = rest
            continue
        s = line.strip()
        if key is None or not s or s.startswith("#"):
            continue
        if s == "[]":
            values[key] = []
            continue
        m = re.match(r"^(.+?):\s*(\d+(?:\.\d+)?)", s)
        if m and float(m.group(2)) > best:
            best = float(m.group(2))
            values[key] = m.group(1).strip().strip("'\"")
    return values


def build_options():
    classes, fields = read_classes(os.path.join(WORLD, "options.py"))
    rec = recommended(YAML)
    out = {}
    for key, cls in fields:
        c = classes[cls]
        a = c["attrs"]
        bases = c["bases"]
        o = {"key": key, "title": TITLES.get(key, a.get("display_name") or label(key)),
             "tip": clean_doc(c["doc"])}
        if "ProgressionBalancing" in bases:
            o.update(kind="range", min=0, max=99, default=50, title="Progression Balancing")
        elif "Range" in bases:
            o.update(kind="range", min=a["range_start"], max=a["range_end"], default=a.get("default", a["range_start"]))
        elif "Toggle" in bases or "DefaultOnToggle" in bases:
            o.update(kind="toggle", choices=[{"name": "false", "label": "Off"}, {"name": "true", "label": "On"}],
                     default="true" if "DefaultOnToggle" in bases else "false")
        elif "Choice" in bases:
            names = [n[len("option_"):] for n in c["order"] if n.startswith("option_")]
            o.update(kind="choice", choices=[{"name": n, "label": label(n)} for n in names])
            d = a.get("default", 0)
            o["default"] = names[d] if isinstance(d, int) else d
        elif "OptionSet" in bases:
            keys = a["valid_keys"]
            # In the order the docstring explains them.
            pos = {k: c["doc"].find('"' + k + '"') for k in keys}
            o.update(kind="set", choices=sorted(keys, key=lambda k: (pos[k] < 0, pos[k], k)), default=[])
        else:
            sys.exit(f"{key}: no idea what kind of option {cls} is")
        if key in rec:
            v = rec[key]
            if o["kind"] == "range":
                o["default"] = {"normal": 50, "disabled": 0, "extreme": 99}.get(v) if not str(v).isdigit() else int(v)
                if o["default"] is None:
                    sys.exit(f"{key}: can't read the recommended value {v!r}")
            elif o["kind"] == "set":
                o["default"] = list(v) if isinstance(v, list) else []
            else:
                o["default"] = str(v)
        out[key] = o
    out["accessibility"] = {
        "key": "accessibility", "title": "Accessibility", "kind": "choice",
        "choices": [{"name": "full", "label": "Full"}, {"name": "minimal", "label": "Minimal"}],
        "default": rec.get("accessibility", "full"),
        "tip": "Set rules for reachability of your items/locations.\n\n"
               "full: ensure everything can be reached and acquired.\n"
               "minimal: ensure what is needed to reach your goal can be acquired.",
    }
    options = []
    for g, (_, keys) in enumerate(GROUPS):
        for k in keys:
            o = out.pop(k)
            o["group"] = g
            options.append(o)
    if out:
        sys.exit("options with no group on the page: " + ", ".join(out))
    return options


# ---------------------------------------------------------------- mods

# What the README recommends for each mod feature: (feature id, setting, note).
MOD_PLAN = [
    ("Required", [("archipelago", "On", "The multiworld client. Connect from the launcher's Archipelago button.")]),
    ("Solo Play", [("solo-randomizer", "On to play solo", "Randomized seeds without a server: the launcher's Solo Randomizer button makes the seed, then start a New Game. An Archipelago connection takes over from it.")]),
    ("Recommended", [
        ("event-helper", "On", ""),
        ("fast-tomba", "On", "With every option on, including Fast cutscenes."),
        ("hold-skip-text", "On", ""),
        ("warp-anywhere", "On", "The YAML's Warp Inside Buildings does the same in an Archipelago game."),
        ("hybrid-controller", "On", ""),
        ("low-input-latency", "On", ""),
        ("low-latency-audio", "On (default)", ""),
        ("resident-assets", "On (default)", ""),
    ]),
    ("Your Choice", [
        ("widescreen", "Your choice", "Visual only."),
        ("hd-textures", "Your choice", "Visual only. No texture pack is included."),
        ("bezel", "Your choice", "Visual only."),
        ("skip-fmv", "Off", "Optional: Fast Tomba already skips the FMVs."),
    ]),
    ("Leave Off", [
        ("all-items", "Off", "Gives you every item: it breaks the randomizer."),
        ("all-warps", "Off", "Unlocks every warp spot: it breaks the randomizer."),
        ("warp-debug-menu", "Off", "Debugging only."),
        ("debug-server", "Off", "Debugging only. The built-in client does not need it."),
        ("recording", "Off", "Debugging only."),
        ("osd", "Off", "Debugging only."),
    ]),
]

# Option values the README asks for, where they differ from the default.
MOD_OPTION_PLAN = {("fast-tomba", "fast-cutscenes"): "true"}


def build_mods():
    features = {}
    for base in MOD_DIRS:
        if not os.path.isdir(base):
            continue
        for mod in sorted(os.listdir(base)):
            versions = sorted(os.listdir(os.path.join(base, mod)))
            path = os.path.join(base, mod, versions[-1], "manifest.toml")
            if not os.path.exists(path):
                continue
            m = tomllib.load(open(path, "rb"))
            for f in m.get("feature", []):
                opts = []
                for o in m.get("option", []):
                    if o.get("feature") != f["id"]:
                        continue
                    value = MOD_OPTION_PLAN.get((f["id"], o["id"]), str(o.get("default", "")))
                    if o.get("type") == "boolean":
                        shown = "On" if value == "true" else "Off"
                    elif o.get("type") == "choice":
                        shown = next((c.get("label", c["value"]) for c in o.get("choice", [])
                                      if c["value"] == value), value)
                        if value.lower() == "fit":
                            shown = "Fit to Window"
                    elif o["id"] == "target_ms":
                        shown = value + " ms"
                    else:
                        shown = value
                    opts.append({"label": o.get("label", o["id"]), "value": shown,
                                 "tip": o.get("description", "")})
                features[f["id"]] = {"name": f.get("name", f["id"]), "mod": m.get("name", m["id"]),
                                     "tip": f.get("description", "") or m.get("description", ""),
                                     "modTip": m.get("description", ""), "options": opts}
    groups = []
    for title, rows in MOD_PLAN:
        items = []
        for fid, setting, note in rows:
            if fid not in features:
                sys.exit(f"mod feature {fid} not found in the manifests")
            f = dict(features.pop(fid))
            f.update(setting=setting, note=note)
            items.append(f)
        groups.append({"title": title, "mods": items})
    return groups


# ---------------------------------------------------------------- the rest of the yaml

def tail_lines():
    """The Item & Location Options block of Tomba!.yaml, copied as it is."""
    lines = open(YAML, encoding="utf-8").read().split("\n")
    start = next(i for i, l in enumerate(lines) if "Item & Location Options" in l) - 1
    return [l.rstrip("\r") for l in lines[start:]]


def main():
    manifest = json.load(open(os.path.join(WORLD, "archipelago.json"), encoding="utf-8"))
    data = {
        "groups": [g for g, _ in GROUPS],
        "options": build_options(),
        "mods": build_mods(),
        "tail": tail_lines(),
        "worldVersion": manifest["world_version"],
        "apVersion": manifest["minimum_ap_version"],
        "game": manifest["game"],
    }
    template = open(os.path.join(PAGE, "template.html"), encoding="utf-8").read()
    blob = json.dumps(data, ensure_ascii=False, separators=(",", ":")).replace("</", "<\\/")
    html = template.replace("/*DATA*/null", blob).replace("{{WORLD_VERSION}}", manifest["world_version"])
    out = os.path.join(PAGE, "index.html")
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write(html)
    print(f"wrote {out}: {len(data['options'])} options, "
          f"{sum(len(g['mods']) for g in data['mods'])} mod features")


main()
