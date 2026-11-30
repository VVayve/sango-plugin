#!/usr/bin/env python3
"""Static roster and exact rejection-bound checks for Anastasia."""

from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
source = (root / "anastasia/src/entrypoint.cc").read_text()
species_header = (root / "lib/include/pokemon/constant/species.h").read_text()
roster = source.split("constexpr SpeciesId kRoute101Species[] = {", 1)[1].split("};", 1)[0]
names = re.findall(r"SpeciesId::(k\w+)", roster)
assert len(names) == 43, len(names)
assert len(set(names)) == 43, "duplicate roster entry"
for name in names:
    assert re.search(rf"\b{name}\s*=", species_header), name

bound = int(re.search(r"value >= (\d+)u", source).group(1))
assert bound <= 0xFFFFFFFF
assert bound % len(names) == 0
assert (bound + len(names)) > 0xFFFFFFFF
assert bound // len(names) == 99_882_960
print("Anastasia roster: 43 unique valid species; each has 99,882,960 accepted RNG values")
