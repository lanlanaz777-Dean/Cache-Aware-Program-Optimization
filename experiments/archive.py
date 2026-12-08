"""Import earlier experiments from the shipped raw files; never expand medians into samples."""
import re
from records import cache_events, deriche_lines, row

def historical(exp, root):
    raw = exp / "raw"
    def src(p):
        return p.relative_to(exp).as_posix()
    def counts(group,alg,variant,w,h,p,names,lines=None):
        return row(group,alg,variant,w,h,"kernel","cache_counts",src(p),calls_per_sample=1,
                   **cache_events(p,names,lines))

    for dim in (512,544):
        baseline = raw/f"cachegrind.out.rotate-{dim}"
        yield counts("rotate_baseline","rotate","original",dim,dim,baseline,{"kernels.c"})
        for tag,variant,filename in [("original","original","kernels.c"),
                                     ("block16","block16","rotate_block16.c")]:
            p=raw/"rotate-block16"/f"cachegrind.out.{tag}-{dim}"
            yield counts("rotate_block16","rotate",variant,dim,dim,p,{filename})
    p=raw/"rotate-square-sweep.txt"
    for line in p.read_text().splitlines():
        if not line[:1].isdigit(): continue
        dim,side,dr,mr,dw,mw,llr,llw,n,rate,_=line.split()
        item=row("square_sweep","rotate","square_tile",dim,dim,"kernel","cache_counts",src(p),
                 block_side=side,calls_per_sample=1,Dr=dr,D1mr=mr,Dw=dw,D1mw=mw,DLmr=llr,DLmw=llw)
        if item["D1_misses"]!=int(n) or abs(float(item["D1_miss_pct"])-float(rate))>1e-6:
            raise ValueError("Rotate sweep counters do not reconcile.")
        yield item
    p=raw/"cachegrind.out.deriche"
    yield counts("deriche_baseline","deriche","original",192,128,p,{"deriche.c"},
                 deriche_lines(root/"tests/reference/deriche_original.c"))

    for group,include in [("smooth-sliding","smooth_sliding.inc"),("smooth-row-pair","smooth_row_pair.inc"),
                          ("smooth-simd","smooth_sse2.inc")]:
        folder=raw/group
        for p in sorted(folder.glob("cachegrind.out.*")):
            variant,dim=p.name.split(".")[-1].rsplit("-",1)
            yield counts(group,"smooth",variant,dim,dim,p,{"kernels.c",include,"smooth_sliding.inc"})
        p=folder/"results.txt"
        dim=0; variant=None
        for i,line in enumerate(p.read_text().splitlines(),1):
            if line.startswith("SIZE "):
                dim=int(line.split()[1])
            elif re.match(r"^(?:\d+ )?\w+: .*\bmedian_ms=",line):
                parts=line.split(":",1)[0].split()
                if len(parts)==2: dim=int(parts[0])
                variant=parts[-1]
            elif re.match(r"^(native samples \(ms\):|samples\(ms\):?) ",line):
                if not dim or not variant: raise ValueError(f"Missing sample header in {p}:{i}")
                vals=line.split(")")[1].lstrip(": ").split(", ")
                for n,v in enumerate(vals,1):
                    yield row(group,"smooth",variant,dim,dim,"kernel","sample",f"{src(p)}:{i}",
                              sample=n,calls_per_sample=8,elapsed_ms=v)
                variant=None

    p=raw/"deriche-whole/results.txt"
    section=None
    for i,line in enumerate(p.read_text().splitlines(),1):
        link=f"{src(p)}:{i}"
        if line.startswith("SMALL finalists:"): section="finalists"; continue
        if line.startswith("MEDIUM selected:"): section="medium"; continue
        if line.startswith("SMALL end-to-end"): section="unbuffered"; continue
        if line.startswith("SMALL screening:"): section="screen"; continue
        if line.startswith("Buffered-output test:"): section="buffer"; continue
        if not line.strip(): continue
        if section in ("finalists","screen","medium") and re.fullmatch(r"\w+(?: [\d.]+)+",line):
            name,*vals=line.split()
            size=(720,480) if section=="medium" else (192,128)
            rounds,reps={"medium":(13,8),"finalists":(33,64),"screen":(7,32)}[section]
            for stat,value in zip(("median","p25","p75"),vals):
                yield row("deriche_"+section,"deriche",name,*size,"kernel",stat,link,
                          sample_count=rounds,calls_per_sample=reps,elapsed_ms=format(float(value)/1000,".9g"))
        elif section=="unbuffered":
            m=re.fullmatch(r"(\w+) ([\d.]+) ms; D1mr=(\d+) D1mw=(\d+)",line)
            if m:
                name,ms,mr,mw=m.groups()
                yield row("deriche_whole","deriche",name,192,128,"process_with_dump","median",link,
                          sample_count=41,calls_per_sample=1,elapsed_ms=ms)
                yield row("deriche_whole","deriche",name,192,128,"kernel","cache_counts",link,
                          calls_per_sample=1,D1mr=mr,D1mw=mw)
        elif section=="buffer":
            m=re.fullmatch(r"screen (\w+) ([\d.]+) ms",line)
            if m:
                yield row("output_screen","deriche",m[1],192,128,"process_with_dump","median",link,
                          sample_count=13,calls_per_sample=1,elapsed_ms=m[2])
            m=re.fullmatch(r"final (\w+): median ([\d.]+) ms; IQR ([\d.]+)\.\.([\d.]+) ms",line)
            if m:
                for stat,val in zip(("median","p25","p75"),m.groups()[1:]):
                    yield row("output_final","deriche",m[1],192,128,"process_with_dump",stat,link,
                              sample_count=41,calls_per_sample=1,elapsed_ms=val)
