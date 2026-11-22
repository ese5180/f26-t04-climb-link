#!/bin/bash
cd "$(dirname "$0")"
if [ -x .venv/bin/python ]; then
 exec .venv/bin/python calibrated_live.py "$@"
else
 exec ../../Throat_FS2514/.venv/bin/python calibrated_live.py "$@"
fi
