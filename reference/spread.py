#!/usr/bin/env python3
"""spread.py IMAGE RUN.mem...: writes IMAGE.spread, how far the decimals of the memory image IMAGE.mem depend on the last digit.
The other images are of the same retrace, from runs whose results went up or down at random. Only the two that are nearest to IMAGE.mem count: in the
others something else may have happened, such as another animation, and they would allow too much. For each word of the memory that is a decimal in all three:
the larger distance to IMAGE.mem, or that of a neighbour.
The file: address and distance (a float), 4 bytes each, big-endian like the images; only distances above 0.0001, in the order of the addresses."""
import sys

import numpy

BEGIN = 0x7E000000      # the address of the first byte of an image


def distances(words, others):
    """Of all words; 0 for what is no decimal."""
    with numpy.errstate(all="ignore"):
        decimal = numpy.all([(w == 0) | ((abs(w) > 1e-20) & (abs(w) < 1e20)) for w in [words] + others], axis=0)
        return numpy.where(decimal, numpy.max([abs(o - words) for o in others], axis=0), 0)


def main():
    name = sys.argv[1]
    words, *others = [numpy.fromfile(f, ">f4").astype("f4") for f in [name + ".mem"] + sys.argv[2:]]
    others.sort(key=lambda o: numpy.count_nonzero(distances(words, [o]) > 1e-3))
    distance = distances(words, others[:2])
    # The components of a vector have one error, which may leave one of them alone: the largest one of the word and its two neighbours on both sides.
    distance = numpy.where(distance > 0, numpy.max([numpy.roll(distance, i) for i in range(-2, 3)], axis=0), 0)
    used = numpy.flatnonzero(distance > 1e-4)
    out = numpy.empty(len(used), [("address", ">u4"), ("distance", ">f4")])
    out["address"], out["distance"] = BEGIN + 4 * used, distance[used]
    out.tofile(name + ".spread")
    print("%s.spread: %d decimals, %d of them above 0.1" % (name, len(out), numpy.count_nonzero(distance > 0.1)))


main()
