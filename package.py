# SPDX-License-Identifier: GPL-2.0-or-later
"""Package the Fast source and Dwarf bundle with stable file dates."""
import gzip
import hashlib
import io
from pathlib import Path
import tarfile
import zipfile

out = Path("downloads")
out.mkdir(exist_ok=True)
bundle = Path("build/lv2/ShimmizitaFast.lv2")
binary = out / "ShimmizitaFast-Dwarf.tar.gz"
source = out / "ShimmizitaFast-source.zip"
payload = io.BytesIO()
with tarfile.open(fileobj=payload, mode="w", format=tarfile.GNU_FORMAT) as tar:
    paths = [*bundle.rglob("*"), Path("NOTICE.md"), Path("LV2-NOTICE.txt")]
    for f in sorted(paths):
        if f.is_file() and f.suffix not in (".pyc", ".pyo"):
            name = f.name if f.parent == Path(".") else f.relative_to(bundle)
            item = tarfile.TarInfo(f"{bundle.name}/{name}")
            data = f.read_bytes()
            item.size = len(data)
            item.mode = 0o755 if f.suffix == ".so" else 0o644
            tar.addfile(item, io.BytesIO(data))
binary.write_bytes(gzip.compress(payload.getvalue(), compresslevel=9, mtime=0))
with zipfile.ZipFile(source, "w") as archive:
    for folder in ("include", "src", "tests", "upstream", "lv2", "results", "."):
        for f in sorted(Path(folder).glob("*" if folder == "." else "**/*")):
            if folder == "." and f.name not in {"compile.sh", "package.py", "COPYING", "NOTICE.md",
                                                    "README.md", "LV2-NOTICE.txt", "RELEASE.md"}:
                continue
            if not f.is_file() or "__pycache__" in f.parts or f.name.startswith("."):
                continue
            entry = zipfile.ZipInfo("Shimmizita-Fast/" + f.as_posix(), (2026, 12, 18, 0, 0, 0))
            entry.create_system = 3
            entry.external_attr = (0o100755 if f.suffix == ".sh" else 0o100644) << 16
            archive.writestr(entry, f.read_bytes(), compress_type=zipfile.ZIP_DEFLATED)
(out / "SHA256SUMS").write_text("".join(
    hashlib.sha256(f.read_bytes()).hexdigest() + "  " + f.name + "\n" for f in [binary, source]))
