"""Performs the early playable's temporary spoken lines on this computer. Nothing is sent anywhere.

  Saved/Voices/qwen312/Scripts/python.exe tools/perform-voices.py voices [--only amos,nell] [--takes 2]
  Saved/Voices/qwen312/Scripts/python.exe tools/perform-voices.py lines  [--only amos,nell] [--scenes p01,p02,c1_01] [--force]

"voices" invents each character's voice from tools/voice-direction.json into Saved/Voices/refs. "lines" speaks every line of
Saved/Dialogue/lines.json in those voices into Saved/Voices/takes. Then node tools/finish-voices.js trims and levels
them, and -run=TNWKImportVoices brings them into the project.
"""
import argparse, json, os, re, sys, time
import numpy as np
import soundfile as sf
import torch
from qwen_tts import Qwen3TTSModel

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
VOICES = os.path.join(ROOT, "Saved", "Voices")
FRAMES_PER_SECOND = 12.5


def load(name, threads):
    torch.set_num_threads(threads)
    return Qwen3TTSModel.from_pretrained(os.path.join(VOICES, "qwen", name), device_map="cpu", dtype=torch.float32, attn_implementation="sdpa")


def spoken(text, say):
    text = re.sub(r'[*"\u201c\u201d]', "", text).replace("\u2019", "'")
    for word, instead in say.items():
        text = re.sub(r"\b" + re.escape(word) + r"(?!\w)", instead, text)
    return text


def limit(text):
    """No line may run on: at most a slow reading of it, plus a pause."""
    return int((len(text) / 8.0 + 2.5) * FRAMES_PER_SECOND)


def main():
    args = argparse.ArgumentParser()
    args.add_argument("what", choices=["voices", "lines"])
    args.add_argument("--only", default="")
    args.add_argument("--scenes", default="p01,p02,c1_01")
    args.add_argument("--takes", type=int, default=1)
    args.add_argument("--threads", type=int, default=6)
    args.add_argument("--seed", type=int, default=1891)
    args.add_argument("--batch", type=int, default=8)
    args.add_argument("--force", action="store_true")
    args = args.parse_args()
    with open(os.path.join(ROOT, "tools", "voice-direction.json"), encoding="utf-8") as file:
        direction = json.load(file)
    say = direction["say"]
    who = [w for w in (args.only.split(",") if args.only else direction["speakers"])]
    refs, takes = os.path.join(VOICES, "refs"), os.path.join(VOICES, "takes")
    os.makedirs(refs, exist_ok=True)
    os.makedirs(takes, exist_ok=True)

    if args.what == "voices":
        model = load("Qwen3-TTS-12Hz-1.7B-VoiceDesign", args.threads)
        for name in who:
            part = direction["speakers"][name]
            for take in range(args.takes):
                start = time.time()
                torch.manual_seed(1903 + take)
                wavs, rate = model.generate_voice_design(text=spoken(part["passage"], say), instruct=part["voice"], language="English", max_new_tokens=limit(part["passage"]))
                sf.write(os.path.join(refs, f"{name}.{take}.wav"), wavs[0], rate, subtype="PCM_16")
                print(f"{name} take {take}: {len(wavs[0]) / rate:.1f} s of speech in {time.time() - start:.0f} s", flush=True)
        return

    with open(os.path.join(ROOT, "Saved", "Dialogue", "lines.json"), encoding="utf-8") as file:
        lines = json.load(file)["lines"]
    lines = list(lines.values()) if isinstance(lines, dict) else lines
    lines = [l for l in lines if any(l["id"].startswith(s + "_") for s in args.scenes.split(",")) and l["speaker"] in who]
    model = load("Qwen3-TTS-12Hz-0.6B-Base", args.threads)
    for name in who:
        part = direction["speakers"][name]
        take = part.get("take", 0)
        todo = [l for l in lines if l["speaker"] == name and (args.force or not os.path.exists(os.path.join(takes, l["id"] + ".wav")))]
        if not todo:
            continue
        prompt = model.create_voice_clone_prompt(ref_audio=os.path.join(refs, f"{name}.{take}.wav"), ref_text=spoken(part["passage"], say))
        # Lines of a like length together: reading the voice once for several lines is most of the saving.
        work = sorted(((line, spoken((direction.get("lines") or {}).get(line["id"], line["subtitle"]), say)) for line in todo), key=lambda each: len(each[1]))
        attempt = 0
        while work and attempt < 3:
            again = []
            for at in range(0, len(work), args.batch):
                group = work[at:at + args.batch]
                texts = [text for _, text in group]
                start = time.time()
                torch.manual_seed(args.seed + attempt)
                wavs, rate = model.generate_voice_clone(text=texts, language=["English"] * len(texts), voice_clone_prompt=prompt * len(texts), max_new_tokens=max(limit(text) for text in texts))
                for (line, text), wav in zip(group, wavs):
                    seconds = len(wav) / rate
                    pace = len(text.split()) / max(0.1, seconds)
                    sf.write(os.path.join(takes, line["id"] + ".wav"), wav, rate, subtype="PCM_16")
                    # Ran on far past a slow reading, or raced: try another.
                    poor = seconds * FRAMES_PER_SECOND > limit(text) - 2 or pace > 6.0
                    if poor:
                        again.append((line, text))
                    print(f"{line['id']}: {seconds:.1f} s, {pace:.1f} words/s, reading {attempt + 1}{', again' if poor else ''}", flush=True)
                print(f"  {len(group)} lines in {time.time() - start:.0f} s", flush=True)
            work = again
            attempt += 1


main()
