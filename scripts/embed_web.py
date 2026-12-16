"""Build a self-contained Vue page before PlatformIO scans the C++ sources."""
from pathlib import Path
import os
import shutil
import subprocess


def embed(root):
    frontend = root / "frontend"
    vite = frontend / "node_modules/vite/bin/vite.js"
    node = shutil.which("node")
    if not node:
        candidate = Path(os.environ.get("ProgramFiles", "")) / "nodejs/node.exe"
        if not candidate.is_file():
            raise RuntimeError("Install Node.js and restart PlatformIO.")
        node = str(candidate)
    if not vite.is_file():
        raise RuntimeError("Run npm install in frontend before building IcoDesk.")
    subprocess.run([node, str(vite), "build", "--mode", "firmware", "--outDir",
                    "dist-device", "--logLevel", "error"], cwd=frontend, check=True)
    data = (frontend / "dist-device/index.html.gz").read_bytes()
    print("IcoDesk web UI: %d bytes (gzip)" % len(data))
    header = root / "src/generated/ConfigPage.h"
    header.parent.mkdir(exist_ok=True)
    rows = [", ".join(map(str, data[i:i+24])) for i in range(0, len(data), 24)]
    content = ("#pragma once\nstatic const unsigned char configPage[] PROGMEM = {\n"
               + ",\n".join(rows) + "\n};\n")
    if not header.exists() or header.read_text() != content:
        header.write_text(content)


if "Import" in globals():
    Import("env")
    if not env.IsCleanTarget() and not env.IsIntegrationDump():
        embed(Path(env.subst("$PROJECT_DIR")))
else:
    embed(Path(__file__).resolve().parents[1])
