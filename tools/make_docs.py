"""Files for the GitHub page: panel pictures, the before/after MP3 of the demo loop, the download archive.

Run after a build: .venv\\Scripts\\python.exe -I tools\\make_docs.py
Inputs: out/ui_snap.png, out/ui_snap_tweak.png (tools/snap_ui.py), out/tour_ab.wav (tools/ab_tour.py on the
synthesized demo loop only; never the owner's tracks), build/plugin/bin/YotaHaze.vst3.
"""
import shutil
import sys
import zipfile
from pathlib import Path

import av
import numpy as np

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from analyze import load  # noqa: E402


def mp3(src, dst, kbps=192):
    x, sr = load(str(src))
    x = np.ascontiguousarray(np.clip(x, -1, 1).T.astype(np.float32))
    with av.open(str(dst), "w") as out:
        st = out.add_stream("libmp3lame", rate=sr, layout="stereo")
        st.bit_rate = kbps * 1000
        frame_len = 1152
        for i in range(0, x.shape[1], frame_len):
            chunk = x[:, i:i + frame_len]
            fr = av.AudioFrame.from_ndarray(chunk, format="fltp", layout="stereo")
            fr.sample_rate = sr
            for pkt in st.encode(fr):
                out.mux(pkt)
        for pkt in st.encode(None):
            out.mux(pkt)


def main():
    docs, dl = ROOT / "docs", ROOT / "downloads"
    docs.mkdir(exist_ok=True)
    dl.mkdir(exist_ok=True)
    shutil.copyfile(ROOT / "out/ui_snap.png", docs / "panel.png")
    shutil.copyfile(ROOT / "out/ui_snap_tweak.png", docs / "tweak.png")
    mp3(ROOT / "out/tour_ab.wav", docs / "before-after.mp3")

    bundle = ROOT / "build/plugin/bin/YotaHaze.vst3"
    with zipfile.ZipFile(dl / "Yota-Haze-Windows-x64.zip", "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for f in sorted(bundle.rglob("*")):
            if f.is_file():
                z.write(f, Path("Yota FX") / "YotaHaze.vst3" / f.relative_to(bundle))
    for f in (docs / "panel.png", docs / "tweak.png", docs / "before-after.mp3", dl / "Yota-Haze-Windows-x64.zip"):
        print(f"{f.stat().st_size:>9}  {f.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
