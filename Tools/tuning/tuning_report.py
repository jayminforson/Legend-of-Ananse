# Sums up a bot run's TUNE* and PLAYTEST lines against the tuning targets.
#   python3 Tools/tuning/tuning_report.py <playthrough log> [<onini bot log> ...]
import collections
import re
import statistics
import sys

hits = collections.defaultdict(list)      # attacker -> % of Ananse's health per landed hit
gaps = collections.defaultdict(list)      # attacker -> seconds between attack starts
kills = collections.defaultdict(list)     # enemy -> light hits taken before defeat
info = []
fps = []
for path in sys.argv[1:]:
    for line in open(path, errors="replace"):
        m = re.search(r"TUNEHIT (\S+) ([\d.]+)%", line)
        if m:
            hits[m.group(1)].append(float(m.group(2)))
        m = re.search(r"TUNEATK (\S+) gap ([-\d.]+)", line)
        if m and float(m.group(2)) > 0:
            gaps[m.group(1)].append(float(m.group(2)))
        m = re.search(r"PLAYTEST MOVE: .* fps (\d+)", line)
        if m:
            fps.append(int(m.group(1)))
        m = re.search(r"TUNEKILL (\S+) light hits (\d+)", line)
        if m:
            kills[m.group(1)].append(int(m.group(2)))
        m = re.search(r"PLAYTEST (PASS|FAIL|INFO|DONE): (.*\(\d+\.\d s\).*|.*lasted.*|.*bound after.*|.*died.*|\d+ passed.*)", line)
        if m:
            info.append(m.group(2).strip())


def fmt(v):
    return "%.1f" % v


print("| Attacker | hits landed | % of health per hit (min / median / max) |")
print("|---|---|---|")
for k, v in sorted(hits.items()):
    print("| %s | %d | %s / %s / %s |" % (k, len(v), fmt(min(v)), fmt(statistics.median(v)), fmt(max(v))))
print()
print("| Enemy | attacks | gap between attacks, s (median / max) |")
print("|---|---|---|")
for k, v in sorted(gaps.items()):
    print("| %s | %d | %s / %s |" % (k, len(v) + 1, fmt(statistics.median(v)), fmt(max(v))))
print()
print("| Enemy | defeated | light hits before defeat (median / max) |")
print("|---|---|---|")
for k, v in sorted(kills.items()):
    print("| %s | %d | %s / %d |" % (k, len(v), fmt(statistics.median(v)), max(v)))
print()
if fps:
    fps.sort()
    print("Frame rate in the run (fps): lowest %d, 5th percentile %d, median %d, from %d samples" % (fps[0], fps[len(fps) // 20], fps[len(fps) // 2], len(fps)))
    print()
for line in info:
    if re.search(r"fight|gauntlet|herald|Onini|Odenkyem|died|passed|lasted|bound|waves|river|Tano", line):
        print("-", line)
