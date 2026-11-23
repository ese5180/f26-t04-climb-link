#!/bin/bash
cd "$(dirname "$0")"
exec .venv/bin/python live_lower.py --cutoff 1000 --window 5
