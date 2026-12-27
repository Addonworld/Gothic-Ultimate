"""OpenVoice V2 voice conversion (tone-colour converter) with ONNX Runtime: re-voice a recording into the voice of a
reference recording, keeping its words and timing. Follows the official `ToneColorConverter.extract_se` /
`convert(tau=0.3)` on whole files (the official `se_extractor.get_se` first splits the reference with a VAD; this
takes the reference in one piece), without the watermark. 22.05 kHz output. Needs numpy, onnxruntime, soundfile and
soxr.

    python fp16/pipeline.py source.wav voice.wav out.wav [--cuda] [--seed 0]

The posterior encoder's sampling noise comes from numpy's generator (`seed`).
"""

from __future__ import annotations

from pathlib import Path

import numpy as np

SR, N_FFT, HOP = 22050, 1024, 256
TAU = 0.3


def spectrogram(wav):
    """openvoice.mel_processing.spectrogram_torch(center=False): reflect padding of 384 each side, periodic Hann 1024,
    hop 256, sqrt(re^2 + im^2 + 1e-6). Returns [1, 513, T]."""
    x = np.pad(np.asarray(wav, np.float32), ((N_FFT - HOP) // 2, (N_FFT - HOP) // 2), mode="reflect")
    win = (0.5 - 0.5 * np.cos(2 * np.pi * np.arange(N_FFT) / N_FFT)).astype(np.float32)
    n = 1 + (len(x) - N_FFT) // HOP
    idx = np.arange(N_FFT)[None, :] + HOP * np.arange(n)[:, None]
    s = np.fft.rfft(x[idx] * win, axis=1)
    return np.sqrt(s.real.astype(np.float64) ** 2 + s.imag.astype(np.float64) ** 2 + 1e-6).T[None].astype(np.float32)


class OpenVoiceV2:
    def __init__(self, folder, provider="cpu", threads=4):
        import onnxruntime as ort
        folder = Path(folder)
        if provider != "cpu" and hasattr(ort, "preload_dlls"):
            try:
                ort.preload_dlls()
            except Exception:
                pass
        so = ort.SessionOptions()
        so.intra_op_num_threads = threads
        prov = ["CPUExecutionProvider"] if provider == "cpu" else [
            ("CUDAExecutionProvider", {"arena_extend_strategy": "kSameAsRequested"}), "CPUExecutionProvider"]
        self.s = {n: ort.InferenceSession(str(folder / f"{n}.onnx"), so, providers=prov)
                  for n in ("ref_encoder", "converter")}

    def embed(self, wav22):
        """extract_se for one file: the reference encoder on its spectrogram -> [1, 256, 1]."""
        return self.s["ref_encoder"].run(None, {"spec": spectrogram(wav22).transpose(0, 2, 1).copy()})[0][..., None]

    def __call__(self, src, src_sr, ref, ref_sr, seed=0):
        import soxr
        rs = lambda w, sr: soxr.resample(np.asarray(w, np.float32), sr, SR, quality="HQ").astype(np.float32) \
            if sr != SR else np.asarray(w, np.float32)
        src, ref = rs(src, src_sr), rs(ref, ref_sr)
        spec = spectrogram(src)
        noise = np.random.default_rng(seed).standard_normal((1, 192, spec.shape[2])).astype(np.float32)
        y = self.s["converter"].run(None, {"spec": spec, "noise": noise, "src_se": self.embed(src),
                                           "tgt_se": self.embed(ref)})[0]
        return y[0, 0].astype(np.float32), SR


if __name__ == "__main__":
    import argparse
    import soundfile as sf
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("source"); ap.add_argument("voice"); ap.add_argument("output")
    ap.add_argument("--dir", default=str(Path(__file__).resolve().parent))
    ap.add_argument("--cuda", action="store_true"); ap.add_argument("--seed", type=int, default=0)
    a = ap.parse_args()
    s, ssr = sf.read(a.source, dtype="float32", always_2d=True)
    r, rsr = sf.read(a.voice, dtype="float32", always_2d=True)
    vc = OpenVoiceV2(a.dir, "cuda" if a.cuda else "cpu")
    y, sr = vc(s.mean(1), ssr, r.mean(1), rsr, a.seed)
    sf.write(a.output, y, sr)
