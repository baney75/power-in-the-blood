# Power in the Blood

The whole Bible, small enough to give to anything with a screen.

![The opening screen with a red cross, John 3 with the words of Christ in red, and a search for "living water"](assets/reader.png)

I wanted a Bible you could hand to anyone, on whatever they already own, and have it work with no account, no app store and no internet. So this is the complete Berean Standard Bible, written in [Blood](https://github.com/anomalyco/blood), in one program of 1.2 to 2.1 MB, depending on the machine. The words of Christ are in red. On a screen with no color, they're in bold.

It's free, and so is the text. Copy it, sell it, put it on a thousand USB sticks. You don't need to ask.

> For God so loved the world that He gave His one and only Son, that everyone who believes in Him shall not perish but have eternal life. John 3:16

## Get it

**Phone, tablet, school or work computer, anything locked down.** Open <https://baney75.github.io/power-in-the-blood/>. After the first visit it works offline. "Add to Home Screen" makes it an app.

**Mac, Linux, FreeBSD, Raspberry Pi, home routers, Android with Termux**

```sh
curl -fsSL https://baney75.github.io/power-in-the-blood/install.sh | sh
```

**Windows**, in PowerShell

```powershell
irm https://baney75.github.io/power-in-the-blood/install.ps1 | iex
```

Then type `pib`.

**A file to keep or pass on:**

| File | Good for |
| --- | --- |
| [Web page](https://baney75.github.io/power-in-the-blood/get/Power-in-the-Blood.html), 1.6 MB | The full reader in one file. Email it, put it on a stick, open it in a browser. |
| [EPUB](https://baney75.github.io/power-in-the-blood/bible.epub), 1.7 MB | AirDrop it to an iPhone or iPad and it opens in Books. Also Kobo, and Kindle through Send to Kindle. |
| [PDF](https://baney75.github.io/power-in-the-blood/bible.pdf), 3.7 MB | Anything that opens a PDF, or a printer. Every chapter is in the outline. |
| [Web page with no scripts](https://baney75.github.io/power-in-the-blood/bible.html), 5.9 MB | Browsers where JavaScript is blocked, and file previews. |
| [USB kit](https://baney75.github.io/power-in-the-blood/get/Power-in-the-Blood-USB-kit.zip) | Everything on one stick, with installers that need no internet. |

The programs aren't signed, because certificates cost money every year. If you download one in a browser, Windows may say it "protected your PC" (choose More info, then Run anyway) and a Mac may refuse to open it (right-click, then Open, or allow it in System Settings under Privacy & Security).

## Read

```
pib                         open the reader where you left off
pib john 3:16               print a verse, or a range such as 3:16-18
pib find living water       search every verse
pib topics afraid           passages for someone who is afraid
pib verse                   a verse for right now
pib share                   give it to someone else
```

In the reader, arrows and space move, `n` and `p` turn chapters, `/` finds a place or words, `b` lists the books, and `?` shows the rest. A mouse or a finger works too.

## Give it away

Unzip the [USB kit](https://baney75.github.io/power-in-the-blood/get/Power-in-the-Blood-USB-kit.zip). On Windows someone double-clicks `Windows.cmd`, on a Mac `Mac.command`, and it's installed.

From a Mac or Linux computer, `give.sh` copies the kit to every drive you name, or installs `pib` on every server you can already reach over ssh:

```sh
./give.sh /media/usb1 /media/usb2
./give.sh pi@10.0.0.5 admin@server2
```

It only touches what you name. Please only name machines that are yours, or whose owner said yes.

`pib share` shows a QR code to the web page, right in the terminal.

## A Bible in the air

An ESP32 board costs a few dollars and is about the size of your thumb. With this on it, plug it into any phone charger and it makes an open Wi-Fi network called FREE BIBLE. Anyone who joins gets the whole Bible in their browser, with no internet anywhere.

**To make one:**

1. Plug the board into a computer with a USB cable.
2. Open **<https://baney75.github.io/power-in-the-blood/esp32/>** in Chrome or Edge.
3. Press the button, pick the board from the list, and wait about a minute.

![The page that writes the board, partway through](assets/esp32.png)

There's no Arduino, no driver hunt on most computers, and no code. The page works out which chip you have, writes the Bible, checks it, and offers to do the next board, so you can sit down with a bag of them. It works with the ESP32, S2, S3, C3, C5 and C6, with 4 MB of flash or more. Chrome on an Android phone can do it too, for boards with a CH340 USB chip.

If you'd rather build it yourself, the Arduino sketch is `esp32/power/power.ino` in [`power-small-chips.zip`](https://baney75.github.io/power-in-the-blood/get/power-small-chips.zip). Choose the "Huge APP" partition scheme.

## A Bible on a floppy

The whole Bible fits on one 1.44 MB floppy disk, with 300 KB left over. [`power-floppy.img`](https://baney75.github.io/power-in-the-blood/get/power-floppy.img) starts a PC by itself. There's no Windows, no DOS and no hard drive involved, just the Bible, in the same colors as everywhere else. It needs a 386 or newer, 8 MB of memory and a VGA screen. Be patient with the first search on a PC that old.

![The Bible running straight from a floppy disk, with no operating system](assets/floppy.png)

Write it to a floppy, or to a USB drive with Raspberry Pi Imager or Rufus. That erases whatever was on the disk, so check which one you picked. It starts on PCs with a BIOS, which is most of them up to about 2012. Newer ones need "legacy boot" turned on, if they still have it. To try it without a disk:

```sh
qemu-system-i386 -fda power-floppy.img
```

## A Bible on a toaster

I was told this had to run on a smart toaster, so it does. `toaster.c` in [`power-small-chips.zip`](https://baney75.github.io/power-in-the-blood/get/power-small-chips.zip) needs a little text screen, two buttons, 1.6 MB of flash and 2 KB of memory. That's kilobytes. There's no operating system under it.

```
+--------------------+
|was the Word, and   |
|the Word was with   |
|God, and the Word   |
|was God. 2 He was   |
+--------------------+
```

`bare-arm/` is a finished example for an ARM Cortex-M3, the kind of chip inside kitchen appliances, and you can run it in an emulator. For a real toaster, microwave or calculator, you supply four small functions that drive its screen and buttons, and a way to load the program. Most appliances don't leave that door open, so this part is for people who like taking things apart.

`power.c` is plain C89 with no files and no malloc. Searching the Bible on a chip takes 10 KB of memory more.

## How it's so small

The text, headings, cross-references and footnotes come to 890 KB. They're stored as a list of the words and phrases the Bible uses, then packed with a model that guesses each word from the ones before it. Any chapter unpacks by itself in about 25 millionths of a second, so nothing has to be loaded first.

On the machine I build on, `pib john 3:16` takes about 7 ms from start to finish and a search of the whole Bible about 40 ms.

## What's been tested, and what hasn't

The packed text was compared with the publisher's files: all 1,189 chapters, 31,086 verses, 4,854 footnotes and every red-letter passage, with no differences. The EPUB, PDF, web page and small-chip version were then compared with the program, character by character.

The Linux programs for all eleven kinds of processor each printed the whole Bible, most of them in an emulator, and the output was identical. The 64-bit Windows program passed the same check under Wine. The ESP32 version booted and answered in Espressif's emulator, its web pages were tested on a PC, and the one-button page wrote and verified an emulated ESP32. The floppy was started in an emulated 486 with 8 MB of memory, as a floppy, a hard drive and a USB drive, and the toaster version ran on an emulated Cortex-M3 with 2 KB of memory.

Not tried yet on the real thing: a Mac, FreeBSD, 32-bit and ARM Windows, a physical iPhone, Kindle or Kobo, a physical ESP32 with its Wi-Fi on, a real old PC, a router, and any actual toaster. Those are built and should work. If you try one, please [tell me how it went](https://github.com/baney75/power-in-the-blood/issues).

## About the text

It's the Berean Standard Bible, from the publisher's own files, unchanged. The translation was [dedicated to the public domain](https://berean.bible/terms.htm), and I'm grateful to the people who did that. Thank you to Bible Hub, Discovery Bible, OpenBible.com and the Berean Bible Translation Committee.

Red marks what the publisher marks as the words of Christ, in the Gospels, Acts, Corinthians, Hebrews and Revelation. The publisher doesn't mark where God speaks in the Old Testament, so neither does this. I didn't want a program guessing at that.

This is a separate project, not made or endorsed by the translation's publishers.

## Build it

You need Blood 0.0.22, wabt, binaryen, lld, Zig, Python 3, and on Linux musl-dev. Then:

```sh
./build.sh
```

`power/` is the program itself, all of it in Blood. `native/` runs it on 64-bit Linux and `wasm/` everywhere else, through a small C layer in `host/`. `floppy/` starts a bare PC, and `micro/` is for small chips. `press/` makes the EPUB, PDF and web page, and `pack/` turns the publisher's files into the packed text.

The code is in the [public domain](LICENSE). `host/rt` comes from [wabt](https://github.com/WebAssembly/wabt) and keeps its Apache 2.0 license, and so does `web/esp32/esptool.js`, which is [Espressif's](https://github.com/espressif/esptool-js).

"Freely you have received; freely give." Matthew 10:8
