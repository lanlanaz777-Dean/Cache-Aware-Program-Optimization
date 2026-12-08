"""Common row schema and Cachegrind event decoding for the course datasets."""
from pathlib import Path
import re

EVENTS = ("Ir", "Dr", "D1mr", "Dw", "D1mw", "DLmr", "DLmw")
FIELDS = ("origin", "experiment", "algorithm", "variant", "width", "height", "block_side",
          "scope", "statistic", "sample", "sample_count", "calls_per_sample", "elapsed_ms",
          *EVENTS, "D1_misses", "D1_miss_pct", "source")

def row(experiment, algorithm, variant, w, h, scope, statistic, source, **values):
    result = dict(experiment=experiment, algorithm=algorithm, variant=variant,
                  width=w, height=h, scope=scope, statistic=statistic, source=str(source))
    result.update(values)
    if "D1mr" in result and "D1mw" in result:
        result["D1_misses"] = int(result["D1mr"]) + int(result["D1mw"])
        if "Dr" in result and "Dw" in result:
            denominator = int(result["Dr"]) + int(result["Dw"])
            if denominator:
                result["D1_miss_pct"] = f"{100*result['D1_misses']/denominator:.8f}"
    return result

def deriche_lines(source):
    # A commented copy of the old kernel is retained in the submission.
    text = re.sub(r"/\*.*?\*/", lambda m: "\n"*m.group().count("\n"),
                  source.read_text(encoding="utf-8"), flags=re.S)
    lines = text.splitlines()
    begin = next(i for i,s in enumerate(lines,1) if re.search(r"\bvoid\s+kernel_deriche\s*\(",s))
    end = next(i for i,s in enumerate(lines,1) if i >= begin and s.strip()=="#pragma endscop")
    return begin, end+1

def cache_events(profile, source_names, lines=None):
    """Sum a source-line range or whole kernel symbols (including inlined headers)."""
    entries = []
    file = function = ""
    names = []
    for line in profile.read_text(encoding="utf-8").splitlines():
        if line.startswith("events:"):
            names = line.split()[1:]
        elif line.startswith("fl="):
            file, function = Path(line[3:]).name, ""
        elif line.startswith("fn="):
            function = line[3:]
        elif line and line[0].isdigit():
            pos, *values = map(int, line.split())
            if len(values) != len(names):
                raise ValueError(f"Unexpected Cachegrind record: {profile}, {line}")
            entries.append((file,function,pos,values))
    symbols = {f for src,f,_,_ in entries if src in source_names}
    idx = {key:names.index(key) for key in EVENTS}
    total = dict.fromkeys(EVENTS,0)
    for src,fn,pos,values in entries:
        selected = (src in source_names and lines[0]<=pos<=lines[1]) if lines else fn in symbols
        if selected:
            for key,i in idx.items():
                total[key] += values[i]
    if not total["Dr"] or not total["Dw"]:
        raise ValueError(f"No kernel data found in {profile} for {source_names}.")
    return total
