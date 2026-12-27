# Study data

The 29,320 links adapt the [OpenBible.info cross-references](https://www.openbible.info/labs/cross-references/) under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The [December 21, 2026 archive](https://a.openbible.info/data/cross-references.zip) had SHA-256 `eb555c29fd4e27c1c6bde5c8271a20147e834ba9dcdba93101ae8b36aca49192`. The archive changes. Review updates before changing the pinned digest.

Use the first verse of a range. Skip absent verses and self-links. Keep the highest positive vote for each source, breaking ties in Bible order. Show up to five related passages including incoming links. Editions differ in how they number some passages.

`links.txt` contains the CLI index as three base-32 digits per number, with digit zero at ASCII 48. The first 1,190 values are chapter offsets including the end. Each verse slot has a one-based destination, 0 for no link or 32767 for a gap. Run `node web/study/check.mjs` to verify the index and verse extraction.

The 18 short word aids identify a lemma or term by Strong's number, original spelling, transliteration and contextual sense. For examples see [Hebrew H7965](https://biblehub.com/hebrew/7965.htm), [Aramaic H7804](https://biblehub.com/hebrew/7804.htm), [Greek G25](https://biblehub.com/greek/25.htm) and [G5008](https://biblehub.com/greek/5008.htm), an Aramaic term written in Greek. These are selected study aids. The translation search covers the whole Bible.
