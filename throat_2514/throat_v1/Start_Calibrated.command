#!/bin/bash
cd "$(dirname "$0")"
if [ ! -x .venv/bin/python ]; then
 echo "Create .venv in throat_v1 and install requirements.txt first."
 exit 1
fi
exec .venv/bin/python calibrated_live.py "$@"
