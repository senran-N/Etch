"""CPU regression on both implementations of the actual HLSL half-bit helper. No GPU."""
import argparse
from pathlib import Path
import subprocess
import tempfile
import shutil

p = argparse.ArgumentParser(description=__doc__)
p.add_argument("--cxx", default="c++", help="C++20 compiler (or cl in a VS developer shell)")
args = p.parse_args()
compiler = shutil.which(args.cxx)
if not compiler:
    raise SystemExit("Missing requested compiler: " + args.cxx)
source = (Path(__file__).resolve().parents[1] / "shaders/etch_common.hlsli").read_text()
a = source.index("float unpack_f16_bits(uint h)")
b = source.index("float2 unpack_f16x2_custom", a)
helper = source[a:b]
# Compile the shader scalar function itself, not a second transcription of its branch logic.
# The Web intrinsic surrogate intentionally canonicalizes all NaNs, as a driver is allowed to.
preamble = r'''
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
using uint = uint32_t;
float asfloat(uint v) { return std::bit_cast<float>(v); }
uint asuint(float v) { return std::bit_cast<uint>(v); }
uint reference(uint h) {
    const uint e=(h>>10)&31, m=h&1023, sign=(h&32768)<<16;
    if(e==31) return sign|0x7f800000|(m<<13);
    const float value=e?std::ldexp(float(1024+m),int(e)-25):std::ldexp(float(m),-24);
    return sign|asuint(value);
}
float f16tof32(uint x) {
    const uint b=reference(x&65535);
    return asfloat((b&0x7fffffff)>0x7f800000?0x7fc00000:b);
}
'''
tail = r'''
int main() {
    for(uint h=0; h<65536; ++h) {
        if(asuint(stock::unpack_f16_bits(h))!=reference(h) ||
           asuint(web::unpack_f16_bits(h))!=reference(h)) {
           std::fprintf(stderr,"mismatch at half %04x\n",h); return 1;
        }
    }
    std::puts("PASS: all 65,536 half patterns per branch, including signed zero and NaN payloads.");
}
'''
with tempfile.TemporaryDirectory() as td:
    wd = Path(td)
    (wd/"probe.cpp").write_text(preamble + "\nnamespace stock {\n" + helper +
                                "\n}\n#define ETCH_WGSL_NATIVE_HALF 1\nnamespace web {\n" + helper + "\n}\n" + tail)
    exe = wd/"probe.exe"
    if Path(compiler).stem.lower() == "cl":
        flags = ["/nologo", "/std:c++20", "/O2", "/Fe:"+str(exe), "probe.cpp"]
    else:
        flags = ["-std=c++20", "-O2", "probe.cpp", "-o", str(exe)]
    subprocess.run([compiler, *flags], cwd=wd, check=True)
    subprocess.run([str(exe)], cwd=wd, check=True)

