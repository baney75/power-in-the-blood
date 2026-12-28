# Sources for Understand

These are short original summaries of historic readings. The word entries give a sense in context, not every possible meaning. The letters H and G refer to the Hebrew and Greek indexes of Strong’s Concordance. Mark records an Aramaic word in Greek letters.

| Passage | Reading | Word |
| --- | --- | --- |
| Genesis 1:1 | [John Calvin, Commentary on Genesis 1:1](https://ccel.org/c/calvin/comment2/ge1-20.htm) | [bara (H1254)](https://biblehub.com/hebrew/1254.htm) |
| Psalm 23:1 | [Augustine, Exposition on Psalm 23, sections 1-2](https://www.newadvent.org/fathers/1801023.htm) | [ra'ah (H7462)](https://biblehub.com/hebrew/7462.htm) |
| Psalm 119:105 | [Matthew Henry, Commentary on Psalm 119:105](https://www.ccel.org/h/henry/mhc2/MHC19119.HTM) | [ner (H5216)](https://biblehub.com/hebrew/5216.htm) |
| Proverbs 3:5 | [Matthew Henry, Commentary on Proverbs 3:5-6](https://www.ccel.org/h/henry/mhc2/MHC20003.HTM) | [batach (H982)](https://biblehub.com/hebrew/982.htm) |
| Isaiah 53:5 | [Matthew Henry, Commentary on Isaiah 53:5](https://www.ccel.org/h/henry/mhc2/MHC23053.HTM) | [shalom (H7965)](https://biblehub.com/hebrew/7965.htm) |
| Daniel 3:17 | [Matthew Henry, Commentary on Daniel 3:17-18](https://www.ccel.org/h/henry/mhc2/MHC27003.HTM) | [shezab (H7804)](https://biblehub.com/hebrew/7804.htm) |
| Matthew 28:19 | [Matthew Henry, Commentary on Matthew 28:19-20](https://www.ccel.org/h/henry/mhc2/MHC40028.HTM) | [matheteuo (G3100)](https://biblehub.com/greek/3100.htm) |
| Mark 5:41 | [John Calvin, Harmony of the Gospels, Mark 5:41](https://www.ccel.org/ccel/calvin/calcom31.ix.lxxviii.html) | [talitha (G5008)](https://biblehub.com/greek/5008.htm) |
| John 1:1 | [Augustine, Tractate 1 on John, section 8](https://www.newadvent.org/fathers/1701001.htm) | [logos (G3056)](https://biblehub.com/greek/3056.htm) |
| John 3:16 | [John Chrysostom, Homily 27 on John](https://www.newadvent.org/fathers/240127.htm) | [agapao (G25)](https://biblehub.com/greek/25.htm) |
| Acts 2:42 | [John Chrysostom, Homily 7 on Acts](https://www.newadvent.org/fathers/210107.htm) | [koinonia (G2842)](https://biblehub.com/greek/2842.htm) |
| Romans 3:25 | [John Chrysostom, Homily 7 on Romans](https://www.newadvent.org/fathers/210207.htm) | [hilasterion (G2435)](https://biblehub.com/greek/2435.htm) |
| Romans 8:1 | [John Chrysostom, Homily 13 on Romans](https://www.newadvent.org/fathers/210213.htm) | [katakrima (G2631)](https://biblehub.com/greek/2631.htm) |
| 1 Corinthians 13:4 | [John Chrysostom, Homily 33 on First Corinthians](https://www.newadvent.org/fathers/220133.htm) | [makrothymeo (G3114)](https://biblehub.com/greek/3114.htm) |
| Ephesians 2:8 | [John Chrysostom, Homily 4 on Ephesians](https://www.newadvent.org/fathers/230104.htm) | [charis (G5485)](https://biblehub.com/greek/5485.htm) |
| 2 Timothy 2:2 | [John Chrysostom, Homily 4 on Second Timothy](https://www.newadvent.org/fathers/230704.htm) | [paratithemi (G3908)](https://biblehub.com/greek/3908.htm) |
| Hebrews 9:22 | [Charles Spurgeon, The Blood-Shedding, Hebrews 9:22](https://www.spurgeon.org/sermons/the-blood-shedding) | [aphesis (G859)](https://biblehub.com/greek/859.htm) |
| 1 John 1:7 | [Augustine, Homily 1 on First John](https://www.newadvent.org/fathers/170201.htm) | [haima (G129)](https://biblehub.com/greek/129.htm) |

## Cross-references

[OpenBible.info](https://www.openbible.info/labs/cross-references/) publishes its cross-references under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). This edition adapts the December 21, 2026 data. It keeps the first verse of a range, takes the highest positive vote count for each source and breaks ties in Bible order. It drops missing, skipped and self references. The 29,320 remaining links are study suggestions. A single verse can also show up to three incoming links, or four if it has no outgoing link. The two comparisons under each historic reading are separate editorial selections.

The executable carries the selected links. No reader downloads the data. To reproduce the index, use the [archive](https://a.openbible.info/data/cross-references.zip) matching the digest in [links.py](links.py). The upstream file changes over time. A newer snapshot needs a fresh review of the data, expected count and CRC.

```sh
blood build pack.main -o build/pack
build/pack dump > build/verses.txt
python3 study/links.py build/verses.txt cross-references.zip > build/links.blood
cmp power/links.blood build/links.blood
blood test power
```

On Linux with Bubblewrap, run `python3 study/check.py build/dist/power-linux-x64` after `./build.sh one linux-x64`. This exercises offline commands in an empty read-only environment and checks how the reader handles a flipped bit in each embedded data set. Only temporary copies are altered.
