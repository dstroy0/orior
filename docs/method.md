# The algorithm

Measure how far something sits from the max disordered arrangement of its own parts. (This is Shannon's information entropy.)

That is the basic idea, and all else rests on it.

Every subject asks that same question. What changes is what counts as a part:

- atoms in a cell
- symbols in a corpus
- bytes in a file
- coordinates in a board layout

The reference comes from the object's own parts. Nothing is an estimate in advance. No training set, model or neural network is in for the subject.

To build the reference this way, with entropy as high as the object's own constraints allow, is Jaynes's principle. How far the object sits from that reference is the free energy above equilibrium.

## The six parts

The basic construction, called Identity:Null Permutation, runs through all six parts. In order:

1. Write the object as points that carry values.
2. Choose how to group those points.
3. Build the max entropy reference that grouping allows.
4. Measure how far the object sits from that reference.

The sift and the oracle sit on either side. The sift throws out candidates, and the oracle brings in an answer from outside the sample.

| part             | what it does                                                                                       |
| ---------------- | -------------------------------------------------------------------------------------------------- |
| `representation` | any domain written as points carrying values, and the re-seatings that put one symbol in one place |
| `partition`      | the unit(s) and the scale those points are read at                                                 |
| `reference`      | the max entropy background under the constraints the object supplies                           |
| `measure`        | the departure from that background                                                                 |
| `sift`           | the sound filter, a necessary condition over any index set                                         |
| `oracle`         | agreement with ground truth that somebody else published                                           |

The instruments are C modules in [`includes/compute/instrument/`](https://github.com/dstroy0/orior/tree/main/includes/compute/instrument), one folder for each. The header of a module says what it measures and what it cannot measure. A program includes that header, and the build script of its folder of examples links the module. [`examples/host_example.sh`](https://github.com/dstroy0/orior/blob/main/examples/host_example.sh) lists the modules that every example can call.

Only `representation` knows what the object is. Everything after it sees just points and values, and one instrument reads every subject. Seven subjects have their own directories under `representation`: `atom`, `game`, `particle`, `picture`, `sound`, `structure` and `text`. `representation.constants` works out the natural constants, each one two different ways that have to agree.

[`src/python/README.md`](https://github.com/dstroy0/orior/blob/c5f39d1f495146ba09c19b0707bbb272e6ab0513/src/python/README.md) is the map. [`examples/`](https://github.com/dstroy0/orior/tree/main/examples) runs the same six parts from start to finish on real data, with one stage directory per part.

## No cutoff, no tuning

The method never picks a tolerance, a threshold or a setting by judgment. A cutoff chosen to make a result come out the way you expected is the mistake that this work avoids. Nothing in it permits one.

- **Every comparison uses exact whole number arithmetic.** The engine holds no floating-point values, and that leaves no rounding to hide a chosen cutoff in.
- **The baseline comes from a shuffle of the object's own parts.** It is never worked out from a formula that someone could tune.
- **Where a reading seems to need a cutoff, the work tries each cutoff.** The report gives the result across the whole range, as a curve.
- **Every negative result has a positive control running next to it.** A negative result with no positive control hasn't measured anything.

A number picked to make a result come out right is not a measurement. This work contains none, and I will not accept a contribution that adds one.

## The detector and the measure are not the same reading

The engine has many readers, one per file under [`src/python/engine/analysis/measure/`](https://github.com/dstroy0/orior/tree/c5f39d1f495146ba09c19b0707bbb272e6ab0513/src/python/engine/analysis/measure) and [`src/python/engine/analysis/reference/`](https://github.com/dstroy0/orior/tree/c5f39d1f495146ba09c19b0707bbb272e6ab0513/src/python/engine/analysis/reference). The examples run each one on real data. Two of them get mixed up more than any others, and reporting one as the other is a mistake.

- **The shift agreement detector** finds a period or an offset. It looks at how often the object matches itself when shifted.
- **The permutation null measure** finds how far an object sits from a shuffle of its own parts. Its bit form finds the exact patterns that survive the shuffle.

A number from one is not a number from the other.

The workbook records, row by row, what each reader showed it can and cannot do, with the rows that failed. Read it before you quote any reading. Only one reading had a check against an answer from outside this work: the crystal cell edge, described under [Areas of research](research.md).

## What it knows

Nothing. There is no model, no training, no set of examples to learn from, and nothing assumed in advance. It knows nothing about language, chemistry or images, and it never learns anything. It computes one distance, and every result comes from that.

It runs in human time: seconds on a laptop, against a database someone else published. You can point it at anything, because it assumes nothing about the subject. All it needs is an object that isn't already at max entropy. Every single reading has a limit, and each one comes with a stated floor. If a reading doesn't clear its floor, the honest answer is that it found nothing. [Reading the result](usage.md#reading-the-result) explains what a floor is.

## Terms borrowed from physics

Some names come from physics and mathematics. Each one names a part of the engine and means this:

| term | meaning |
| --- | --- |
| the null, the shuffle | the object with its counts retained and its order shuffled: the background a pattern is measured against |
| the demon | the null space of a reading, worked out before any object is read: every change to an object that the reading cannot see, known in advance from rank and nullity instead of found by experiment. [`null_first.py`](https://github.com/dstroy0/orior/blob/main/examples/00_blob_viz_tools/null_first.py) builds it. Laplace's name is borrowed for that position only. |
| the boundary, holographic | the contents of a volume read from how they are arranged on its two-dimensional boundary. The holographic principle in physics is an analogy for it, and nothing here tests that principle. |

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
