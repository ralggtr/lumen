#!/usr/bin/env python3
"""End-to-end CLI regression using generated nonmusical test signals. No assets downloaded."""
import argparse
import array
import json
import math
import pathlib
import struct
import subprocess
import tempfile
import wave

p = argparse.ArgumentParser()
p.add_argument('--renderer', required=True)
p.add_argument('--model', required=True)
a = p.parse_args()

def wav(path, rate, samples):
    with wave.open(str(path), 'wb') as f:
        f.setnchannels(1); f.setsampwidth(2); f.setframerate(rate)
        f.writeframes(b''.join(struct.pack('<h', round(x * 32767)) for x in samples))

def read_float(path):
    data = path.read_bytes()
    assert data[:4] == b'RIFF' and data[8:12] == b'WAVE'
    pos = 12
    chunks = {}
    while pos + 8 <= len(data):
        name, size = struct.unpack_from('<4sI', data, pos)
        chunks[name] = data[pos+8:pos+8+size]
        pos += 8 + size + (size % 2)
    fmt = struct.unpack_from('<HHIIHH', chunks[b'fmt '])
    assert fmt[0] in (3, 65534) and fmt[1] == 2 and fmt[5] == 32
    values = array.array('f'); values.frombytes(chunks[b'data'])
    return values

with tempfile.TemporaryDirectory(prefix='lumen-cli-') as d:
    root = pathlib.Path(d)
    source, ir = root/'input.wav', root/'ir.wav'
    wav(source, 48000, [0.1 * math.sin(i * .137) for i in range(48000)])
    wav(ir, 44100, [.5] + [0] * 220 + [.2])
    base = [a.renderer, '--input', str(source), '--model', a.model]
    reports = []
    for block in (1, 17, 64, 512):
        output = root/f'output-{block}.wav'
        result = subprocess.run(base + ['--output',str(output),'--block',str(block)], check=True, text=True, capture_output=True)
        reports.append(json.loads(result.stdout))
        values = read_float(output)
        assert len(values) == 96000 and all(math.isfinite(x) for x in values)
        assert values[::2] == values[1::2]
        if block == 1: reference = values
        else: assert max(abs(x-y) for x,y in zip(reference,values)) < 1e-6
    output = root/'cabinet.wav'
    result = subprocess.run(base + ['--output',str(output),'--ir',str(ir),'--capture','amp-only'],check=True,text=True,capture_output=True)
    reports.append(json.loads(result.stdout))
    assert all(math.isfinite(x) for x in read_float(output))
    rejected = subprocess.run(base + ['--output',str(root/'reject.wav'),'--ir',str(ir)],capture_output=True)
    assert rejected.returncode != 0 and not (root/'reject.wav').exists()
    wav(root/'wrong-rate.wav', 44100, [.1] * 100)
    rejected = subprocess.run([a.renderer,'--input',str(root/'wrong-rate.wav'),'--model',a.model,'--output',str(root/'reject.wav')],capture_output=True)
    assert rejected.returncode != 0
    print(json.dumps({'result':'PASS','cases':7,'renders':reports},indent=2))
