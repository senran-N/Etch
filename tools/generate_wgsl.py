"""Regenerate WebGPU shader sources from Etch HLSL with DXC and Naga."""
import argparse
import hashlib
from pathlib import Path
import re
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--dxc", default="dxc")
parser.add_argument("--naga", default="naga")
parser.add_argument("--check", action="store_true", help="compare the regenerated shaders without writing to the checkout")
args = parser.parse_args()
source = Path(__file__).resolve().parents[1] / "shaders"
out = source / "wgsl"
if not args.check:
    out.mkdir(exist_ok=True)
stale = []
stages = {
    name: ("vs", "ps") for name in ("quad", "slug", "subpixel", "image", "fx", "kawase")
}
# The built-in renderer needs these six complete shader pairs.
with tempfile.TemporaryDirectory() as scratch:
    workspace = Path(scratch)
    (workspace / "etch_common.hlsli").write_bytes((source / "etch_common.hlsli").read_bytes())
    for name, shader_stages in stages.items():
        content = (source / f"etch_{name}.hlsl").read_text(encoding="utf-8")
        common = (source / "etch_common.hlsli").read_text(encoding="utf-8") if '"etch_common.hlsli"' in content else ""
        digest = hashlib.sha256((content + common).encode("utf-8")).hexdigest()
        paired = re.compile(r"ETCH_(?:KAWASE_)?COMBINED_SAMPLER\((\d+)\)(\s+)(Texture2D|SamplerState)")
        count = 1 + max((int(m[1]) for m in paired.finditer(content)), default=-1)
        # SDL WebGPU assigns each sampled texture two consecutive bindings.
        content = paired.sub(lambda m: f"[[vk::binding({2 * int(m[1]) + (m[3] == 'SamplerState')}, 2)]]{m[2]}{m[3]}", content)
        content = re.sub(r"ETCH_FRAG_STORAGE\((\d+)\)", lambda m: f"[[vk::binding({int(m[1]) + count}, 2)]]", content)
        input_file = workspace / f"etch_{name}.hlsl"
        input_file.write_text(content, encoding="utf-8")
        for stage in shader_stages:
            base = f"etch_{name}_{stage}"
            subprocess.run([args.dxc, "-DETCH_WGSL_NATIVE_HALF=1", "-spirv", "-T", f"{stage}_6_0", "-E", f"{stage}_main",
                            "-Fo", f"{base}.spv", input_file.name], cwd=workspace, check=True)
            subprocess.run([args.naga, "--keep-coordinate-space", f"{base}.spv", f"{base}.wgsl"],
                           cwd=workspace, check=True)
            output = (workspace / f"{base}.wgsl").read_text(encoding="utf-8")
            lines = "\n".join(line.rstrip() for line in output.splitlines()).rstrip()
            target = out / f"{base}.wgsl"
            generated = f"// HLSL source SHA-256 {digest}\n{lines}\n".encode("utf-8")
            if args.check:
                if not target.is_file() or target.read_bytes() != generated:
                    stale.append(target.name)
            else:
                target.write_bytes(generated)
if stale:
    raise SystemExit("Stale generated WGSL: " + ", ".join(stale))
