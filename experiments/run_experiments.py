"""Rebuild the baseline and submitted kernels, measure them and write the course CSV."""
import argparse
import csv
import math
import os
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile
import time

from archive import historical
from records import FIELDS, cache_events, deriche_lines, row

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
ROUNDS = 11

def command(args, **kwargs):
    p = subprocess.run(args, **kwargs)
    if p.returncode:
        detail = p.stderr.decode(errors="replace")[-1600:] if isinstance(p.stderr, bytes) else ""
        raise RuntimeError(f"{args[0]} failed ({p.returncode}): {detail}")
    return p

def compile_c(args):
    command(["gcc", "-O2", "-g", *args], stderr=subprocess.PIPE)

def output(args):
    return command(args, stdout=subprocess.PIPE, stderr=subprocess.PIPE).stdout

def profiling(args, tmp, sources, lines=None):
    log = tmp/"valgrind.log"
    profile = tmp/"cachegrind.out"
    cmd = ["valgrind","--tool=cachegrind","--cache-sim=yes","--D1=32768,8,64",
           "--LL=8388608,16,64","--log-file="+str(log),"--cachegrind-out-file="+str(profile),*args]
    p = subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    if p.returncode:
        raise RuntimeError(f"Cachegrind failed ({p.returncode}): "+log.read_text()[-1600:])
    return cache_events(profile,sources,lines)

def timings(algorithm, w, h, variants, scope, reps, source, measure):
    samples = {key:[] for key in variants}
    names = list(variants)
    for i in range(ROUNDS):
        # Rotate the start and reverse alternate cycles for balanced comparisons.
        offset = i % len(names)
        order = names[offset:] + names[:offset]
        if (i // len(names)) % 2: order = list(reversed(order))
        for name in order:
            ms = measure(variants[name])
            if not math.isfinite(ms) or ms<=0: raise ValueError(f"Invalid timing for {name}: {ms}")
            samples[name].append(ms)
            yield row("main",algorithm,name,w,h,scope,"sample",source,
                      sample=i+1,calls_per_sample=reps,elapsed_ms=f"{ms:.9f}")
    for key,values in samples.items():
        yield row("main",algorithm,key,w,h,scope,"median",source,sample_count=ROUNDS,
                  calls_per_sample=reps,elapsed_ms=f"{statistics.median(values):.9f}")

def native(args):
    return float(output(args))

def test_perflab(src, tmp):
    exe = tmp/"perflab"
    compile_c(["-m32","-std=c11","-I",src,HERE/"bench_perflab.c",src/"kernels.c","-o",exe])
    for alg in ("rotate","smooth"):
        for dim in (512,544):
            variants={"original":[exe,"naive_"+alg,str(dim)],"optimized":[exe,alg,str(dim)]}
            ref=output([*variants["original"],"dump","1"])
            actual=output([*variants["optimized"],"dump","1"])
            if len(ref)!=dim*dim*6 or ref!=actual:
                raise ValueError(f"{alg} {dim}: RGB arrays differ (or unexpected length).")
            for name,cmd in variants.items():
                events=profiling([*cmd,"profile","1"],tmp,{"kernels.c"})
                yield row("main",alg,name,dim,dim,"kernel","cache_counts","bench_perflab.c",
                          calls_per_sample=1,**events)
            yield from timings(alg,dim,dim,variants,"kernel",8,"bench_perflab.c",
                               lambda cmd:native([*cmd,"time","8"]))
            print(f"  {alg} {dim}x{dim} verified and measured",flush=True)

def test_deriche(poly, tmp):
    headers=poly/"medley"/"deriche"
    utilities=poly/"utilities"
    sources={"original":ROOT/"tests/reference/deriche_original.c","optimized":headers/"deriche.c"}
    for dataset,w,h,reps in [("SMALL",192,128,64),("MEDIUM",720,480,8)]:
        opts=["-D"+dataset+"_DATASET","-I",utilities,"-I",headers]
        ordinary={}; timers={}
        for name,src in sources.items():
            exe=tmp/("program_"+name)
            compile_c([*opts,"-DPOLYBENCH_DUMP_ARRAYS",utilities/"polybench.c",src,"-lm","-o",exe])
            ordinary[name]=exe
            timer=tmp/("timer_"+name)
            # Quoting here is part of the C preprocessor string, not shell quoting.
            source_define = '-DDER_SOURCE="' + str(src).replace('\\','\\\\').replace('"','\\"') + '"'
            options=["-DORIGINAL_DERICHE"] if name=="original" else []
            compile_c([*opts,source_define,*options,utilities/"polybench.c",
                       HERE/"bench_deriche.c","-lm","-o",timer])
            timers[name]=timer

        ref=output([timers["original"],"0"])
        got=output([timers["optimized"],"0"])
        if len(ref)!=4*w*h or ref!=got:
            raise ValueError(f"Deriche {w}x{h}: full-precision float arrays differ.")
        for name,exe in ordinary.items():
            src=sources[name]
            events=profiling([exe],tmp,{src.name},deriche_lines(src))
            yield row("main","deriche",name,w,h,"kernel","cache_counts",src.name,
                      calls_per_sample=1,**events)
        yield from timings("deriche",w,h,timers,"kernel",reps,"bench_deriche.c",
                           lambda exe:native([exe,str(reps)]))

        if dataset=="SMALL":
            # Isolate the kernel changes from redirected-output buffering.
            shim=tmp/"no_buffer.c"
            shim.write_text("#include <stdio.h>\n"
                            "int __wrap_setvbuf(FILE *s,char *b,int m,size_t n) {\n"
                            "  (void)s; (void)b; (void)m; (void)n; return 0;\n}\n",
                            encoding="ascii")
            exe=tmp/"opt_default_stderr"
            compile_c([*opts,"-DPOLYBENCH_DUMP_ARRAYS",utilities/"polybench.c",sources["optimized"],
                       shim,"-Wl,--wrap=setvbuf","-lm","-o",exe])
            programs={**ordinary,"optimized_default_stderr":exe}
            reference=(ROOT/"tests/reference/out_base.txt").read_bytes()
            path=tmp/"output.txt"
            def end_to_end(binary):
                with path.open("wb") as stream:
                    start=time.perf_counter_ns()
                    command([binary],stdout=subprocess.DEVNULL,stderr=stream)
                    elapsed=(time.perf_counter_ns()-start)/1e6
                return elapsed
            for binary in programs.values():
                end_to_end(binary)
                if path.read_bytes()!=reference:
                    raise ValueError(f"Printed Deriche output mismatch: {binary.name}")
            yield from timings("deriche",w,h,programs,"process_with_dump",1,
                               "official main; stderr to WSL temporary file",end_to_end)
        print(f"  deriche {w}x{h} verified and measured",flush=True)

def validate(records):
    required={"origin","experiment","algorithm","variant","width","height","scope","statistic","source"}
    for record in records:
        if any(not record.get(k) for k in required) or set(record)-set(FIELDS):
            raise ValueError(f"Incomplete/unknown CSV fields: {record}")
        if record["statistic"]=="cache_counts":
            if int(record["D1_misses"])!=int(record["D1mr"])+int(record["D1mw"]):
                raise ValueError("Inconsistent cache counters")
        elif not math.isfinite(float(record["elapsed_ms"])) or float(record["elapsed_ms"])<=0:
            raise ValueError(f"Invalid elapsed time: {record}")

def write_csv(dest, records):
    dest=dest.resolve()
    # Prevent a mistyped output option from replacing a script or input fixture.
    if dest.suffix.lower()!=".csv": raise ValueError("--output must name a .csv file")
    with tempfile.NamedTemporaryFile(mode="w",encoding="utf-8",newline="",dir=dest.parent,
                                     prefix="."+dest.name+".",delete=False) as f:
        path=Path(f.name)
        try:
            writer=csv.DictWriter(f,fieldnames=FIELDS,lineterminator="\n")
            writer.writeheader()
            writer.writerows(records)
        except BaseException:
            path.unlink(missing_ok=True)
            raise
    try:
        with path.open(encoding="utf-8",newline="") as f:
            reader=csv.DictReader(f)
            if tuple(reader.fieldnames or ())!=FIELDS or sum(1 for _ in reader)!=len(records):
                raise ValueError("Saved CSV did not round-trip")
        os.replace(path,dest)
    finally:
        path.unlink(missing_ok=True)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",type=Path,default=HERE/"results.csv",help="output CSV path")
    dest=parser.parse_args().output
    if not dest.parent.is_dir() or dest.suffix.lower()!=".csv":
        parser.error("--output must name a CSV in an existing directory")
    if (ROOT/"src").is_dir():
        lab,poly=ROOT/"src/perflab",ROOT/"src/polybench"
        if (poly / "polybench-c-4.2.1-beta").is_dir():
            poly = poly / "polybench-c-4.2.1-beta"
    else:
        lab,poly=ROOT,ROOT/"polybench-c-4.2.1-beta"
    os.environ["LC_ALL"]="C"
    cpu=min(os.sched_getaffinity(0))
    os.sched_setaffinity(0,{cpu})
    print(f"GCC {output(['gcc','-dumpfullversion']).decode().strip()}, "
          f"{output(['valgrind','--version']).decode().strip()}, logical CPU {cpu}",flush=True)
    archived=[dict(origin="archived",**r) for r in historical(HERE,ROOT)]
    with tempfile.TemporaryDirectory(prefix="p2-experiments-") as tmpdir:
        tmp=Path(tmpdir)
        measured=[dict(origin="this_run",**r) for r in test_perflab(lab,tmp)]
        measured.extend(dict(origin="this_run",**r) for r in test_deriche(poly,tmp))
    records=measured+archived
    validate(records)
    write_csv(dest,records)
    print(f"{dest}: {len(measured)} new and {len(archived)} archived rows.")

if __name__=="__main__":
    try:
        main()
    except (OSError,RuntimeError,ValueError,subprocess.CalledProcessError) as err:
        sys.exit(f"FAIL: {err}")
