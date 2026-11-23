"""Paired leave-one-recording-out comparison on the four speed-controlled recordings."""
import json
from functools import lru_cache
from unittest.mock import patch

import numpy as np
import compare_words as cw
from activity import live_intervals
from recognizer import WORDS


def aligned_cosine(left, right):
    # Use the very same padded 12-band, 32-frame vectors as the baseline.
    a, b = (v.reshape(12, 32).T for v in (left, right))
    n = len(a)
    local = ((a[:, None] - b[None, :])**2).sum(axis=2)
    cost = np.full((n+1, n+1), np.inf)
    cost[0, 0] = 0
    parent = {}
    for i in range(1, n+1):
        for j in range(max(1, i-6), min(n, i+6)+1):
            prev = min(((i-1, j-1), (i-1, j), (i, j-1)), key=lambda k: cost[k])
            cost[i, j] = cost[prev] + local[i-1, j-1]
            parent[i, j] = prev
    i = j = n
    path = []
    while i and j:
        path.append((i-1, j-1))
        i, j = parent[i, j]
    x, y = np.asarray(path).T
    av, bv = a[x].ravel(), b[y].ravel()
    return float(av @ bv / (np.linalg.norm(av)*np.linalg.norm(bv)))


def run():
    refs = json.loads(cw.TRIAL.read_text(encoding="utf-8"))["references"]
    previous = json.loads((cw.SESSIONS / "waveform-20261119-184501-026809.speed-test.json")
                          .read_text(encoding="utf-8"))
    tests = {entry["clip"]: entry["reported_order"] for entry in previous["clips"]}
    assert not refs.keys() & tests.keys()
    features, words = {}, {}
    for name, labels in (refs | tests).items():
        # Preserve the original frozen reference vectors and live test boundaries.
        splitter = live_intervals if name in tests else cw.voiced_intervals
        with patch.object(cw, "voiced_intervals", splitter):
            records = cw.analyze(cw.SESSIONS / name)
        for i, ((feat, _), label) in enumerate(zip(records, labels, strict=True)):
            features[name, i] = feat["padded"]
            words[name, i] = label.split()[0]

    @lru_cache(None)
    def similarity(source, target, aligned):
        a, b = features[source], features[target]
        return aligned_cosine(a, b) if aligned else float(a @ b)

    rows = []
    for name, labels in tests.items():
        for i, label in enumerate(labels):
            row = dict(clip=name, event=i+1, condition=label)
            for method, mixed, aligned in (("baseline", False, False), ("templates", True, False),
                                           ("alignment", False, True), ("both", True, True)):
                train = [k for k in words if k[0] != name and (mixed or k[0] in refs)]
                scores = {w: float(np.mean([similarity((name, i), k, aligned)
                          for k in train if words[k] == w])) for w in WORDS}
                top, other = sorted(scores, key=scores.get, reverse=True)
                decision = top if scores[top] >= .75 and scores[top]-scores[other] >= .04 else "不确定"
                row[method] = dict(scores=scores, top=top, decision=decision)
            rows.append(row)
    return rows


if __name__ == "__main__":
    rows = run()
    path = cw.SESSIONS / "speed-alignment-holdout.json"
    path.write_text(json.dumps(rows, indent=2, ensure_ascii=False), encoding="utf-8")
    for r in rows:
        print(r["condition"], [(r[m]["decision"],r[m]["top"]) for m in
              ("baseline","templates","alignment","both")])
