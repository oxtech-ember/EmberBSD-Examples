#!/usr/pkg/bin/python3.15
"""Small offline VAD, Whisper.cpp, local-response and eSpeak NG workflow."""

import argparse
import datetime
import json
import math
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import wave


MAX_SECONDS = 60
FRAME_MS = 20
PRE_ROLL_MS = 200
POST_ROLL_MS = 800
MIN_ACTIVE_MS = 100


class VoiceError(Exception):
    pass


def need_program(name):
    path = shutil.which(name)
    if path is None:
        raise VoiceError(f"required program not found: {name}")
    return path


def run(command, label):
    try:
        result = subprocess.run(command, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, check=False,
                                text=True, encoding="utf-8", errors="replace")
    except OSError as exc:
        raise VoiceError(f"could not start {label}: {exc}") from exc
    if result.returncode != 0:
        detail = " ".join(result.stdout.splitlines()[-2:])
        raise VoiceError(f"{label} failed with status {result.returncode}" +
                         (f": {detail}" if detail else ""))
    return result.stdout


def read_pcm(path):
    try:
        with wave.open(str(path), "rb") as wav:
            channels = wav.getnchannels()
            width = wav.getsampwidth()
            rate = wav.getframerate()
            count = wav.getnframes()
            if wav.getcomptype() != "NONE" or channels != 1 or width != 2:
                raise VoiceError("WAV must be uncompressed mono PCM16")
            if rate < 8000 or rate > 48000 or count == 0:
                raise VoiceError("WAV has an unsupported rate or no samples")
            if count > rate * MAX_SECONDS:
                raise VoiceError(f"WAV exceeds the {MAX_SECONDS}-second limit")
            raw = wav.readframes(count)
    except (OSError, wave.Error) as exc:
        raise VoiceError(f"cannot read WAV: {exc}") from exc
    if len(raw) != count * 2:
        raise VoiceError("WAV sample data is truncated")
    return rate, raw


def frame_rms(samples, start, end):
    count = end - start
    if count <= 0:
        return 0.0
    values = struct.unpack_from(f"<{count}h", samples, start * 2)
    return math.sqrt(sum(value * value for value in values) / count)


def detect_speech(path, destination, threshold_override=None):
    rate, raw = read_pcm(path)
    samples = len(raw) // 2
    frame_samples = max(1, rate * FRAME_MS // 1000)
    values = [frame_rms(raw, start, min(start + frame_samples, samples))
              for start in range(0, samples, frame_samples)]
    if not values:
        raise VoiceError("WAV has no audio frames")
    ordered = sorted(values)
    floor = ordered[max(0, len(ordered) // 5 - 1)]
    if threshold_override is None:
        threshold = min(max(450.0, floor * 2.5),
                        max(450.0, max(values) * 0.8))
    else:
        threshold = float(threshold_override)
    active = [index for index, value in enumerate(values) if value >= threshold]
    groups = []
    for index in active:
        if not groups or index - groups[-1][-1] > 15:
            groups.append([index])
        else:
            groups[-1].append(index)
    # Keep pauses within a question. Only trim leading and trailing silence
    # and isolated bursts outside the utterance.
    speech = [i for group in groups if len(group) * FRAME_MS >= MIN_ACTIVE_MS
              for i in group]
    if not speech:
        raise VoiceError("VAD found no sustained speech; check input or lower --vad-threshold")
    first = max(0, speech[0] * frame_samples - rate * PRE_ROLL_MS // 1000)
    last = min(samples, (speech[-1] + 1) * frame_samples +
               rate * POST_ROLL_MS // 1000)
    segment = raw[first * 2:last * 2]
    try:
        with wave.open(str(destination), "wb") as wav:
            wav.setnchannels(1)
            wav.setsampwidth(2)
            wav.setframerate(rate)
            wav.writeframes(segment)
    except (OSError, wave.Error) as exc:
        raise VoiceError(f"cannot write VAD clip: {exc}") from exc
    return {"sample_rate": rate, "duration_seconds": round(len(segment) / 2 / rate, 3),
            "threshold": round(threshold, 1)}


def local_response(transcript):
    words = re.findall(r"[^\W_]+", transcript.casefold(), flags=re.UNICODE)
    has_time_word = any(word.startswith("врем") for word in words)
    has_hour_word = any(word in {"час", "часа", "часов"} for word in words)
    asks_time = (("сколько" in words and (has_time_word or has_hour_word)) or
                 ("который" in words and has_hour_word) or
                 ("какое" in words and has_time_word))
    if asks_time:
        now = datetime.datetime.now().astimezone().strftime("%H:%M")
        return "time", f"Сейчас {now}."
    return "acknowledgement", "Я услышала вашу фразу."


def transcribe(whisper, model, clip, language, threads, work):
    output_base = work / "transcript"
    run([whisper, "-m", str(model), "-f", str(clip),
         "-l", language, "-t", str(threads), "-ng", "-otxt", "-of",
         str(output_base)], "Whisper.cpp")
    transcript_path = output_base.with_suffix(".txt")
    try:
        transcript = transcript_path.read_text(encoding="utf-8").strip()
    except OSError as exc:
        raise VoiceError(f"Whisper.cpp did not write a transcript: {exc}") from exc
    if not transcript:
        raise VoiceError("Whisper.cpp returned an empty transcript")
    return transcript


def normalize_for_whisper(ffmpeg, clip, work):
    rate, _ = read_pcm(clip)
    if rate == 16000:
        return clip, 0.0
    normalized = work / "speech-16k.wav"
    started = time.monotonic()
    run([ffmpeg, "-nostdin", "-hide_banner", "-loglevel", "error",
         "-protocol_whitelist", "file", "-y", "-i", str(clip),
         "-map", "0:a:0", "-map_metadata", "-1", "-ac", "1", "-ar",
         "16000", "-c:a", "pcm_s16le", "-f", "wav", str(normalized)],
        "FFmpeg WAV resampling")
    output_rate, _ = read_pcm(normalized)
    if output_rate != 16000:
        raise VoiceError("resampler did not produce 16 kHz mono PCM16")
    return normalized, (time.monotonic() - started) * 1000


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--model", required=True, help="local Whisper.cpp model file")
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--wav", help="mono PCM16 WAV input")
    source.add_argument("--record", type=int, metavar="SECONDS",
                        help="record from the default OS audio device, 1..30 seconds")
    parser.add_argument("--language", default="ru", help="Whisper language code (default: ru)")
    parser.add_argument("--threads", type=int, default=2)
    parser.add_argument("--vad-threshold", type=int,
                        help="absolute PCM RMS threshold; default is adaptive")
    parser.add_argument("--play", action="store_true", help="play response for WAV input")
    parser.add_argument("--no-play", action="store_true", help="do not play response")
    parser.add_argument("--report", help="write a private JSON result file")
    args = parser.parse_args()
    model = Path(args.model)
    if not model.is_file() or model.stat().st_size == 0:
        parser.error("--model must name a non-empty local model file")
    if args.threads < 1 or args.threads > 64:
        parser.error("--threads must be between 1 and 64")
    if args.vad_threshold is not None and not 1 <= args.vad_threshold <= 32767:
        parser.error("--vad-threshold must be between 1 and 32767")
    if args.record is not None and not 1 <= args.record <= 30:
        parser.error("--record must be between 1 and 30 seconds")
    if args.play and args.no_play:
        parser.error("--play and --no-play cannot be combined")
    try:
        whisper = need_program("whisper-cli")
        espeak = need_program("espeak-ng")
        ffmpeg = need_program("ffmpeg9")
        should_play = not args.no_play and (args.record is not None or args.play)
        player = need_program("audioplay") if should_play else None
        recorder = need_program("audiorecord") if args.record is not None else None
        with tempfile.TemporaryDirectory(prefix="ember-voice-") as tmp:
            work = Path(tmp)
            timings = {"capture_ms": 0.0, "vad_ms": 0.0, "resample_ms": 0.0,
                       "asr_ms": 0.0, "response_ms": 0.0, "tts_ms": 0.0,
                       "playback_ms": 0.0}
            total_started = time.monotonic()
            input_wav = work / "input.wav"
            if args.wav:
                input_wav = Path(args.wav)
                if not input_wav.is_file():
                    raise VoiceError("input WAV does not exist")
            else:
                duration = f"0:00:{args.record:02d}"
                started = time.monotonic()
                run([recorder, "-q", "-F", "wav", "-c", "1", "-e", "linear",
                     "-P", "16", "-s", "16000", "-t", duration,
                     str(input_wav)], "audiorecord")
                timings["capture_ms"] = (time.monotonic() - started) * 1000
            clip = work / "speech.wav"
            started = time.monotonic()
            vad = detect_speech(input_wav, clip, args.vad_threshold)
            timings["vad_ms"] = (time.monotonic() - started) * 1000
            whisper_clip, timings["resample_ms"] = normalize_for_whisper(
                ffmpeg, clip, work)
            started = time.monotonic()
            transcript = transcribe(whisper, model, whisper_clip, args.language,
                                    args.threads, work)
            timings["asr_ms"] = (time.monotonic() - started) * 1000
            started = time.monotonic()
            intent, response = local_response(transcript)
            timings["response_ms"] = (time.monotonic() - started) * 1000
            response_wav = work / "response.wav"
            started = time.monotonic()
            run([espeak, "-v", "ru", "-s", "150", "-w", str(response_wav), response],
                "eSpeak NG")
            timings["tts_ms"] = (time.monotonic() - started) * 1000
            if not response_wav.is_file() or response_wav.stat().st_size <= 44:
                raise VoiceError("eSpeak NG produced no response audio")
            report = {"vad": vad, "transcript": transcript, "intent": intent,
                      "response": response, "response_wav_bytes": response_wav.stat().st_size,
                      "timings_ms": timings}
            print(f"Transcript: {transcript}")
            print(f"Response: {response}")
            if should_play:
                started = time.monotonic()
                run([player, str(response_wav)], "audioplay")
                timings["playback_ms"] = (time.monotonic() - started) * 1000
            timings["total_ms"] = (time.monotonic() - total_started) * 1000
            if args.report:
                report_path = Path(args.report)
                report_path.parent.mkdir(parents=True, exist_ok=True)
                fd = os.open(report_path, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
                with os.fdopen(fd, "w", encoding="utf-8") as stream:
                    json.dump(report, stream, ensure_ascii=False, indent=2)
                    stream.write("\n")
            print("Stage time ms: " + " ".join(
                f"{name}={value:.1f}" for name, value in timings.items()))
    except VoiceError as exc:
        print(f"ember-voice: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
