"""Build and run the submitted C programs against correctness and edge cases."""
import math
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

TESTS = Path(__file__).resolve().parent
ROOT = TESTS.parent
REFERENCE = TESTS / "reference"


def run_driver(perflab, build):
    # Use the course Makefile and force a fresh build in temporary storage.
    copy = build / "perflab"
    copy.mkdir()
    for name in ("Makefile", "driver.c", "kernels.c", "defs.h", "config.h",
                 "clock.c", "clock.h", "fcyc.c", "fcyc.h"):
        shutil.copyfile(perflab / name, copy / name)
    subprocess.run(["make", "-s", "driver"], cwd=copy, check=True)
    def invoke(executable):
        return subprocess.run([executable, "-t"], stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, text=True, cwd=copy)

    p = invoke(copy / "driver")
    if (p.returncode == 1 and p.stdout.rstrip().endswith("Fatal Error: Non-positive CPE value...")
            and "failed correctness" not in p.stdout):
        # WSL can overcompensate timer interrupts. The fallback changes only the
        # timing mode; the course's image checks and all test sizes still run.
        print("  NOTE non-positive compensated CPE; retrying course driver with raw cycles")
        wrapper = build / "raw_cycles.c"
        wrapper.write_text("void __real_set_fcyc_compensate(int);\n"
                           "void __wrap_set_fcyc_compensate(int ignored) {\n"
                           "    (void)ignored; __real_set_fcyc_compensate(0);\n"
                           "}\n", encoding="ascii")
        raw_driver = build / "driver_raw_cycles"
        subprocess.run(["gcc", "-m32", "-Wl,--wrap=set_fcyc_compensate", wrapper,
                        "driver.o", "kernels.o", "fcyc.o", "clock.o", "-lm", "-o", raw_driver],
                       cwd=copy, check=True)
        p = invoke(raw_driver)
    # The course driver can report a bad kernel without returning a failing status.
    if (p.returncode or "failed correctness" in p.stdout or "Error:" in p.stdout
            or "Rotate: Version =" not in p.stdout or "Smooth: Version =" not in p.stdout
            or "Summary of Your Best Scores:" not in p.stdout):
        raise ValueError("course driver failed:\n" + p.stdout)
    print("  PASS course driver -t")
    return copy / "kernels.o"


def test_perflab(perflab, build):
    kernel_object = run_driver(perflab, build)
    test = build / "test_perflab"
    subprocess.run(["gcc", "-m32", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                    "-I", perflab, TESTS / "test_perflab.c", kernel_object, "-o", test],
                   check=True)
    subprocess.run([test], check=True)


def run_deriche(src, exe, utilities, headers, flags):
    subprocess.run(["gcc", "-O2", "-I", utilities, "-I", headers,
                    "-DSMALL_DATASET", "-DPOLYBENCH_DUMP_ARRAYS", *flags,
                    utilities / "polybench.c", src, "-lm", "-o", exe], check=True)
    p = subprocess.run([exe], stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    if p.returncode:
        raise ValueError(f"{exe.name} failed ({p.returncode}): {p.stderr[-1000:]!r}")
    return p.stderr


def read_pixels(dump, count):
    lines = dump.splitlines()
    if (lines[:2] != [b"==BEGIN DUMP_ARRAYS==", b"begin dump: imgOut"]
            or lines[-2:] != [b"end   dump: imgOut", b"==END   DUMP_ARRAYS=="]):
        raise ValueError("incomplete or unexpected Deriche output")
    tokens = b" ".join(lines[2:-2]).split()
    if len(tokens) != count:
        raise ValueError(f"Deriche emitted {len(tokens)} values; expected {count}")
    return (float.fromhex(token.decode("ascii")) for token in tokens)


def test_deriche(polybench, build):
    headers = polybench / "medley" / "deriche"
    utils = polybench / "utilities"
    current = headers / "deriche.c"
    original = REFERENCE / "deriche_original.c"
    actual_exe, ref_exe = build / "deriche", build / "deriche_ref"

    dump = run_deriche(current, actual_exe, utils, headers, [])
    if dump != (REFERENCE / "out_base.txt").read_bytes():
        raise ValueError("192x128 SMALL dump differs from reference/out_base.txt")
    print("  PASS original SMALL output format and values (byte comparison)")

    # The normal PolyBench dump uses two decimal places. Request lossless hex
    # floats from both programs so small errors are observable before rounding.
    fmt = build / "hex_format.h"
    fmt.write_text('#include "deriche.h"\n#undef DATA_PRINTF_MODIFIER\n'
                   '#define DATA_PRINTF_MODIFIER "%a "\n', encoding="ascii")
    cases = [
        (1, 1, "float"), (1, 33, "float"), (17, 1, "float"), (7, 5, "float"),
        (15, 31, "float"), (16, 32, "float"), (17, 33, "float"),
        (192, 128, "float"), (197, 131, "double"), (720, 480, "float"),
    ]
    for w, h, dtype in cases:
        flags = [f"-DW={w}", f"-DH={h}", f"-DDATA_TYPE_IS_{dtype.upper()}", "-include", fmt]
        ref = run_deriche(original, ref_exe, utils, headers, flags)
        got = run_deriche(current, actual_exe, utils, headers, flags)
        atol, rtol = (1e-6, 1e-5) if dtype == "float" else (1e-12, 1e-10)
        for i, (x, y) in enumerate(zip(read_pixels(got, w*h), read_pixels(ref, w*h))):
            if not (math.isfinite(x) and math.isfinite(y)
                    and math.isclose(x, y, abs_tol=atol, rel_tol=rtol)):
                raise ValueError(f"Deriche {w}x{h} {dtype}, imgOut[{i//h}][{i%h}]: "
                                 f"got {x!r}, expected {y!r}")
        print(f"  PASS Deriche {w}x{h} {dtype}: {w*h} pixels")


def main():
    # Prefer the submission tree as a unit, so missing submitted files cannot
    # be masked by a second source tree in the same directory.
    if (ROOT / "src").is_dir():
        perflab = ROOT / "src" / "perflab"
        polybench = ROOT / "src" / "polybench"
        if (polybench / "polybench-c-4.2.1-beta").is_dir():
            polybench = polybench / "polybench-c-4.2.1-beta"
    else:
        perflab = ROOT
        polybench = ROOT / "polybench-c-4.2.1-beta"
    os.environ["LC_ALL"] = "C"
    with tempfile.TemporaryDirectory(prefix="p2-tests-") as tmp:
        build = Path(tmp)
        print("Performance Lab", flush=True)
        test_perflab(perflab, build)
        print("Deriche", flush=True)
        test_deriche(polybench, build)
    print("All tests passed.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(f"FAIL: {error}")
