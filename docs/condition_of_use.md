# The conditions of use

The method reads anything that has parts to split and count. That includes people: what they speak, what they write, what a scan of their body holds, and what they keep closed. Each section below names one thing the work can do, what it cannot tell you, and what has to be true before you use it. Every condition here is a condition of use.

Anyone may read, run and change this work under the AGPL. A product or service that retains its source closed needs [the commercial license](https://github.com/dstroy0/orior/blob/main/LICENSES/LicenseRef-Commercial.txt), and an educator's exception comes under [the educator's license](https://github.com/dstroy0/orior/blob/main/LICENSES/LicenseRef-Educational.txt). Section 7A of each makes every condition on this page a term of that license, beside Section 7 for language. Breaking one can end it at once.

## Whose language this is

The largest language corpus is Salishan speech, and all else in the languages category now measures against it. In almost all cases a linguist or their transcriber wrote it down.

**This work does not exist without the speakers.**

Each table in the Salishan corpus opens with the person who spoke. That comes before the linguist who published, and before anyone who read it into a file. Where a paper cites a published dictionary and never says who spoke, its entry says so. The [Salishan](https://github.com/dstroy0/orior/tree/main/theory/theory/Salishan) research paper carries that index, written speaker first.

The rationale is simple:

1. A linguist wrote the paper.
2. A person read the paper into a table.
3. Neither of those is whose language it is in almost every case.
4. Here, and for any derivative, you must list first the person who taught us about their language.
5. It's fair.
6. It acknowledges their contribution.
7. It makes a meta-analysis of the language itself, apart from the style of its recorders, far less cumbersome over time.

!!! note "here, respect is identical to research efficiency"

## Language that comes back out

These tools read a language and can put one back. [`to_phonemes.py`](https://github.com/dstroy0/orior/blob/main/examples/language/1_represent/to_phonemes.py), [`encode_percussive.py`](https://github.com/dstroy0/orior/blob/main/examples/language/1_represent/encode_percussive.py) and the sound representation work do the jobs in their names, and [`regeneration_limit.py`](https://github.com/dstroy0/orior/blob/main/examples/art/4_measure/regeneration_limit.py) measures how much of a source a regeneration recovers. Any other statement would be a false claim about the code, and a safeguard that rests on a false claim is not a safeguard.

Regeneration is faithful near the subject and escapes it with distance. Close to the center of mass of the subject the output is a copy. Move outward and it carries more, until at some distance it leaves the source distribution and is no longer that language. Past that it becomes obvious nonsense, and it fools nobody.

Immediately before that boundary is a narrow band where the output is still coherent and may already not be the language.

**Nothing here marks which side of it a result fell on.**

That band is where a native speaker belongs. The question there is _is this mine_. That is a question of anthropology, of philosophy, and for many communities of the sacred. No amount of measurement turns it into a question an algorithm can answer.

!!! warning "Every tool for language that comes out of this work requires a human to review its output."

    For a language with few remaining speakers, publishing a form drawn from outside the distribution as though it were the language is not a recoverable harm.

## What people keep closed

In many traditions a language or a story stays under restriction, open to some people and closed to the rest. Nothing can separate it from law and country. A repository that serves a file gives no permission to use what is in it, and the license on this code says nothing about it.

Use of that material needs the permission of the people who hold it, on their terms. Where their terms say no, the answer is no.

The method strips the sense out of a text, and one instrument can then read a script nobody can read and a protein chain alike. Where a people holds a language as sacred, that step does not miss part of the thing. It mistakes what the thing is, and every number it returns would be about something else.

## People named by their writing

The reading finds a writer. Take seven people who each wrote English prose in one period. It puts a text with its own writer 77.4 percent of the time, against one in seven by chance. [`author_test.py`](https://github.com/dstroy0/orior/blob/main/examples/language/4_measure/author_test.py) runs it.

On a text with no name on it, that is a way to name a person who chose to stay unnamed. Do not use it to name anyone who has not agreed to a name. A match is a measurement against a set somebody chose, and never a proof. The person it names wrongly carries the cost of that.

## Who made a thing

A departure from the null does not mean a person made the object. The gaps between primes depart from it, and a metal of one element packs into a lattice that no person arranged.

A reading here thus cannot show that a person wrote a text, copied it, or that a machine produced it. Do not offer it as evidence that someone wrote, copied or generated anything.

## A patient and a scan

The engine reads medical images, DICOM among them, and its measurements used knee scans. A scan is a person.

Use only data that you have permission to hold, under the terms that came with it. The engine loses nothing from a DICOM file, the header included. A header can carry the name of the patient and the date of the scan. Do not publish a scan, a header or a crystal that can name a patient. Nothing here is medical advice.

## Systems you do not own

The instruments measure SHA-256, the block header of a chain and number-theoretic transforms. They found one failure: a twiddle table taken without a proof, which silently returned each coefficient wrong. A published fault attack uses that failure to recover a key and forge a signature. The [twiddle proof](https://github.com/dstroy0/orior/tree/main/theory/theory/precision) names it.

Test only what you own or have permission to test. A finding in someone else's system goes to them first, in private. A finding in this one goes through [SECURITY.md](https://github.com/dstroy0/orior/blob/main/SECURITY.md).

Nothing here claims a weakness in SHA-256. Do not publish anything from it as though it did.

## Reporting a result

Report a result with its null, its positive control and the bar that it faced, and keep what killed a claim beside it. A number that leaves those behind reads as more than it is. For a reading about people, that is where the harm happens.

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
