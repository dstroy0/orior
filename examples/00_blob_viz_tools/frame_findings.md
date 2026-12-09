# Findings, 2026-09-10

Raw record. Each finding from one session on the boundary reading and the viewer that draws it.
It exists for transcription into the documents and the research paper, and is not a document itself.

The order is by type, and not by importance. Each entry carries the measurement, what it means, and
the source of the number. Thus each claim stays checkable against the thing that produced it.

Sections:

1. Defects that fail silently
2. Verified not defects
3. Tooling gaps
4. Measurements
5. Corrections to things I said earlier
6. Open, not fixed

---

## 1. Defects that fail silently

Each entry here shares one property, and it is the reason for the group. **Not one raises an
error, and none is visible in a screenshot.** A reviewer who looks at something else does not find
them. The two tools in section 3 exist for that reason.

### 1.1 A shared GPU resource freed on teardown

`dropSource()` called `dispose()` on the geometry and the material of the spray cone. The top level
builds both once, and each source shares them. That share is the whole reason why a source costs
one aimed point cloud instead of a new one.

**Symptom:** remove one source and the spray stops on *all* of them. No error, no warning, and the
picture simply stops moving.

**Severity: high.** A freed buffer is not a degraded buffer. The lamp beside it does own its
geometry and material. The same function was right about one object and wrong about the other,
and that split is what made it hard to see.

**Fixed.** The removal of the mesh from the scene covers all that the teardown owns.

### 1.2 A truthiness test on a string of characters

The octant share counter tested `if (!frame[k])` to skip a clear bit. A frame is a string of `"0"`
and `"1"`, and every non-empty string is truthy in this language, `"0"` included.

**Symptom:** each clear bit counted as set. The share table would show the distribution of the
placement instead of the state. It would look entirely plausible: eight numbers, with a total of
one, that change as the clock advances.

**Caught before it shipped.** I wrote the comparison against `charCodeAt` out of habit, and then saw
that the version above it did not.

### 1.3 The label rail sorted on a value from the previous frame

`layoutRail()` sorts labels by the screen position of their target. The placement wrote that
position, and the placement runs *after* the sort.

**Why one frame matters:** the rail claims to have no crossings because it puts labels out in the
same left-to-right order as their targets. A stale order is a different order. On a view that turns,
the rail thus produced exactly the crossings that it exists to prevent. It did so while its own
comment explained why it could not.

**Fixed:** the page projects each target before the sort: project, lay out, place, untangle, draw.

### 1.4 A panel narrower than its own row contract

A control row is a label at 78px, a slider with an 84px minimum and a value at 60px. Add two 7px
gaps and 22px of padding: 258px. The panel was 248px.

**Symptom:** each slider in the panel squeezed 10px under its own stated minimum, and the flex line
overflowed its box. With the width as a literal, nothing warns, and the row simply shrinks.

**Fixed:** the width comes from the contract. A label that grows now widens the panel, and does not
crush the slider.

### 1.5 Additive blending against a pale ground

The engine drew the arms with additive blends. They sit inside pale shells, and the addition of a
mid-tone color to a pale background changes almost nothing.

**Symptom:** each check said the geometry was present. It was in the scene and visible, with 24
segments drawn. It reached well past the object, and projected to coordinates inside the viewport.
The picture showed no arms.

It is worth its own entry, because the diagnostic path was long and each instrument along it reported
success. The fault was in none of the things under check.

**Fixed** with normal blends, and with the depth test off, because an arm is a frame that stands
around a body.

### 1.6 Allocation on the per-frame path, five sites

A walk of the call graph outward from the animation loop found them.

| site | rate | cost |
|---|---|---|
| `legendreColumn` | once per order per direction | ~6,900 arrays a second |
| `layoutRail` | once per frame | one array, one closure |
| `untangle` | once per frame | one array |
| `tracePierce` | ten times a second | one array, one closure |
| `applyEnergy` | once per tick | one `THREE.Color` |
| `magnified` | once per tick | one array |

`legendreColumn` carries the cost. It is the innermost thing on the whole reading. A reading to
degree ten calls it eleven times per direction. The beam field evaluates one direction per deposit
on each retrace. Sixty-three deposits at ten retraces a second is close to seven thousand
short-lived arrays a second.

**None of these drops a frame.** They raise the collection rate. A collection that lands inside a
retrace stutters the picture somewhere apart from its cause.

**All six fixed**, with reused buffers and named comparators. The fix records one caution. Clear a
reused Legendre buffer to its used length. A stale value in an element that the recursion does not
reach becomes a wrong harmonic, and a quiet one.

### 1.7 Two independent times on one slider

`dwell` drove three things. They are which half of the light budget the page spends, and the
length of the tail of a particle. **Also** how long the boundary holds what it recorded. The first two belong to the moving thing. The third
belongs to the surface.

**Consequence:** a request for a longer tail also wiped the memory of the boundary. The page could
not show a particle with a short tail that writes a long-lived record. A reader could not discover
this, because the control simply did not exist.

**Fixed**, two axes.

### 1.8 Conduction pinned at the build value

Depth is one of the two kernels between a source and the boundary, and conduction is the other.
Only depth had a control. `tau` was the value that the build chose, with no way to move it.

**Fixed.** The ceiling of the slider *derives* from the build value. Thus its home position lands on
exactly the tau that generated the page. A round number would land near it. The page would then open
a couple of percent away from its own reading, and nothing would say so.

---

## 2. Verified not defects

Each one costs a reader the same time to clear, and a second clear is waste.

**`markMesh.count = mark`** has a bound. `positionMark` returns early at `mark >= MARK_MAX`. The count
can never exceed the buffer. This is the site that *did* fail once, at a buffer of sixty against a
bundle that wanted more. It reads as suspicious, and it is now correct.

**`stoppers.count` and `passers.count`** have a bound. Both meshes have size `COUNT`, and each bit
lands in exactly one of the two lists. The two counts total `COUNT` and neither can exceed it.

**`buildBeamField` and `sized()`** allocate only when the requested width differs from the stored
one. That is the correct pattern and never a finding. An audit reports them, because a pattern cannot
see the guard.

---

## 3. Tooling gaps

### 3.1 Nothing parsed the page's own script

The builders check that the template did not leave a script tag open. That is the only thing about
the script they check.

**Thus a page whose tags balance and whose JavaScript does not parse builds with no
complaint.** It writes its file, prints its summary and reports its digest. Then it renders a blank
canvas, because the whole script died on the first token that did not fit. Each edit to a 3,546 line
template was one typo away from that. Only a look at the page shows it, and nobody opens the page
once the builder says it succeeded.

**Closed:** `examples/00_blob_viz_tools/script_check.py`. Nine templates, each one parses, the largest 3,546 lines.
The check reports when `node` is not there, and never counts that as a pass. A check that cannot run is not a
check that passed.

### 3.2 Nothing looked for allocation or for disposal of a shared resource

One afternoon found two faults of that class, and **no search for them found either one.**

**Closed:** `examples/00_blob_viz_tools/frame_audit.py`. It walks the call graph from the frame loop
outward, and reports a helper three calls deep at its own depth. It fails on a disposal of anything
that the top level builds once. It reports allocations, and does not fail on them. The cost of a site
depends on how often it runs, and a reader decides that where a pattern cannot.

### 3.3 The name guard covers one tree

The guard lives outside this tree, at a machine-local path that the hook reads from an untracked
file. Only a pre-commit hook in this tree enforces it. A copy promoted into the shared toolkit lands
outside its reach.

**Shape:** a check that silently stops its work on code that did not change. It has the same shape as
the gap in the gate roots that a peer captain found. A whole directory was in none of three root
lists, and the run that found it read 61 files and called them all clean.

**Not fixed.** It is a decision about the shared toolkit and not mine to make.

### 3.4 The pre-commit hook covers four trees and not six

It gates `docs`, `theory`, `README.md` and the prose. It does not gate `tools` or `src`.

**Not fixed.**

---

## 4. Measurements

### 4.1 The rank of a boundary reading

**A reading to degree L carries exactly (L+1)^2 real numbers about its source, whatever the source
is.** The lit set has 256 degrees of freedom.

| degree | coefficients | rank | blind | least kept |
|---|---|---|---|---|
| 4 | 25 | 25 | 231 | 4.495 |
| 8 | 81 | 81 | 175 | 4.365 |
| 12 | 169 | 169 | 87 | 3.818 |
| 15 | 256 | 256 | 0 | 3.474e-3 |
| 16 | 289 | 256 | 0 | 1.524e-1 |

The measurement is at full depth and no conduction, the most favorable case. Both kernels sit below
one, and both are diagonal. Either can only shrink a singular value. The map reaches the rank that its
coefficient count allows at each degree below the source count. Thus the shortfall in coefficients is
the entire cause of the blindness.

Three consequences, each a number:

- **Degree eight recovers 81 of 256.** Neither sample size, precision nor the number of beams
  completes it.
- **Degree fifteen is the floor**, where (L+1)^2 first reaches 256. Below it, the count alone forces
  the blindness.
- **A reading at the floor is not yet a usable reading.** The least singular value collapses to
  3.5e-3 at fifteen and recovers to 1.5e-1 at sixteen. One degree of headroom is worth 44x in
  conditioning.

**The eight-character alphabet is rank 8**, seven free numbers at fixed weight, blind in 248 of 256
directions.

### 4.2 The basis, and what does not limit it

Orthonormal to 2.2e-14 at degree 15 under exact quadrature. That is Gauss-Legendre in the cosine of
the colatitude and trapezoid in longitude. Both are at orders that integrate a product of two
degree-L harmonics exactly. Degrees 4 and 8 read 2.2e-14 and 1.8e-14.

**Precision is not what holds the reading at degree eight.** The degree is a choice.

### 4.3 The screw

At N = 256 over six shift amounts: worst turn error 9.948e-14 rad, worst slide error exactly 0,
pitch -0.003255258, **spread of the pitch 4.337e-19**.

The pitch is `-2/(N*gamma)`, independent of the shift amount. One axis and one pitch describe
every amount. This is an identity and the numbers are the check on the arithmetic.

### 4.4 Deflection against torsion

Under one rotation: deflection moved by **2.539e-14**, torsion recovered the angle to **1.803e-13**
radians.

Power per degree is invariant under all of SO(3). The degree-l subspace carries a unitary
irreducible representation. Phase moves by exactly `-m*alpha`, sign included, and the sign is the
handedness.

### 4.5 The octant tiling

Eight congruent spherical triangles, three right angles each, area `pi/2` by Girard. The eight of
them total `4*pi`. Measured shares total **1.000000000000000**. Determinants split **4 at +1 and 4 at
-1**. The eight frames divide evenly between rotations of the first and rotations with a mirror
in them.

### 4.6 The delta, on the state

| | delta | against the floor |
|---|---|---|
| first eight rounds | 11.9% | 1.27x |
| last rounds | 7.1% | 0.76x |
| redraw floor, unrelated states | 9.4% | 1.00x |

Twist between round one and round sixty-four: 4.715210 rad.

### 4.7 The object read, against the object intended

Carried words that match, over the six words that each round copies:

| read | matching |
|---|---|
| the round's working state | **378 of 378** |
| the finalized digest | **0 of 378** |

The finalization adds the initial vector back modulo 2^32, and destroys the structure that the
search looks for.

### 4.8 The beam in the field

Field span: **6.993** object alone, **6.66** at a low coupling gain, **14.45** at the chosen gain of
six. A gain of zero again restores 6.993 exactly.

The dip is destructive interference. Two fields on one boundary add, and an addition can subtract. A
beam can hide part of an object as easily as show it.

---

## 5. Corrections to things I said earlier

**On the degree ceiling.** I said that the mantissa of `legendre_column` sets the degree ceiling on
each harmonic reading. I made it the first priority of the precision work.

The basis measurement says otherwise. It is orthonormal to 2.2e-14 at degree fifteen, the degree that a complete reading needs.
The mantissa argument holds only for readings much deeper than that. **The priority argument was
wrong, and the reading degree is a choice instead of a precision limit.**

**On coherence.** I reported sixty-four distinct signatures from sixty-four rounds as coherence. The
rank says seven free numbers. Seven reals separate sixty-four arbitrary states, whether the seven
mean something or not. **The separation was free and I reported it as a result.**

**On the octant delta.** I withdrew three assertions before the fourth stood. Each asserted a
*level*, a ramp, a stationary value or a floor, for a quantity that has a *trend*.

**On saturation.** The object overturned it, and not the statistic. Each version of that measurement
read the finalized digest.

---

## 6. Open, not fixed

**The room clips at distance. There is a named suspect, and the toggle that settles it.** Straight
edges cut the room's sphere when the observer is well outside it. Measurement ruled out each of
these, and each stays ruled out:
- frustum culling, since the room is in the frustum at each distance from 7.1 to 312;
- the camera's far plane, at 432 against 1200;
- back-face culling, since `wallStuff` is already `DoubleSide`;
- the light's falloff distance at 192.

The suspect is the shadow. The check missed it because it looked at the wrong dimension of it.

The sources are `THREE.PointLight` with `castShadow` true, and a point light's shadow in this library is
a **cube** map. Six faces render through one ninety-degree camera, `near` 0.35, `far` 264, bias
-0.0022, on a room of radius 120 that has `receiveShadow` true. The six face boundaries land on the
room's inner sphere as seams, and a seam on a sphere is a straight edge. The earlier check compared
the far plane of the shadow camera against the far wall of the room, 192 against 139. That says
nothing about where the faces meet.

It also predicts the distance dependence with no need for a second mechanism. From inside the room a
reader sees one face's worth of wall. From outside, where the observer travels to `ROOM * 2.6`, the
whole sphere is in view, and each seam is visible at once.

**This is a hypothesis and the tree already carries the control that decides it.** Four predictions,
in the order of their worth:

1. **Turn shadow casting off.** The `cast` checkbox already drives `light.castShadow` for each
   source. If the edges go, it is the shadow. If they stay, this section is wrong.
2. **Move a source and hold the observer still.** The cube has its orientation in the light's
   frame. A shadow seam moves with the source. A tessellation or depth artifact stays fixed to the room.
3. The pattern should carry cube symmetry and meet at eight points. It should not line up with the
   room's own 72 by 48 tessellation.
4. A higher `SHADOW_MAP` should soften the edges, but not remove them. A change to `shadow.bias`
   should move them.

Prediction 2 is the discriminator: whether the pattern belongs to the light or to the room. I wrote
this down before I ran any of it. A cause named from a read of the source is a guess until you switch
the suspect off and something disappears.

**The null calibration.** Closed. `examples/00_blob_viz_tools/null_harness.py` ships a known-null move per reading,
and reports its residual. It proves itself on a deliberately broken null before it reports any floor
at all.

Three of the six nulls come back exactly zero. The one worth a note is the power reading under
rotation at 4.005e-16. `sphere_field.power` claimed independence of orientation in its own docstring
from the start, and nothing tested it.

**The 1e-16 claim in the item above was wrong, and it was mine.** I wrote that integer counts over
an integer weight have a true null near 1e-16 and called `coherence()` ten decades coarse. The grain
is not 1e-16. It is exactly zero: identical integer counts over an identical integer weight give
identical floats, and there is no residual to allow for.

The live statement is better than the one it replaces. At fixed weight, the smallest move that the
reading can register is 1/weight, about 6.5e-3 here. A threshold at 1e-6 sits far below anything that
the reading can do, and filters nothing, because there is nothing to filter.

Across states of different weight, two signatures can come arbitrarily close: 62/124 and 63/126 are
both exactly one half. So the threshold does have a job. The job is to decide which unequal-weight
states count as the same signature. **That is a choice of model, and the page now states it as
precision.**

The record keeps it this way because the correction came from a measurement of the null, and not from
an argument about it. The harness exists for that reason.

**Coherence on the quotient.** Still open. The computation uses the raw signature, and counts
invisible directions as though they were visible. The rank work says exactly which directions those
are.

The measurement is now well posed. Decompose each state-to-state difference into its part in the
row space of the reading and its part in the null space. Then report the visible fraction. For
the eight-character alphabet the row space is the span of the eight octant indicators. The visible
part of a difference is its per-octant means, and no other component of it. A random difference would
put about 8 of 256 of its energy there.

**The reading above degree eight.** Not run on the hash.

**The packing spread of 1.03 to 1.10**, which carries no error bar at all.

**Shape independence**, which holds only at dimensions three to five, with no test outside them.

**The include map** for the seven benches, a need before a file by file adoption of the set.

**The name guard and the hook roots**, sections 3.3 and 3.4.
