#!/usr/bin/env python3
"""Record USB ADC frames as CSV. Requires: python3 -m pip install pyserial."""
import argparse, csv, datetime, json, pathlib, struct, time
import serial
p = argparse.ArgumentParser()
p.add_argument('--port', required=True)
p.add_argument('--seconds', type=float, default=5)
p.add_argument('--label', default='test')
a = p.parse_args()
if a.seconds <= 0: p.error('--seconds must be positive')
folder = pathlib.Path(__file__).resolve().parent / 'data'
folder.mkdir(exist_ok=True)
label = ''.join(c if c.isalnum() or c in '-_' else '_' for c in a.label)
path = folder / (datetime.datetime.now().strftime('%Y%m%d-%H%M%S') + '_' + label + '.csv')
rows, missed, previous, first = 0, 0, None, None
buffer = bytearray()
start = time.monotonic()
with serial.Serial(a.port, 115200, timeout=1) as port, path.open('w', newline='') as f:
    port.dtr = True
    # Drain queued samples from previous sessions before starting this capture.
    warmup_end = time.monotonic() + 1.0
    while time.monotonic() < warmup_end:
        port.read(max(1, port.in_waiting))
    port.reset_input_buffer()
    start = time.monotonic()
    writer = csv.writer(f)
    writer.writerow(['sample_tick', 'time_s', 'adc_raw', 'voltage_V'])
    while True:
        buffer.extend(port.read(max(1, port.in_waiting)))
        loc = buffer.find(b'TS14')
        if loc < 0:
            buffer[:] = buffer[-3:]
        else:
            del buffer[:loc]
            if len(buffer) >= 400:
                # Reject partial/stale USB frames before accepting samples.
                decoded = list(struct.iter_unpack('<Ih', buffer[8:392]))
                valid = (buffer[392:396] == b'TS14' and
                         all(0 <= raw <= 4095 for _, raw in decoded) and
                         all(0 < decoded[i+1][0]-decoded[i][0] < 4096 for i in range(63)))
                if not valid:
                    del buffer[0]
                    continue
                rate, = struct.unpack_from('<I', buffer, 4)
                if rate not in (4096, 8000, 8192):
                    raise RuntimeError(f'Unexpected sample rate: {rate}')
                for tick, raw in struct.iter_unpack('<Ih', buffer[8:392]):
                    if first is None: first = tick
                    if previous is not None:
                        if tick <= previous: raise RuntimeError('Device restarted or invalid frame')
                        missed += tick - previous - 1
                    previous = tick
                    writer.writerow([tick, (tick-first)/rate, raw, raw * 3.6 / 4096])
                    rows += 1
                del buffer[:392]
                if (previous-first)/rate >= a.seconds: break
        if time.monotonic()-start > a.seconds+15:
            raise TimeoutError('No complete capture. Check firmware, port and USB connection.')
meta = dict(label=a.label, samples=rows, missed_samples=missed, nominal_rate_Hz=rate,
            duration_s=(previous-first)/rate, voltage_scale='internal 0.6 V, gain 1/6; nominal 3.6 V full scale')
path.with_suffix('.json').write_text(json.dumps(meta, indent=2))
print(path)
print(json.dumps(meta, indent=2))
