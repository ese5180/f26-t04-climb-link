"""Whole-word boundaries for calibrated capture; matching features are unchanged."""
import numpy as np
from activity import live_intervals
from ts14 import RATE

PRE = round(.250 * RATE)
POST = round(.100 * RATE)
QUIET = round(.350 * RATE)


def merge_cores(intervals):
    merged = []
    for start, end in intervals:
        if merged and start-merged[-1][1] < QUIET:
            merged[-1] = (merged[-1][0], max(end, merged[-1][1]))
        else:
            merged.append((start,end))
    return merged


def whole_words(ticks, volts, *, cores=None):
    """Return completed (expanded_start, expanded_end, core_start) and display spans.

    The existing detector supplies high/low-energy cores. Pre-roll recovers weak
    word beginnings; continuous quiet, not the first energy dip, closes a word.
    """
    if len(ticks)<RATE//2:
        return [], []
    if cores is None:
        cores=live_intervals(ticks, volts, short_speech=True)
    complete=[];display=[]
    for start,end in merge_cores(cores):
        left=start-PRE;right=end+POST
        display.append((max(int(ticks[0]),left),min(int(ticks[-1]),right)))
        if ticks[-1]-end < QUIET:
            continue
        # Do not silently accept a word whose beginning has left the buffer.
        if left-PAD < ticks[0]:
            continue
        complete.append((left,right,start))
    return complete,display


PAD=RATE//10  # Background context required by the unchanged event_vectors.
